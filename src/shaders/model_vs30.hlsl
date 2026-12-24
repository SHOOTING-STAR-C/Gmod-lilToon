#define SHADER_MODEL_VS_3_0 1
#include "common_vs_fxc.h"
float4 uvS : register(c48);
float4 uvT : register(c49);
float4 extraCount : register(c50);
// Private SM3 constants above the SDK bone palette (c58..216).
struct LocalLight { float4 source, color, falloff, axis, cone; };
uniform LocalLight extra[3] : register(c217);
#if MAIN_DETAIL
float4 mainST : register(c232);
float4 mainMotion : register(c233); // cos(angle), sin(angle), scroll.xy
#endif
#if OUTLINE
float4 outlineGeom : register(c234); // width in Source units, near correction, depth bias
float4 outlineEye : register(c235);
#endif
#if GEOMETRY_FX
#include "geometry_vs30.hlsl"
#endif
struct Input {
    float4 pos:POSITION, weights:BLENDWEIGHT, indices:BLENDINDICES;
    float4 normal:NORMAL, tangent:TANGENT, uv:TEXCOORD0;
    float3 flexPos:POSITION1, flexNormal:NORMAL1;
};
struct Output {
    float4 pos:POSITION;
    float2 uv:TEXCOORD0;
    float3 world:TEXCOORD1, normal:TEXCOORD2;
    float4 tangent:TEXCOORD3;
    float3 fill:TEXCOORD4;
#if GEOMETRY_FX
    float4 geometryClip:TEXCOORD6;
    float3 screenRight:TEXCOORD7, screenUp:TEXCOORD8;
#endif
#if MAIN_DETAIL
    float4 mainCoords:TEXCOORD5;
#endif
};
Output main(Input i) {
    Output o=(Output)0;
    float3 n; float4 t;
    DecompressVertex_NormalTangent(i.normal,i.tangent,n,t);
    ApplyMorph(i.flexPos,i.flexNormal,i.pos.xyz,n);
    float widthScale=1;
#if GEOMETRY_FX
    float3 particle; float2 expansion;
    prepareGeometry(i.pos.xyz,n,t.xyz,i.uv.xy,widthScale,particle,expansion);
#endif
    float3 wt,wb;
    SkinPositionNormalAndTangentSpace(SKINNING!=0,i.pos,n,t,i.weights,i.indices,o.world,o.normal,wt,wb);
    o.normal=normalize(o.normal);
#if GEOMETRY_FX
    if(particle.z>0) {
        float2 p=expansion;
        if(particle.z==2) {
            float2 dir=float2(dot(o.normal,cameraRight.xyz),dot(o.normal,cameraUp.xyz));
            dir*=rsqrt(max(1e-6,dot(dir,dir)));
            p=dir*p.y*1.5+float2(dir.y,-dir.x)*p.x;
        }
        o.world+=cameraRight.xyz*p.x+cameraUp.xyz*p.y;
    }
#endif
    o.tangent=float4(normalize(wt),t.w);
#if OUTLINE
    float correction=saturate(length(outlineEye.xyz-o.world)*0.0254);
    o.world+=o.normal*widthScale*outlineGeom.x*lerp(1,correction,outlineGeom.y);
#endif
    o.pos=mul(float4(o.world,1),cViewProj);
#if OUTLINE
    o.pos.z+=o.pos.w*outlineGeom.z;
#endif
    float4 uv=float4(i.uv.xy,0,1);
    o.uv=float2(dot(uv,uvS),dot(uv,uvT));
#if MAIN_DETAIL
    // CPU folds the sampling-space Y flip into ST and supplies the time-dependent rotation.
    float2 p=o.uv*mainST.xy+mainST.zw-0.5;
    o.mainCoords.xy=p*mainMotion.x+float2(-p.y,p.x)*mainMotion.y+0.5+mainMotion.zw;
    o.mainCoords.zw=i.uv.xy;
#endif
#if !OUTLINE
    [loop] for(int j=0;j<(int)extraCount.x;j++) {
        LocalLight light=extra[j];
        float3 delta=light.source.xyz-o.world*light.source.w;
        float d=length(delta);
        float3 dir=delta/max(d,1e-5);
        float strength=saturate(dot(o.normal,dir))/max(dot(light.falloff.xyz,float3(1,d,d*d)),0.001);
        if(light.falloff.w>0 && d>light.falloff.w) strength=0;
        if(light.cone.z>0) strength*=pow(saturate((-dot(dir,light.axis.xyz)-light.axis.w)*light.cone.x),light.cone.y);
        o.fill+=strength*light.color.rgb;
    }
#endif
#if GEOMETRY_FX
    if(particle.z>0) o.fill=particle;
    o.geometryClip=o.pos; o.screenRight=cameraRight.xyz; o.screenUp=cameraUp.xyz;
#endif
    return o;
}
