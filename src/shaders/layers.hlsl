// lilToon 2.4.1 normal forward path (see LICENSE-lilToon.txt).
// Static sampler registers, uniform per-material branches. No per-pixel trigonometry.
float4 layerMode : register(c32); // transparent, alpha-test, cap1, cap2
float4 layerOn : register(c33);   // main2, main3, emission, emission2
float4 tint2 : register(c34);
float4 st2 : register(c35);
float4 motion2 : register(c36);
float4 params2 : register(c37);   // blend mode, lighting, alpha mode, cull
float4 decal2 : register(c38);    // clip rectangle, MSDF, copy, flip copy
float4 tint3 : register(c39);
float4 st3 : register(c40);
float4 motion3 : register(c41);
float4 params3 : register(c42);
float4 decal3 : register(c43);
float4 emitTint : register(c44);
float4 emitST : register(c45);
float4 emitMotion : register(c46);
float4 emitParams : register(c47); // mode, strength * blink, fluorescence, albedo weight
float4 emitMaskST : register(c48);
float4 emitMaskMotion : register(c49);
float4 emit2Tint : register(c50);
float4 emit2ST : register(c51);
float4 emit2Motion : register(c52);
float4 emit2Params : register(c53);
float4 emit2MaskST : register(c54);
float4 emit2MaskMotion : register(c55);
float4 animatedMasks : register(c56);

float2 rotateLayer(float2 uv, float4 motion) {
    float2 p=uv-0.5;
    return p*motion.x+float2(-p.y,p.x)*motion.y+0.5;
}

float2 layerCoord(float2 uv, float4 st, float4 motion, float4 decal) {
    float2 coord=uv;
    if(decal.z>0) coord.x=abs(uv.x-0.5)+0.5;
    if(decal.x>0 || decal.z>0 || decal.w>0) {
        float2 offset=st.zw+motion.zw;
        if(decal.w>0 && uv.x<0.5 && abs(st.x)>1e-6)
            coord.x=(1-2*offset.x)/st.x-coord.x;
        return rotateLayer(coord,motion)*st.xy+offset;
    }
    return rotateLayer(coord*st.xy+st.zw,motion)+motion.zw;
}

float4 paint(inout float4 base, float face, float4 sampleColor, float mask,
             float2 uv, float4 tintValue, float4 settings, float4 decal) {
    if(decal.y>0) {
        float3 v=sampleColor.rgb;
        float median=max(min(v.r,v.g),min(max(v.r,v.g),v.b));
        sampleColor=float4(1,1,1,saturate((median-0.5)/clamp(fwidth(median),0.01,1)));
    }
    float4 layer=sampleColor*tintValue;
    layer.a*=mask;
    if((decal.x>0 && any(abs(uv-0.5)>0.5)) ||
       (settings.w==1 && face>0) || (settings.w==2 && face<0)) layer.a=0;
    if(settings.z>0 && layerMode.x+layerMode.y>0) {
        float m=layer.a;
        base.a=settings.z==1 ? m : settings.z==2 ? base.a*m :
               saturate(base.a+(settings.z==3 ? m : -m));
        layer.a=1;
    }
    base.rgb=blendLayer(base.rgb,layer.rgb,layer.a*settings.y,settings.x);
    layer.a*=1-settings.y;
    return layer;
}

float4 sampleLayer(sampler2D image, float2 uv, float enabled) {
    float2 dx=ddx(uv), dy=ddy(uv);
    [branch] if(enabled>0) return tex2Dgrad(image,uv,dx,dy);
    return 0;
}

float3 glow(float3 color, float4 base, float3 lighting, float4 emission, float4 settings) {
    float3 inverse=saturate((1-lighting)*sqrt(max(0,lighting)));
    emission.rgb*=lerp(1,inverse,settings.z)*lerp(1,base.rgb,settings.w);
    float amount=emission.a*settings.y*lerp(1,base.a,layerMode.x);
    return blendLayer(color,emission.rgb,amount,settings.x);
}

float2 emitCoord(float2 uv, float4 st, float4 motion) {
    return rotateLayer(uv*st.xy+st.zw,motion)+motion.zw;
}
