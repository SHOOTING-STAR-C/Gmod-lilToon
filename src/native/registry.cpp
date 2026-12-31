// Original narrow ShaderDLL004 adapter. No VMaterialSystem082->080 cast/alias.
// ABI order verified from Valve's own SDK shaderlib.lib CShaderDLL vtable.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "shaderlib/cshader.h"
#include "shaderapi/ishaderapi.h"
#include "tier1/tier1.h"
#include "tier1/interface.h"
#include <stdio.h>
#include <vector>
#include "filesystem.h"
#include "addon_abi.inc"
#include "engine/diagnostics.inc"
#include "rtx/rtx_liltoon_probe.h"
#include "engine/addon_files.inc"

class IShaderSystem;
IShaderAPI *outlineTextureAPI = nullptr;
IMaterialSystemHardwareConfig *g_pHardwareConfig = 0;
const MaterialSystem_Config_t *g_pConfig = 0;
IShaderSystem *g_pSLShaderSystem = 0;
extern ICvar *g_pCVar;
ICvar *GetCVar() {
    return g_pCVar;
}

class ShaderRegistry004 {
  public:
    // Distinct names prevent MSVC overload grouping from reordering ABI slots.
    virtual bool ConnectNew(CreateInterfaceFn, bool) = 0;
    virtual void DisconnectNew(bool) = 0;
    virtual int ShaderCount() const = 0;
    virtual IShader *GetShader(int) = 0;
    virtual bool ConnectOld(CreateInterfaceFn) = 0;
    virtual void DisconnectOld() = 0;
};
class Registry final : public IShaderDLL, public ShaderRegistry004 {
    IShader *shaders[8] = {};
    int count = 0;
    bool connected = false;

  public:
    Registry() { MathLib_Init(); }
    void InsertShader(IShader *shader) override {
        if (count < 8)
            shaders[count++] = shader;
    }
    bool ConnectNew(CreateInterfaceFn factory, bool materialSystem) override {
        Diag::start();
        return Diag::guard("connect", nullptr, [&] { return connect(factory, materialSystem); });
    }
    bool connect(CreateInterfaceFn factory, bool materialSystem) {
        Diag::info("connect begin materialSystem=%d connected=%d shaders=%d", materialSystem, connected, count);
        if (!factory) {
            Diag::failure("connect failed: missing interface factory");
            return false;
        }
        g_pHardwareConfig = (IMaterialSystemHardwareConfig *)factory("MaterialSystemHardwareConfig012", 0);
        g_pConfig = (const MaterialSystem_Config_t *)factory("VMaterialSystemConfig002", 0);
        g_pSLShaderSystem = (IShaderSystem *)factory("ShaderSystem002", 0);
        if (!g_pHardwareConfig || !g_pConfig || !g_pSLShaderSystem) {
            Diag::failure("connect failed: MaterialSystemHardwareConfig012=%d VMaterialSystemConfig002=%d "
                          "ShaderSystem002=%d", !!g_pHardwareConfig, !!g_pConfig, !!g_pSLShaderSystem);
            return false;
        }
        // Do not register the SDK library's duplicate engine ConVars. GMod's
        // ConVar ABI differs; material shaders here need no private ConVars.
        Addon::files = static_cast<IBaseFileSystem *>(factory(BASEFILESYSTEM_INTERFACE_VERSION, nullptr));
        if (!Addon::files) {
            // The material factory may expose only shader interfaces. Ask the
            // already loaded filesystem for the same public SDK interface.
            HMODULE module = GetModuleHandleW(L"filesystem_stdio.dll");
            auto get = module ? reinterpret_cast<CreateInterfaceFn>(GetProcAddress(module, "CreateInterface")) : nullptr;
            if (get)
                Addon::files = static_cast<IBaseFileSystem *>(get(BASEFILESYSTEM_INTERFACE_VERSION, nullptr));
        }
        // Optional public SDK interface. IShaderDynamicAPI alone only binds standard vertex textures.
        outlineTextureAPI = static_cast<IShaderAPI *>(factory(SHADERAPI_INTERFACE_VERSION, nullptr));
        if (!outlineTextureAPI) {
            HMODULE module = GetModuleHandleW(L"shaderapidx9.dll");
            auto get = module ? reinterpret_cast<CreateInterfaceFn>(GetProcAddress(module, "CreateInterface")) : nullptr;
            if (get) outlineTextureAPI = static_cast<IShaderAPI *>(get(SHADERAPI_INTERFACE_VERSION, nullptr));
        }
        Diag::info("outline vertex texture interface=%d", !!outlineTextureAPI);
        ++Addon::generation;
        connected = true;
        Diag::info("connect ready generation=%u filesystem=%d", Addon::generation, !!Addon::files);
        reportRtxLilToon();
        return true;
    }
    void DisconnectNew(bool materialSystem) override {
        Diag::info("disconnect generation=%u materialSystem=%d", Addon::generation, materialSystem);
        connected = false;
        clearRtxLilToon();
        outlineTextureAPI = nullptr;
        Addon::files = nullptr;
        ++Addon::generation;
        g_pHardwareConfig = 0;
        g_pConfig = 0;
        g_pSLShaderSystem = 0;
    }
    int ShaderCount() const override { return count; }
    IShader *GetShader(int i) override { return i >= 0 && i < count ? shaders[i] : nullptr; }
    bool ConnectOld(CreateInterfaceFn f) override { return ConnectNew(f, false); }
    void DisconnectOld() override { DisconnectNew(false); }
};
Registry &registry() {
    static Registry r;
    return r;
}
IShaderDLL *GetShaderDLL() {
    return &registry();
}
static void *CreateLilRegistry() {
    return static_cast<ShaderRegistry004 *>(&registry());
}
static InterfaceReg registration(CreateLilRegistry, "ShaderDLL004");
