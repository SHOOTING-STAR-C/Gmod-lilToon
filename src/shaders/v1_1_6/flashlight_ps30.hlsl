// A projected light replaces the normal draw for this engine pass.
// Use the same UV, tone, opacity and tangent-space normal logic as the surface.
#define SURFACE_P1 1
#define BUMP 1
sampler2D albedoMap : register(s0);
sampler2D normalMap : register(s1);
sampler2D shadeMask : register(s2);
sampler2D cookie : register(s7);
sampler2D shadowMap : register(s8);
float4 tint : register(c64);
float4 controls : register(c72); // bump scale, flip backfaces, monochrome, unlit
float4 detail : register(c125); // strength-weighted shadow tint, Unity BC
#include "../include/main_surface.hlsl"

// In this pass the six ambient cube slots carry the projection and attenuation.
row_major float4x4 worldToLight : register(c80);
float4 origin : register(c84); // w = 0 no shadows, 1 hardware PCF, 2 raw depth
float4 falloff : register(c85);
float4 light : register(c87); // w = shadow attenuation
float4 limits : register(c112); // normal influence, light ceiling, first shadow border and blur

// Keep the projector footprint continuous, but let the material control the
// light/shade break. Use the mesh normal for the silhouette to avoid sparkling.
float3 projectedDiffuse(float3 meshN, float3 mappedN, float3 L, float2 uv) {
    float nl=dot(meshN,L);
    float halfNL=0.5+0.5*lerp(nl,dot(mappedN,L),saturate(limits.x));
    float width=max(0.045,0.5*limits.w)+0.5*fwidth(halfNL);
    float lit=smoothstep(limits.z-width,limits.z+width,halfNL);
    float strength=tex2D(shadeMask,uv).r*(1-lit);
    float3 tint=lerp(1,detail.rgb,strength);
    float wrap=smoothstep(-0.22,0.28,nl);
    return tint*wrap*lerp(0.84,1.0,saturate(nl));
}

// Compress strong light before multiplying by albedo. Scale RGB together so
// saturated lamps retain their hue. Very dim light and the unlit pass stay intact.
float3 softLight(float3 rgb) {
    float peak=max(rgb.r,max(rgb.g,rgb.b));
    float excess=max(0,peak-0.24);
    float compressed=peak-excess*(excess/(excess+0.55));
    return rgb*(min(compressed,limits.y)/max(peak,1e-6));
}

struct Surface {
    float3 world : TEXCOORD1;
    float3 normal : TEXCOORD2;
    float4 tangent : TEXCOORD3;
    float4 coords : TEXCOORD5;
};

float4 main(Surface i, float face : VFACE, float2 pixel : VPOS) : COLOR0 {
    clip(coverage.z>0 ? -face : 1);
    float4 p=mul(worldToLight,float4(i.world,1));
    clip(p.w-1e-5);
    float3 q=p.xyz/max(p.w,1e-5);
    clip(min(q,1-q));
    float2 uv=i.coords.xy+(face<0 ? backFlags.xy : 0);
    float4 base=mainSurface(uv);
    base.a=cutAlpha(base.a,pixel);
    clip(coverage.x==3 ? base.a-coverage.y : 1);
    if(face<0) base.rgb=lerp(base.rgb,backTint.rgb,backTint.a);

    float3 meshN=normalize(i.normal);
    float3 n=meshN;
    float3 t=i.tangent.xyz-n*dot(n,i.tangent.xyz);
    t*=rsqrt(max(dot(t,t),1e-8));
    float2 mesh=i.coords.zw;
    mesh.y=lerp(mesh.y,1-mesh.y,detail.w);
    float3 bump=combinedNormal(uv,mesh);
    n=normalize(n*bump.z+t*bump.x+cross(n,t)*i.tangent.w*bump.y);
    if(face<0 && controls.y>0.5) { n=-n; meshN=-meshN; }

    float3 delta=origin.xyz-i.world;
    float invDist=rsqrt(max(dot(delta,delta),1e-6));
    float attenuation=saturate(dot(falloff.xyz,float3(1,invDist,invDist*invDist)));
    float fade=saturate((1-rcp(invDist)/max(falloff.w,1e-4))*2.5);
    float3 radiance=tex2D(cookie,q.xy).rgb*light.rgb;
    [flatten] if(origin.w>0) {
        float depth=tex2Dproj(shadowMap,float4(q,1)).r;
        float visible=origin.w==1 ? depth : step(q.z,depth);
        radiance*=lerp(visible,1,saturate(light.a)*(1-attenuation));
    }
    radiance*=attenuation*fade;
    radiance=lerp(radiance,dot(radiance,1.0/3),saturate(controls.z));
    float3 diffuse=projectedDiffuse(meshN,n,delta*invDist,uv);
    return float4(base.rgb*softLight(radiance)*diffuse*(1-saturate(controls.w)),base.a);
}
