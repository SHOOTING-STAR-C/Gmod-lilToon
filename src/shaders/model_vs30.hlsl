#define SHADER_MODEL_VS_3_0 1
#include "common_vs_fxc.h"
float4 uvS : register(c48);
float4 uvT : register(c49);
#if PIXEL_FILL
// Interpolate only affine quantities. Distance and cone belong in the PS.
struct LocalLight { float4 source, colorBias, axis; };
uniform LocalLight extra[3] : register(c217);
float4 lightVector(LocalLight light,float3 world) {
    float3 delta=light.source.xyz-world*light.source.w;
    return float4(delta,dot(delta,light.axis.xyz));
}
#else
float4 extraCount : register(c50);
// Private SM3 constants above the SDK bone palette (c58..216).
struct LocalLight { float4 source, color, falloff, axis, cone; };
uniform LocalLight extra[3] : register(c217);
#endif
#if MAIN_DETAIL
float4 mainST : register(c232);
float4 mainMotion : register(c233); // cos(angle), sin(angle), scroll.xy
#endif
#if OUTLINE
float4 outlineGeom : register(c234); // width in Source units, near correction, depth bias
float4 outlineEye : register(c235);
#if OUTLINE_WIDTH_MASK
sampler2D widthMask : register(s0);
float vertexWidth(float2 uv) {
    // VS 3.0 vertex samplers may be point-only. Fetch four texel centers at mip zero.
    float2 size = float2(outlineGeom.w, abs(outlineEye.w));
    if (outlineEye.w < 0) uv.y = 1 - uv.y;
    float2 p = uv * size - 0.5;
    float2 f = frac(p);
    float2 a = (floor(p) + 0.5) / size;
    float2 b = a + 1 / size;
    float tl = tex2Dlod(widthMask, float4(a,0,0)).r;
    float tr = tex2Dlod(widthMask, float4(b.x,a.y,0,0)).r;
    float bl = tex2Dlod(widthMask, float4(a.x,b.y,0,0)).r;
    float br = tex2Dlod(widthMask, float4(b,0,0)).r;
    return saturate(lerp(lerp(tl,tr,f.x),lerp(bl,br,f.x),f.y));
}
#endif
#endif
#if GEOMETRY_FX
#include "include/geometry_vs30.hlsl"
#endif
struct Input {
    float4 pos:POSITION, weights:BLENDWEIGHT, indices:BLENDINDICES;
    float4 normal:NORMAL, tangent:TANGENT, uv:TEXCOORD0;
    float3 flexPos:POSITION1, flexNormal:NORMAL1;
};
#if PIXEL_FILL
struct Output {
    float4 pos:POSITION;
    float4 uv:TEXCOORD0;
    float4 world:TEXCOORD1, normal:TEXCOORD2;
    float4 tangent:TEXCOORD3;
#if !OUTLINE
    float4 light0:TEXCOORD4, light1:TEXCOORD6, light2:TEXCOORD7;
    float4 color0:TEXCOORD8, color1:TEXCOORD9;
#endif
#else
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
    SkinPositionNormalAndTangentSpace(SKINNING!=0,i.pos,n,t,i.weights,i.indices,o.world.xyz,o.normal.xyz,wt,wb);
    o.normal.xyz=normalize(o.normal.xyz);
#if GEOMETRY_FX
    if(particle.z>0) {
        float2 p=expansion;
        if(particle.z==2) {
            float2 dir=float2(dot(o.normal.xyz,cameraRight.xyz),dot(o.normal.xyz,cameraUp.xyz));
            dir*=rsqrt(max(1e-6,dot(dir,dir)));
            p=dir*p.y*1.5+float2(dir.y,-dir.x)*p.x;
        }
        o.world.xyz+=cameraRight.xyz*p.x+cameraUp.xyz*p.y;
    }
#endif
    o.tangent=float4(normalize(wt),t.w);
#if OUTLINE
    float correction=saturate(length(outlineEye.xyz-o.world.xyz)*0.0254);
#if OUTLINE_WIDTH_MASK
    // prepareGeometry already decoded U. Replace baked width, never multiply twice.
    widthScale=vertexWidth(i.uv.xy);
#endif
    o.world.xyz+=o.normal.xyz*widthScale*outlineGeom.x*lerp(1,correction,outlineGeom.y);
#endif
    o.pos=mul(float4(o.world.xyz,1),cViewProj);
#if OUTLINE
    o.pos.z+=o.pos.w*outlineGeom.z;
#endif
    float4 uv=float4(i.uv.xy,0,1);
    o.uv.xy=float2(dot(uv,uvS),dot(uv,uvT));
#if MAIN_DETAIL
    // CPU folds the sampling-space Y flip into ST and supplies the time-dependent rotation.
    float2 p=o.uv.xy*mainST.xy+mainST.zw-0.5;
    o.mainCoords.xy=p*mainMotion.x+float2(-p.y,p.x)*mainMotion.y+0.5+mainMotion.zw;
    o.mainCoords.zw=i.uv.xy;
#endif
#if PIXEL_FILL
#if !OUTLINE
    o.light0=lightVector(extra[0],o.world.xyz);
    o.light1=lightVector(extra[1],o.world.xyz);
    o.light2=lightVector(extra[2],o.world.xyz);
    o.color0=extra[0].colorBias;
    o.color1=extra[1].colorBias;
    // The third color shares spare channels with UV, position and normal.
    o.uv.zw=extra[2].colorBias.xy;
    o.world.w=extra[2].colorBias.z;
    o.normal.w=extra[2].colorBias.w;
#if GEOMETRY_FX
    if(particle.z>0) o.light0.xyz=particle;
#endif
#endif
#else
    [loop] for(int j=0;j<(int)extraCount.x;j++) {
        LocalLight light=extra[j];
        float3 delta=light.source.xyz-o.world*light.source.w;
        float d=length(delta);
        float3 dir=delta/max(d,1e-5);
        float strength=rcp(max(dot(light.falloff.xyz,float3(1,d,d*d)),0.001));
        if(extraCount.y>0) strength*=saturate(dot(o.normal,dir));
        if(light.falloff.w>0 && d>light.falloff.w) strength=0;
        if(light.cone.z>0) strength*=pow(saturate((-dot(dir,light.axis.xyz)-light.axis.w)*light.cone.x),light.cone.y);
        o.fill+=strength*light.color.rgb;
    }
#if GEOMETRY_FX
#if !OUTLINE
    if(particle.z>0) o.fill=particle;
#endif
    o.geometryClip=o.pos; o.screenRight=cameraRight.xyz; o.screenUp=cameraUp.xyz;
#endif
#endif
    return o;
}
