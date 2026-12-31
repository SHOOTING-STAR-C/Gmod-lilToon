// Back-facing hull only. The outline pass does not borrow any surface samplers.
#if SURFACE_P1
#include "../include/coverage.hlsl"
#endif
sampler2D baseTex : register(s0);
sampler2D inkTex : register(s1);
sampler2D outlineMask : register(s2);
float4 ink : register(c132);
float4 options : register(c133); // light, multiply source opacity, premultiply, source alpha
float4 maskSettings : register(c134);
float4 maskTransform : register(c135);
float4 lightCube[6] : register(c80);
float4 sun : register(c86);
float4 sunColor : register(c87);
float4 limits : register(c112);
#if OUTLINE_EXT
float4 inkST : register(c136);
float4 inkMotion : register(c137);
float4 inkHSVG : register(c138);
float4 litInk : register(c139);
float4 litParams : register(c140); // scale, offset, use texture, tone enabled
float4 inkRight : register(c141);
float4 inkUp : register(c142);
float3 correctInk(float3 rgb) {
    rgb=pow(abs(rgb),inkHSVG.w);
    // Calculate hue relative to the largest component; achromatic colors stay neutral.
    float hi=max(rgb.r,max(rgb.g,rgb.b));
    float range=hi-min(rgb.r,min(rgb.g,rgb.b));
    float3 delta=(rgb.gbr-rgb.brg)/max(6*range,1e-10);
    float hue=hi==rgb.r ? delta.r : (hi==rgb.g ? delta.g+1.0/3 : delta.b+2.0/3);
    float saturation=saturate(inkHSVG.y*range/max(hi,1e-10));
    float value=saturate(hi*inkHSVG.z);
    float3 wave=abs(frac(hue+inkHSVG.x+float3(0,2.0/3,1.0/3))*6-3);
    return value*lerp(1,saturate(wave-1),saturation);
}
#endif
struct Hull {
    float3 world : TEXCOORD1;
    float3 normal : TEXCOORD2;
    float4 coords : TEXCOORD5;
};
#if SURFACE_P1
float4 main(Hull i, float face : VFACE, float2 pixel : VPOS) : COLOR0 {
    clip(-face);
    float2 uv=i.coords.xy+backFlags.xy;
#else
float4 main(Hull i, float face : VFACE) : COLOR0 {
    clip(-face);
    float2 uv=i.coords.xy;
#endif
#if OUTLINE_EXT
    float2 q=i.coords.zw*inkST.xy+inkST.zw-0.5;
    float2 mapped=q*inkMotion.x+float2(-q.y,q.x)*inkMotion.y+0.5+inkMotion.zw;
    float4 sampleInk=tex2D(inkTex,mapped);
    [branch] if(litParams.w>0) sampleInk.rgb=correctInk(sampleInk.rgb);
    float4 color=ink*sampleInk;
#else
    float4 color=ink*tex2D(inkTex,uv);
#endif
    float a=lerp(1,tex2D(baseTex,uv).a*options.w,options.y);
    float mode=maskSettings.x;
    float m=saturate(tex2D(outlineMask,uv*maskTransform.xy+maskTransform.zw).r*maskSettings.y+maskSettings.z);
    if(mode>0) a=mode==1 ? m : mode==2 ? a*m : saturate(a+(mode==3 ? m : -m));
#if SURFACE_P1
    color.a=cutAlpha(color.a*a,pixel);
    clip(coverage.x==3 ? color.a-coverage.y : 1);
#else
    color.a*=a;
#endif
    float3 n=normalize(i.normal);
    float3 axis=n*n;
    float3 ambient=axis.x*(n.x>0 ? lightCube[0].rgb : lightCube[1].rgb)
                  +axis.y*(n.y>0 ? lightCube[2].rgb : lightCube[3].rgb)
                  +axis.z*(n.z>0 ? lightCube[4].rgb : lightCube[5].rgb);
    float3 L=sun.xyz-i.world*sun.w;
#if OUTLINE_EXT
    // lilToon LIL_APPLY_OUTLINE_COLOR projects both axes into the view plane.
    [branch] if(litInk.a>0) {
        float2 nv=float2(dot(n,inkRight.xyz),dot(n,inkUp.xyz));
        float2 lv=float2(dot(L,inkRight.xyz),dot(L,inkUp.xyz));
        float ndl=dot(nv,lv)*rsqrt(max(1e-12,dot(nv,nv)*dot(lv,lv)))*0.5+0.5;
        float w=saturate(ndl*litParams.x+litParams.y)*litInk.a;
        color.rgb=lerp(color.rgb,litInk.rgb*lerp(1,sampleInk.rgb,litParams.z),w);
    }
#endif
    float nl=saturate(dot(n,L)*rsqrt(max(dot(L,L),1e-8)));
    color.rgb*=lerp(1,clamp(ambient+nl*sunColor.rgb,limits.x,limits.y),options.x);
    color.rgb*=lerp(1,color.a,options.z);
    return color;
}
