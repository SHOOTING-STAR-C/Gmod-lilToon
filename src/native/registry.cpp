// Original narrow ShaderDLL004 adapter. No VMaterialSystem082->080 cast/alias.
// ABI order verified from Valve's own SDK shaderlib.lib CShaderDLL vtable.
#include "shaderlib/cshader.h"
#include "tier1/tier1.h"
#include "tier1/interface.h"
#include <stdio.h>

class IShaderSystem;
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
        if (!factory)
            return false;
        g_pHardwareConfig = (IMaterialSystemHardwareConfig *)factory("MaterialSystemHardwareConfig012", 0);
        g_pConfig = (const MaterialSystem_Config_t *)factory("VMaterialSystemConfig002", 0);
        g_pSLShaderSystem = (IShaderSystem *)factory("ShaderSystem002", 0);
        if (!g_pHardwareConfig || !g_pConfig || !g_pSLShaderSystem)
            return false;
        // Do not register the SDK library's duplicate engine ConVars. GMod's
        // ConVar ABI differs; material shaders here need no private ConVars.
        connected = true;
        FILE *f = fopen("lilsource_library_load.log", "a");
        if (f) {
            fprintf(f, "Gmod-lilToon ShaderDLL004 connected, shader count=%d\n", count);
            fclose(f);
        }
        return true;
    }
    void DisconnectNew(bool materialSystem) override {
        connected = false;
        g_pHardwareConfig = 0;
        g_pConfig = 0;
        g_pSLShaderSystem = 0;
    }
    int ShaderCount() const override {
        FILE *f = fopen("lilsource_library_load.log", "a");
        if (f) {
            fprintf(f, "ShaderCount queried=%d\n", count);
            fclose(f);
        }
        return count;
    }
    IShader *GetShader(int i) override {
        IShader *shader = i >= 0 && i < count ? shaders[i] : 0;
        FILE *f = fopen("lilsource_library_load.log", "a");
        if (f) {
            fprintf(f, "GetShader %d = %s\n", i, shader ? shader->GetName() : "NULL");
            fclose(f);
        }
        return shader;
    }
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
