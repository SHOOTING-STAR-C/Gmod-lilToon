// Windows x64 client module. Only local, content-owner supplied manifests may select materials.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include <sstream>
#include <cstdio>
#include <cstring>
#include <GarrysMod/Lua/Interface.h>
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/ishader.h"
#include "tier1/KeyValues.h"

class ICvar;
ICvar *g_pCVar = nullptr; // No console registration in the lab.
namespace {

constexpr char toon[] = "Gmod-lilToon";
constexpr char stock[] = "VertexLitGeneric";

DWORD mainThread;
bool busy;
IMaterialSystem *systemAPI() {
    auto mod = GetModuleHandleW(L"materialsystem.dll");
    if (!mod)
        return nullptr;
    auto factory = reinterpret_cast<CreateInterfaceFn>(GetProcAddress(mod, "CreateInterface"));
    return factory ? static_cast<IMaterialSystem *>(factory(MATERIAL_SYSTEM_INTERFACE_VERSION, nullptr)) : nullptr;
}
bool matches(IMaterial *m, const char *name, const char *shader) {
    return m && !m->IsErrorMaterial() && !strcmp(m->GetName(), name) && m->GetShaderName() &&
           !_stricmp(m->GetShaderName(), shader);
}
// The queued renderer may still use the old state. Only hold the
// public material lock while applying an explicit transition.
struct Transition {
    IMaterialSystem *ms;
    bool queued;
    MaterialLock_t token{};
    explicit Transition(IMaterialSystem *api) : ms(api), queued(ms->GetThreadMode() != MATERIAL_SINGLE_THREADED) {
        if (queued)
            token = ms->Lock();
    }
    ~Transition() {
        if (queued)
            ms->Unlock(token);
    }
    Transition(const Transition &) = delete;
    Transition &operator=(const Transition &) = delete;
};
// Enumerate once per test process. Loading a different shader DLL requires
// a restart. Never assume that a VMT or a DLL on disk proves registration.
bool registered(IMaterialSystem *ms) {
    IShader *list[1024]{};
    const int total = ms->ShaderCount();
    if (total <= 0 || total > 1024)
        return false;
    const int n = ms->GetShaders(0, total, list);
    if (n < 0 || n > total)
        return false;
    for (int i = 0; i < n; ++i) {
        if (list[i] && list[i]->GetName() && !_stricmp(list[i]->GetName(), toon))
            return true;
    }
    return false;
}
bool assetsPresent() {
    return GetFileAttributesW(L"garrysmod/shaders/fxc/lilsrc_model_vs30.vcs") != INVALID_FILE_ATTRIBUTES &&
           GetFileAttributesW(L"garrysmod/shaders/fxc/lilsrc_surface_ps30.vcs") != INVALID_FILE_ATTRIBUTES;
}

using std::string;
struct DeleteKV {
    void operator()(KeyValues *kv) const { kv->deleteThis(); }
};
using KV = std::unique_ptr<KeyValues, DeleteKV>;
struct Entry {
    string path;
    KV source, candidate;
    IMaterial *material = nullptr;
};
using Batch = std::vector<Entry>;
std::map<string, Batch> active;

bool identifier(const string &name) {
    return name.size() >= 2 && name.size() <= 64 &&
           name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == string::npos;
}
bool validPath(const string &id, const string &path) {
    if (path.size() > 180 || (path.rfind(id + "/", 0) && path.rfind(id + "_", 0)))
        return false;
    return path.back() != '/' && path.find('/') != string::npos && path.find("//") == string::npos &&
           path.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_/") == string::npos;
}
bool digest(const string &data, const string &expected) {
    unsigned char hash[32]{};
    if (expected.size() != 64 || BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, (PUCHAR)data.data(),
                                            static_cast<ULONG>(data.size()), hash, sizeof(hash)) < 0)
        return false;
    char output[65]{};
    for (int i = 0; i < 32; ++i)
        sprintf_s(output + i * 2, 65 - i * 2, "%02x", hash[i]);
    return expected == output;
}
KV readKV(const string &filename, const string &hash, bool enhanced) {
    std::ifstream f(filename, std::ios::binary | std::ios::ate);
    auto size = f.tellg();
    if (!f || size <= 0 || size > 65536)
        return {};
    string data(static_cast<size_t>(size), 0);
    if (!f.seekg(0).read(data.data(), size) || data.find_first_of("#\0", 0, 2) != string::npos ||
        !digest(data, hash))
        return {};
    KV kv(new KeyValues("material"));
    if (!kv->LoadFromBuffer(filename.c_str(), data.c_str()) || kv->GetNextKey() ||
        !*kv->GetString("$basetexture", ""))
        return {};
    const char *type = kv->GetName();
    if (enhanced ? _stricmp(type, toon) != 0 : (_stricmp(type, stock) && _stricmp(type, "UnlitGeneric")))
        return {};
    return kv;
}
// Manifest files and VMT bodies are local files, never strings supplied by a caller.
const char *loadBatch(const string &id, Batch &out) {
    string root = "garrysmod/addons/" + id + "/";
    std::ifstream in(root + "liltoon_v1.txt");
    string prefix, line;
    int count = 0;
    if (!(in >> prefix >> count) || !identifier(prefix) || count < 1 || count > 512)
        return "invalid-manifest";
    std::set<string> seen;
    for (int i = 0; i < count; ++i) {
        string path, a, b;
        if (!(in >> path >> a >> b) || !validPath(id, path) || !seen.insert(path).second)
            return "invalid-entry";
        for (auto &other : active)
            for (auto &e : other.second)
                if (e.path == path)
                    return "conflict";
        string base = root + "materials/";
        KV normal = readKV(base + path + ".vmt", a, false);
        KV enhanced = readKV(base + prefix + "/" + path + ".vmt", b, true);
        if (!normal || !enhanced)
            return "invalid-vmt";
        out.push_back({path, std::move(normal), std::move(enhanced)});
    }
    return (in >> line) ? "invalid-count" : nullptr;
}
bool set(Entry &e, bool on) {
    auto &kv = on ? e.candidate : e.source;
    KeyValues::AutoDelete copy(kv->MakeCopy());
    e.material->SetShaderAndParams(copy);
    return matches(e.material, e.path.c_str(), kv->GetName());
}
bool restore(Batch &batch) {
    bool ok = true;
    for (auto &e : batch) {
        if (!e.material)
            continue;
        if (matches(e.material, e.path.c_str(), toon)) {
            if (!set(e, false)) {
                ok = false;
                continue;
            }
        } else if (!matches(e.material, e.path.c_str(), e.source->GetName())) {
            ok = false;
            continue;
        }
        e.material->Release();
        e.material = nullptr;
    }
    return ok;
}
const char *toggle(const string &id, bool on) {
    if (!identifier(id))
        return "invalid-id";
    auto ms = systemAPI();
    if (!ms)
        return "unsupported";
    auto current = active.find(id);
    const bool had = current != active.end();
    if (!on && !had)
        return "source";
    Batch pending;
    if (on && !had) {
        if (!assetsPresent())
            return "missing-vcs";
        if (auto reason = loadBatch(id, pending))
            return reason;
    }
    Transition lock(ms);
    if (lock.queued) {
        auto ctx = ms->GetRenderContext();
        if (!ctx || ctx->GetCallQueue())
            return "queued-context";
    }
    static const bool found = registered(ms);
    if (had) {
        if (on && found && assetsPresent()) {
            bool intact = true;
            for (auto &e : current->second)
                if (!matches(e.material, e.path.c_str(), toon))
                    intact = false;
            if (intact)
                return "enabled";
        }
        if (!restore(current->second))
            return "restore-failed";
        active.erase(current);
        return on ? "reverted" : "source";
    }
    if (!found)
        return "missing-shader";
    // Validate the whole batch before mutating any member.
    for (auto &e : pending) {
        e.material = ms->FindMaterial(e.path.c_str(), TEXTURE_GROUP_MODEL, false);
        if (!matches(e.material, e.path.c_str(), e.source->GetName()))
            return "foreign-material";
    }
    auto &batch = active.emplace(id, std::move(pending)).first->second;
    for (auto &e : batch)
        e.material->AddRef();
    size_t touched = 0;
    for (auto &e : batch) {
        ++touched;
        if (!set(e, true)) {
            for (size_t i = touched; i < batch.size(); ++i) {
                batch[i].material->Release();
                batch[i].material = nullptr;
            }
            set(e, false);
            if (restore(batch)) {
                active.erase(id);
                return "rejected";
            }
            return "restore-failed";
        }
    }
    return "enabled";
}
LUA_FUNCTION_STATIC(change) {
    const char *status = "unavailable";
    unsigned int len = 0;
    auto raw = LUA->GetString(1, &len);
    bool on = LUA->GetBool(2);
    int count = 0;
    if (GetCurrentThreadId() == mainThread && raw && len <= 64 && !busy) {
        busy = true;
        try {
            string id(raw, len);
            status = toggle(id, on);
            auto i = active.find(id);
            if (i != active.end())
                count = static_cast<int>(i->second.size());
        } catch (...) {
            status = "runtime-error";
        }
        busy = false;
    }
    LUA->PushString(status);
    LUA->PushNumber(count);
    return 2;
}
} // namespace
GMOD_MODULE_OPEN() {
    mainThread = GetCurrentThreadId();
    LUA->PushSpecial(GarrysMod::Lua::SPECIAL_GLOB);
    LUA->PushCFunction(change);
    LUA->SetField(-2, "LilToonLocalBatchV1");
    LUA->Pop();
    return 0;
}
GMOD_MODULE_CLOSE() {
    // Lua's ShutDown hook performs restoration before teardown.
    active.clear();
    return 0;
}
