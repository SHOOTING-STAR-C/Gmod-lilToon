"""Compile the same C++ material row calculations offline with no engine or renderer."""
from pathlib import Path
import re
import struct
import subprocess
from .paths import NATIVE


def capture(compiler, env, out, sources):
    s=(NATIVE/'lil_model.cpp').read_text()
    pre=s.split('BEGIN_SHADER(')[0].replace('#include "shaderlib/cshader.h"','').replace('#include "mathlib/vmatrix.h"','')
    s=s.split('SHADER_DRAW {')[1].split('#include "outline_pass.inc"')[0]
    s=s[:s.index('        SHADOW_STATE')]+'        {\n            PixelBlock pixels{}; if(style.selected())uploadStyle(&pixels, params, fields, style, cap, cap2);\n'+s[s.index('            if (layout) {\n                LayerConstants'):]
    s=s[:s.index('            pShaderAPI->SetPixelShaderStateAmbient')] + s[s.index('            int base = 96'):]
    s=s.replace('Draw();','').replace('pShaderShadow','false').replace('profileBlock.','pShaderAPI->')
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
    #define Warning(...) ((void)0)
    #define ComputeModulationColor(...) ((void)0)
    #define GammaToLinear(x) (x)
    #define IS_FLAG_SET(id) (params[id]->GetIntValue())
    struct IShaderDynamicAPI{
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
     void submit(IShaderDynamicAPI*,int i){fwrite(&i,4,1,stdout);fwrite(rows,16,148,stdout);}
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
    '''+s+r'''
    }
    #include <fcntl.h>
    #include <io.h>
    int main(){
     _setmode(_fileno(stdout),_O_BINARY);
     char line[2048];
     IMaterialVar variables[COUNT]; IMaterialVar *params[COUNT];
     for(int i=0;i<COUNT;i++)params[i]=variables+i;
     while(fgets(line,sizeof(line),stdin)){
    #define SHADER_PARAM(id,kind,val,help) params[id]->read(val,!strcmp(#kind,"SHADER_PARAM_TYPE_TEXTURE"));
    #include "parameters.inc"
    #undef SHADER_PARAM
     for(int i=0;i<5;i++)params[i]->read("0",false);
     while(fgets(line,sizeof(line),stdin)&&line[0]!='!'){
     char *value=strchr(line,' ');if(!value)return 2;*value++=0;value[strcspn(value,"\r\n")]=0;
    #define SHADER_PARAM(id,kind,val,help) if(!strcmp(line,#id))params[id]->read(value,!strcmp(#kind,"SHADER_PARAM_TYPE_TEXTURE"));
    #include "parameters.inc"
    #undef SHADER_PARAM
     if(!strcmp(line,"TRANSLUCENT"))params[MATERIAL_VAR_TRANSLUCENT]->read(value,false);
     if(!strcmp(line,"ALPHATEST"))params[MATERIAL_VAR_ALPHATEST]->read(value,false);
     if(!strcmp(line,"NOCULL"))params[MATERIAL_VAR_NOCULL]->read(value,false);
     }
     IShaderDynamicAPI api;
     eval(params,&api);
     int sentinel=-1;fwrite(&sentinel,4,1,stdout);
     }
    }
    '''
    (out/'profile.cpp').write_text(src)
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
    result=subprocess.check_output([out/"profile.exe"],input=text.encode())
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


def profiles(compiler, env, out, material_dirs):
    from .contract import PS_COUNT, surface_options
    from .paths import MATERIALS

    files=set(MATERIALS.glob("*.vmt"))
    for root in material_dirs:
        if not root.is_dir():
            raise ValueError(root)
        files.update(root.rglob("*.vmt"))
    authored=[]
    for path in sorted(files):
        s=path.read_text(encoding='utf-8-sig')
        if s.lstrip().startswith('"Gmod-lilToon"'):
            authored.append(s)
    references=[]
    for i in range(PS_COUNT):
        opts=surface_options(i)
        values={}
        for flag,key in (('MATCAP','matcaptex'),('CAP2','matcap2ndtex'),('BUMP','bumpmap'),
                         ('GLITTER','useglitter'),('REFLECTION','usereflection'),('EDGES','userim'),
                         ('SHARED_METAL','metallicfromreflection'),('LAYER_LAYOUT','usemain2ndtex'),
                         ('MAIN_DETAIL','alphamaskmode'),('STYLE','shadowstrengthmask')):
            if opts.get(flag):
                values[key]=1
        references.append('\n'.join('"$%s" "%s"'%(k,v) for k,v in values.items()))
    data=list(capture(compiler,env,out,references+authored))
    groups=[[passes[0][1]] for passes in data[:PS_COUNT]]
    for passes in data[PS_COUNT:]:
        for program,rows in passes:
            groups[program].insert(0,rows)
    print(f"PS32: {len(authored)} authored VMTs, {len(groups)} logical programs")
    return groups

