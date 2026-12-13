// Offline experiment only. No draw hook, model lookup, or general material mutator.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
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
constexpr char path[] = "lt_lab/target";
constexpr char toon[] = "Gmod-lilToon";
constexpr char stock[] = "VertexLitGeneric";

DWORD mainThread;
bool changed;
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
// Only the two synthetic VMTs created by run.py, never arbitrary Lua paths.
KeyValues *nativeKV, *toonKV;
KeyValues *readFixture(bool on) {
    auto &saved = on ? toonKV : nativeKV;
    if (saved)
        return saved;
    const char *file = on ? "garrysmod/materials/lt_lab/candidate.vmt" : "garrysmod/materials/lt_lab/target.vmt";
    FILE *f = fopen(file, "rb");
    if (!f)
        return nullptr;
    char buf[4096] = {};
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    bool ok = feof(f) && !ferror(f) && n;
    fclose(f);
    if (!ok)
        return nullptr;
    KeyValues::AutoDelete kv("fixture");
    if (!kv->LoadFromBuffer(file, buf) || _stricmp(kv->GetName(), on ? toon : stock))
        return nullptr;
    saved = kv.Detach();
    return saved;
}
void configure(IMaterial *m, bool on) {
    KeyValues::AutoDelete kv(readFixture(on)->MakeCopy());
    m->SetShaderAndParams(kv);
}
// GMod's queued renderer may still use the old state. Only hold the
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
const char *selectMaterial(int mode) {
    if (mode < 0 || mode > 4)
        return "invalid-command";
    if (GetCurrentThreadId() != mainThread)
        return "not-main-thread";
    auto ms = systemAPI();
    if (!ms)
        return "no-v080";
    if (mode == 4)
        return ms->GetThreadMode() == MATERIAL_SINGLE_THREADED ? "single" : "queued";
    // Lock does not drain pending draws. The caller must schedule mutations
    // at a frame boundary without new draws using this path.
    Transition guard(ms);
    if (guard.queued) {
        // GetThreadMode reports the configured mode even during a lock.
        // Verify the effective context before touching any material.
        auto context = ms->GetRenderContext();
        if (!context)
            return "no-context";
        const bool pending = context->GetCallQueue() != nullptr;
        if (pending)
            return "queued-context";
    }
    auto m = ms->FindMaterial(path, TEXTURE_GROUP_MODEL, false);
    if (!matches(m, path, changed ? toon : stock))
        return "foreign-or-missing";
    if (mode == 0)
        return "ready";
    static const bool available = registered(ms);
    if (mode == 3 && (!available || !assetsPresent()))
        return "fallback";
    const bool on = (mode == 1 || mode == 3) && available && assetsPresent();
    if (on == changed)
        return mode == 1 && !on ? "fallback" : "unchanged";
    if (!readFixture(false) || !readFixture(true))
        return "invalid-vmt";
    if (on && !matches(ms->FindMaterial("lt_lab/candidate", TEXTURE_GROUP_MODEL, false), "lt_lab/candidate", toon))
        return "fallback";
    if (mode == 3)
        return "validated";
    configure(m, on);
    if (!matches(m, path, on ? toon : stock)) {
        configure(m, false);
        changed = false;
        return matches(m, path, stock) ? "rejected" : "restore-failed";
    }
    changed = on;
    return changed ? "enabled" : "restored";
}
LUA_FUNCTION_STATIC(selectTest) {
    int mode = static_cast<int>(LUA->GetNumber(1));
    LUA->PushString(selectMaterial(mode));
    return 1;
}
} // namespace
GMOD_MODULE_OPEN() {
    if (GetFileAttributesW(L"lt_lab_offline.marker") == INVALID_FILE_ATTRIBUTES)
        return 0;
    mainThread = GetCurrentThreadId();
    LUA->PushSpecial(GarrysMod::Lua::SPECIAL_GLOB);
    LUA->PushCFunction(selectTest);
    LUA->SetField(-2, "LTMaterialLab");
    LUA->Pop();
    return 0;
}
GMOD_MODULE_CLOSE() {
    if (nativeKV)
        nativeKV->deleteThis();
    if (toonKV)
        toonKV->deleteThis();
    nativeKV = toonKV = nullptr;
    return 0;
}
