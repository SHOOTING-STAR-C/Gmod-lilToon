"""Compile the same C++ material row calculations offline with no engine or renderer."""
import re
import struct
import subprocess
from .paths import NATIVE


def capture(compiler, env, out, sources, *, legacy=False):
    s=(NATIVE/'lil_model.cpp').read_text(encoding="utf8")
    pre=s.split('#include "shader_base.h"')[0].replace('#include "shaderlib/cshader.h"','').replace('#include "mathlib/vmatrix.h"','')
    pre=pre.replace('#include "addon.h"', '')
    s=s.split('SHADER_DRAW {')[1].split('#include "outline_pass.inc"')[0]
    s=s[:s.index('        SHADOW_STATE')]+'        {\n            PixelBlock pixels{}; if(style.selected())uploadStyle(&pixels, params, fields, style, cap, cap2);\n'+s[s.index('            if (layout) {\n                LayerConstants'):]
    s=s[:s.index('            pShaderAPI->SetPixelShaderStateAmbient')] + s[s.index('            int base = 96'):]
    s=s.replace('pShaderShadow != nullptr','false')
    s=s.replace('Draw();','').replace('pShaderShadow','false').replace('profileBlock.','pShaderAPI->')
    s=s[s.index("    bool rawBC ="):]
    s=s.replace('#include "flashlight_pass.inc"', '')  # runtime-only projected lights
    s=s.replace("binding.lift","f(LOWLIGHTLIFT)")
    s=s.replace(", route", "")
    src=r'''
    #include <cstdio>
    #include <algorithm>
    #include <cstring>
    #include <cstdlib>
    #include <string>
    using std::clamp;
    struct IMaterialVar{
     float v[16]={}; std::string str;bool texture=false;
     bool IsTexture()const{return texture;}
     int GetType(){return str.find('|')!=str.npos;}
     const char *GetStringValue(){return str.c_str();}
     int GetIntValue()const{return (int)v[0];}
     float GetFloatValue()const{return v[0];}
     const IMaterialVar& GetMatrixValue(){return *this;}
     const float* Base()const{return v;}
     void GetVecValue(float *o,int n){memcpy(o,v,n*4);}
     void read(const char*t,bool tex){
     str=t;texture=tex && str.size(); if(tex)return;
     if(*t=='[')++t;
     for(int i=0;i<4;i++){char*e;v[i]=strtof(t,&e);if(e==t)break;t=e;}
     }
    };
    #define MATERIAL_VAR_TYPE_STRING 1
    namespace Diag { inline void warning(const char *, ...) {} }
    #define ComputeModulationColor(...) ((void)0)
    #define GammaToLinear(x) (x)
    #define IS_FLAG_SET(id) (params[id]->GetIntValue())
    struct Pass { int program; float data[148][4]; };
    static_assert(sizeof(Pass)==4+148*16);
    struct IShaderDynamicAPI{
     Pass passes[2];
     int count=0;
     void GetMatrix(int,float *v){for(int i=0;i<16;i++)v[i]=float(i%5==0);}
     void GetWorldSpaceCameraPosition(float*){}
     void SetVertexShaderConstant(int,const float*){}
     float CurrentTime(){return 0;}
    };
    struct PixelBlock{
     float rows[148][4]={};
     float CurrentTime(){return 0;}
     void SetPixelShaderConstant(int r,const float *v,int n=1){memcpy(rows[r],v,n*16);}
     void SetVertexShaderConstant(int,const float*){}
     void GetWorldSpaceCameraPosition(float *){}
     void GetMatrix(int,float *){}
     void submit(IShaderDynamicAPI* api,int i){
      if(api->count>=2) std::abort();
      auto &p=api->passes[api->count++];
      p.program=i;memcpy(p.data,rows,sizeof(rows));
     }
    };
    enum {MATERIAL_VIEW,BASETEXTURETRANSFORM,MATERIAL_VAR_NOCULL,MATERIAL_VAR_ALPHATEST,MATERIAL_VAR_TRANSLUCENT,
    #define SHADER_PARAM(id,kind,val,help) id,
    #include "parameters.inc"
    #undef SHADER_PARAM
    COUNT};
    '''+pre+r'''
    #include "packed_inputs.inc"
    #include "style_inputs.inc"
    void eval(IMaterialVar**params,IShaderDynamicAPI*pShaderAPI){
    struct { void stage(const char *) {} } trace;
    '''+s+r'''
    }
    #include <fcntl.h>
    #include <io.h>
    extern "C" int evaluate(const char *const *entries,int count,Pass *out,int legacy) noexcept {
     try {
     IMaterialVar variables[COUNT]; IMaterialVar *params[COUNT];
     for(int i=0;i<COUNT;i++)params[i]=variables+i;
    #define SHADER_PARAM(id,kind,val,help) params[id]->read(val,!strcmp(#kind,"SHADER_PARAM_TYPE_TEXTURE"));
    #include "parameters.inc"
    #undef SHADER_PARAM
     if(legacy) {
       params[LIGHTMINLIMIT]->read("0",false);
       params[LIGHTMAXLIMIT]->read("32",false);
       params[LOWLIGHTLIFT]->read("0.65",false);
     }
     for(int i=0;i<5;i++)params[i]->read("0",false);
     for(int i=0;i<count;i++) {
     const char *line=entries[i*2], *value=entries[i*2+1];
    #define SHADER_PARAM(id,kind,val,help) if(!strcmp(line,#id))params[id]->read(value,!strcmp(#kind,"SHADER_PARAM_TYPE_TEXTURE"));
    #include "parameters.inc"
    #undef SHADER_PARAM
     if(!strcmp(line,"TRANSLUCENT"))params[MATERIAL_VAR_TRANSLUCENT]->read(value,false);
     if(!strcmp(line,"ALPHATEST"))params[MATERIAL_VAR_ALPHATEST]->read(value,false);
     if(!strcmp(line,"NOCULL"))params[MATERIAL_VAR_NOCULL]->read(value,false);
     }
     IShaderDynamicAPI api;
     eval(params,&api);
     memcpy(out,api.passes,api.count*sizeof(Pass));
     return api.count;
     } catch (...) { return -1; }
    }
    #ifndef AUTHOR_LIBRARY
    #include <vector>
    int main(int argc, char **argv){
     const int legacy=argc==2 && !strcmp(argv[1],"--legacy");
     _setmode(_fileno(stdout),_O_BINARY);
     char line[2048];
     while(fgets(line,sizeof(line),stdin)){
      std::vector<std::string> tokens;
      while(fgets(line,sizeof(line),stdin)&&line[0]!='!'){
       char *value=strchr(line,' ');if(!value)return 2;*value++=0;value[strcspn(value,"\r\n")]=0;
       tokens.emplace_back(line);tokens.emplace_back(value);
      }
      std::vector<const char *> ptr;
      for(auto &s:tokens)ptr.push_back(s.c_str());
      Pass out[2];int count=evaluate(ptr.data(),int(ptr.size()/2),out,legacy);
      if(count<1)return 3;
      fwrite(out,sizeof(Pass),count,stdout);
      int sentinel=-1;fwrite(&sentinel,4,1,stdout);
     }
    }
    #endif
    '''
    (out/'profile.cpp').write_text(src, encoding="utf8")
    cl=compiler
    subprocess.run([cl,'/nologo','/std:c++17','/O2','/EHsc','/utf-8','/I'+str(NATIVE),'profile.cpp'],cwd=out,env=env,check=True)
    text = ""
    for source in sources:
        text += "start\n"
        for k, v in re.findall(r'"\$(\w+)"\s*"([^"]*)"',source):
            if len(k)>128 or "\x00" in v or "\n" in v or len(v)>1800:
                raise ValueError(k)
            text += k.upper()+" "+v+"\n"
        text+="!\n"
    result=subprocess.check_output([out/"profile.exe", *(["--legacy"] if legacy else [])],input=text.encode())
    offset=0
    for _ in sources:
        passes=[]
        while True:
            i,=struct.unpack_from("<i",result,offset)
            offset+=4
            if i==-1:break
            rows=[struct.unpack_from("<4I",result,j) for j in range(offset,offset+148*16,16)]
            offset+=148*16
            passes.append((i,rows))
        yield passes
    if offset!=len(result):
        raise ValueError("Unexpected profile records")
