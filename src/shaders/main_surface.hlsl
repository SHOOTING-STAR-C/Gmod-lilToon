#if SURFACE_P1
#include "coverage.hlsl"
// Store ST as a delta from identity so zero constants preserve default UVs.
float4 adjustST : register(c128);
float4 strengthST : register(c129);
float4 layer2MaskST : register(c130);
float4 layer3MaskST : register(c131);
#endif
// Optional main-surface features, compiled only for MAIN_DETAIL variants.
// Color and normal math follows lilToon 2.4.1 (see LICENSE-lilToon.txt).
#if LAYER_LAYOUT
#include "layer_slots.hlsl"
#else
#if STYLE && !STYLE_DETAIL
#define NO_EXTRA_DETAIL 1
#else
sampler2D adjustMap : register(s11);
sampler2D gradationMap : register(s12);
#endif
sampler2D opacityMap : register(s13);
#if !NO_EXTRA_DETAIL
sampler2D secondNormalMap : register(s14);
sampler2D secondStrengthMap : register(s15);
#endif
#endif

float4 mainHSVG : register(c74);
float4 alphaSettings : register(c75); // mode, scale, offset, first normal present
float4 alphaUV : register(c76);
float4 bumpUV : register(c77);
float4 bump2UV : register(c78);
float4 mainFlags : register(c79); // HSVG active, gradation strength, normal 2 scale, normal 2 active

#if !NO_EXTRA_DETAIL && (!COMPACT || defined(SLOT_ADJUST))
float3 toneCorrect(float3 rgb) {
    rgb=pow(abs(rgb),mainHSVG.w);
    // Calculate hue relative to the largest component; achromatic colors stay neutral.
    float hi=max(rgb.r,max(rgb.g,rgb.b));
    float range=hi-min(rgb.r,min(rgb.g,rgb.b));
    float3 delta=(rgb.gbr-rgb.brg)/max(6*range,1e-10);
    float hue=hi==rgb.r ? delta.r : (hi==rgb.g ? delta.g+1.0/3 : delta.b+2.0/3);
    float saturation=saturate(mainHSVG.y*range/max(hi,1e-10));
    float value=saturate(hi*mainHSVG.z);
    float3 wave=abs(frac(hue+mainHSVG.x+float3(0,2.0/3,1.0/3))*6-3);
    return value*lerp(1,saturate(wave-1),saturation);
}

float3 rampColor(float3 rgb) {
    // The ramp is stored in display space. Read raw bytes, then decode exactly once.
    float3 u=saturate(1.055*pow(abs(rgb),1.0/2.4)-0.055);
    float3 curve=float3(tex2Dlod(gradationMap,float4(u.r,0.5,0,0)).r,
                        tex2Dlod(gradationMap,float4(u.g,0.5,0,0)).g,
                        tex2Dlod(gradationMap,float4(u.b,0.5,0,0)).b);
    float3 decoded=curve*(curve*(curve*0.305306011+0.682171111)+0.012522878);
    return lerp(rgb,decoded,mainFlags.y);
}

#endif
#if LAYER_LAYOUT
float applyOpacity(float a, float2 uv) {
    float2 dx=ddx(uv), dy=ddy(uv);
    [branch] if(alphaSettings.x>0) {
        float m=tex2Dgrad(opacityMap,uv*alphaUV.xy+alphaUV.zw,dx*alphaUV.xy,dy*alphaUV.xy).r;
        m=saturate(m*alphaSettings.y+alphaSettings.z);
        float mode=alphaSettings.x;
        a=mode==1 ? m : mode==2 ? a*m : saturate(a+(mode==3 ? m : -m));
    }
    return a;
}
#endif

float4 mainSurface(float2 uv) {
    float4 base=tex2D(albedoMap,uv);
    float2 dx=ddx(uv), dy=ddy(uv);
#if !NO_EXTRA_DETAIL && (!COMPACT || defined(SLOT_ADJUST))
    [branch] if(mainFlags.x+mainFlags.y>0) {
        float3 adjusted=base.rgb;
        [branch] if(mainFlags.x>0) adjusted=toneCorrect(adjusted);
        [branch] if(mainFlags.y>0) adjusted=rampColor(adjusted);
#if SURFACE_P1
        base.rgb=lerp(base.rgb,adjusted,tex2Dgrad(adjustMap,maskCoord(uv,adjustST),dx*(1+adjustST.xy),dy*(1+adjustST.xy)).r);
#else
        base.rgb=lerp(base.rgb,adjusted,tex2Dgrad(adjustMap,uv,dx,dy).r);
#endif
    }
#endif
    base*=tint;
#if !LAYER_LAYOUT
    [branch] if(alphaSettings.x>0) {
        float m=tex2Dgrad(opacityMap,uv*alphaUV.xy+alphaUV.zw,dx*alphaUV.xy,dy*alphaUV.xy).r;
        m=saturate(m*alphaSettings.y+alphaSettings.z);
        float mode=alphaSettings.x;
        base.a=mode==1 ? m : mode==2 ? base.a*m : saturate(base.a+(mode==3 ? m : -m));
    }
#endif
    return base;
}

#if BUMP
float3 decodeDetailNormal(float4 packed, float scale) {
    float3 n=packed.rgb*2-1;
    n.xy*=scale;
    if(detail.w>0.5) {
        n.xy=(float2(packed.r*packed.a,packed.g)*2-1)*float2(scale,-scale);
        n.z=sqrt(saturate(1-dot(n.xy,n.xy)));
    }
    return n;
}

float3 combinedNormal(float2 uv, float2 meshUV) {
    float2 dx=ddx(uv), dy=ddy(uv);
    float2 dx2=ddx(meshUV), dy2=ddy(meshUV);
    float3 n=float3(0,0,1);
    [branch] if(alphaSettings.w>0) {
        float4 first=tex2Dgrad(normalMap,uv*bumpUV.xy+bumpUV.zw,dx*bumpUV.xy,dy*bumpUV.xy);
        n=decodeDetailNormal(first,controls.x);
    }
#if !NO_EXTRA_DETAIL && (!COMPACT || defined(SLOT_NORMAL2))
    [branch] if(mainFlags.w>0) {
        float4 sample2=tex2Dgrad(secondNormalMap,meshUV*bump2UV.xy+bump2UV.zw,
                                 dx2*bump2UV.xy,dy2*bump2UV.xy);
#if SURFACE_P1
        float weight=tex2Dgrad(secondStrengthMap,maskCoord(uv,strengthST),dx*(1+strengthST.xy),dy*(1+strengthST.xy)).r;
#else
        float weight=tex2Dgrad(secondStrengthMap,uv,dx,dy).r;
#endif
        float3 second=decodeDetailNormal(sample2,mainFlags.z*weight);
        n=float3(n.xy+second.xy,n.z*second.z);
    }
#endif
    return n;
}
#endif
