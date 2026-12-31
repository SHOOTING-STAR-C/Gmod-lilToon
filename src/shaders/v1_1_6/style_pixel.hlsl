// Shadow maps and directional highlights for the normal forward pass.
// Adapted from lilToon 2.4.1 lilGetShading / lilCalcSpecular (LICENSE-lilToon.txt).
float4 shadowAxes : register(c132); // per-band normal strengths and post AO
float4 shadowAO : register(c133);
float4 shadowAO2 : register(c134);
float4 shadowMapOn : register(c135); // strength, border, blur, force back
float4 shadeMapOn : register(c136); // RGB layers, anisotropy enabled
float4 anisoMapOn : register(c137); // flow, scale, noise, signed scale
float4 anisoUse : register(c138); // reflection, cap1, cap2, reserved
float4 lobe1 : register(c139); // tangent width, bitangent width, shift, noise
float4 lobe2 : register(c140);
float4 lobePower : register(c141); // first, second, cap1 enabled, cap2 enabled

#if MULTI_STYLE
#include "../include/style_routes.hlsl"
#else
#ifdef SLOT_STRENGTH
sampler2D styleSTRENGTH : register(SLOT_STRENGTH);
#endif
#ifdef SLOT_BORDER
sampler2D styleBORDER : register(SLOT_BORDER);
#endif
#ifdef SLOT_BLUR
sampler2D styleBLUR : register(SLOT_BLUR);
#endif
#ifdef SLOT_COLOR1
sampler2D styleCOLOR1 : register(SLOT_COLOR1);
#endif
#ifdef SLOT_COLOR2
sampler2D styleCOLOR2 : register(SLOT_COLOR2);
#endif
#ifdef SLOT_COLOR3
sampler2D styleCOLOR3 : register(SLOT_COLOR3);
#endif
#ifdef SLOT_FLOW
sampler2D styleFLOW : register(SLOT_FLOW);
#endif
#ifdef SLOT_SCALE
sampler2D styleSCALE : register(SLOT_SCALE);
#endif
#ifdef SLOT_NOISE
sampler2D styleNOISE : register(SLOT_NOISE);
#endif

// One optional style map can share the vacant glitter register. The CPU
// validates exclusivity. All nine semantics sample the same unmodified UV.
#ifdef SLOT_SINGLE
sampler2D styleSingle : register(SLOT_SINGLE);
#define SLOT_STRENGTH SLOT_SINGLE
#define styleSTRENGTH styleSingle
#define SLOT_BORDER SLOT_SINGLE
#define styleBORDER styleSingle
#define SLOT_BLUR SLOT_SINGLE
#define styleBLUR styleSingle
#define SLOT_COLOR1 SLOT_SINGLE
#define styleCOLOR1 styleSingle
#define SLOT_COLOR2 SLOT_SINGLE
#define styleCOLOR2 styleSingle
#define SLOT_COLOR3 SLOT_SINGLE
#define styleCOLOR3 styleSingle
#define SLOT_FLOW SLOT_SINGLE
#define styleFLOW styleSingle
#define SLOT_SCALE SLOT_SINGLE
#define styleSCALE styleSingle
#define SLOT_NOISE SLOT_SINGLE
#define styleNOISE styleSingle
#endif
float4 styleSample(sampler2D tex, float2 uv, float2 dx, float2 dy, float active, float4 missing) {
    [branch] if(active>0) return tex2Dgrad(tex,uv,dx,dy);
    return missing;
}

#define READ_STYLE styleSample
#endif

float3 shadedSurface(float4 base,float3 orig,float3 n,float3 L,float face,float2 uv,
                     float3 lighting,float3 ambient,out float shadowMix) {
    float2 dx=ddx(uv), dy=ddy(uv);
    float strength=controls.y*shadowExtras.z;
    float3 ao=1, blur=float3(bands.y,bands.w,shadowExtras.y);
#ifdef SLOT_STRENGTH
    strength*=READ_STYLE(styleSTRENGTH,uv,dx,dy,shadowMapOn.x,1).r;
#endif
#ifdef SLOT_BORDER
    float3 rawAO=READ_STYLE(styleBORDER,uv,dx,dy,shadowMapOn.y,1).rgb;
    if(shadowMapOn.y>0)
        ao=saturate(rawAO*float3(shadowAO.xz,shadowAO2.x)+float3(shadowAO.yw,shadowAO2.y));
#endif
#ifdef SLOT_BLUR
    blur*=READ_STYLE(styleBLUR,uv,dx,dy,shadowMapOn.z,1).rgb;
#endif
    float3 lambert=saturate(lerp(dot(orig,L),dot(n,L),shadowAxes.xyz)*0.5+0.5);
    if(shadowAxes.w<0.5) lambert*=ao;
    float4 weights=float4(shadowBand(lambert.x,bands.x,blur.x),shadowBand(lambert.y,bands.z,blur.y),
        shadowBand(lambert.z,shadowExtras.x,blur.z),shadowBand(lambert.x,bands.x,blur.x,miscControls.z));
    if(shadowAxes.w>0.5) weights*=ao.rgbr;
    if(face<0) weights*=1-shadowMapOn.w;
    float4 a=0,b=0,c=0;
#ifdef SLOT_COLOR1
    a=READ_STYLE(styleCOLOR1,uv,dx,dy,shadeMapOn.x,0);
#endif
#ifdef SLOT_COLOR2
    b=READ_STYLE(styleCOLOR2,uv,dx,dy,shadeMapOn.y,0);
#endif
#ifdef SLOT_COLOR3
    c=READ_STYLE(styleCOLOR3,uv,dx,dy,shadeMapOn.z,0);
#endif
    float3 shade=lerp(base.rgb,a.rgb,a.a)*shade1.rgb;
    shade=lerp(shade,lerp(base.rgb,b.rgb,b.a)*shade2.rgb,(1-weights.y)*shade2.a);
    shade=lerp(shade,lerp(base.rgb,c.rgb,c.a)*shade3.rgb,(1-weights.z)*shade3.a);
    float3 direct=base.rgb*lighting;
    float3 indirect=shade*lerp(1,base.rgb,miscControls.w)*lighting;
    indirect=min(lerp(indirect,base.rgb,saturate(ambient*shadowExtras.w)),direct);
    indirect=lerp(indirect,direct,weights.w*shadowEdge.rgb);
    shadowMix=1-(1-weights.x)*strength;
    return lerp(indirect,direct,shadowMix);
}

struct Fiber { float3 t,b,bent; float amount,noise; };
Fiber fiberBasis(float3 n,float3 orig,float3 tangent,float hand,float3 view,float2 uv) {
    Fiber f;
    float2 dx=ddx(uv),dy=ddy(uv);
    float3 t=tangent;
#ifdef SLOT_FLOW
    float4 packed=READ_STYLE(styleFLOW,uv,dx,dy,anisoMapOn.x,float4(1,0.5,0.5,1));
    float3 flow=decodeDetailNormal(packed,1);
    t=tangent*flow.x+cross(orig,tangent)*hand*flow.y+orig*flow.z;
#endif
    t-=n*dot(n,t);
    if(dot(t,t)<1e-6) t=tangent-n*dot(tangent,n);
    f.t=unit(t);
    f.b=cross(n,f.t);
    f.amount=clamp(anisoMapOn.w,-1,1);
#ifdef SLOT_SCALE
    f.amount*=READ_STYLE(styleSCALE,uv,dx,dy,anisoMapOn.y,1).r;
#endif
    f.noise=0.5;
#ifdef SLOT_NOISE
    f.noise=READ_STYLE(styleNOISE,uv,dx,dy,anisoMapOn.z,1).r-0.5;
#endif
    float3 axis=f.amount>0 ? f.b : f.t;
    float3 projected=view-axis*dot(view,axis);
    f.bent=dot(projected,projected)>1e-6 ? unit(lerp(n,unit(projected),abs(f.amount))) : n;
    return f;
}

float fiberLobe(Fiber f,float3 N,float3 H,float nh,float2 widths,float4 shape) {
    float2 w=max(widths*shape.xy,0.002);
    float shift=shape.z+f.noise*shape.w;
    float2 h=float2(dot(unit(f.t-N*shift),H),dot(unit(f.b-N*shift),H));
    float area=w.x*w.y;
    float3 v=float3(h*w.yx,nh*area);
    float d=area/max(dot(v,v),1e-12);
    return area*d*d;
}

float fiberGGX(Fiber f,float3 N,float3 H,float3 V,float3 L,float rough) {
    float2 w=max(rough*float2(1+f.amount,1-f.amount),0.002);
    float nl=saturate(dot(N,L)),nv=saturate(dot(N,V)),nh=saturate(dot(N,H));
    float lv=nl*length(float3(w*float2(dot(f.t,V),dot(f.b,V)),nv));
    float ll=nv*length(float3(w*float2(dot(f.t,L),dot(f.b,L)),nl));
    float ggx=fiberLobe(f,N,H,nh,w,lobe1)*lobePower.x;
    [branch] if(lobePower.y>0) ggx+=fiberLobe(f,N,H,nh,w,lobe2)*lobePower.y;
    return nl*ggx*0.5/(lv+ll+1e-5);
}
