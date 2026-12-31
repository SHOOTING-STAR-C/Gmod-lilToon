#if OUTLINE
#include "outline_ps30.hlsl"
#else
// SM3 model material. All lighting and blending take place in linear RGB.
sampler2D albedoMap : register(s0);
sampler2D normalMap : register(s1);
#if (!LAYER_LAYOUT && !STYLE) || MATCAP
sampler2D matcapMap : register(s2);
sampler2D matcapMask : register(s3);
#endif
float4 fillFalloff[3] : register(c61); // constant, linear, quadratic, range
float4 tint : register(c64);
float4 shade1 : register(c65);
float4 shade2 : register(c66); // alpha controls the second band's contribution
float4 bands : register(c67);  // border, blur, second border, second blur
float4 cap : register(c68);    // blend, main strength, lighting, blend mode
float4 eye : register(c69);
float4 cameraRight : register(c70);
float4 cameraUp : register(c71);
float4 controls : register(c72); // bump scale, shadow strength, cancel camera roll, shadow mask
float4 probe : register(c73); // monochrome, unlit, Source shadow lift, split HDR range
float4 ambientCube[6] : register(c80);
float4 lightPos : register(c86); // w=0 directional, w=1 local
float4 lightColor : register(c87);
float4 attenuation : register(c88); // constant, linear, quadratic, range
float4 spot : register(c89); // direction and outer cone cosine
float4 cone : register(c90); // key inverse width, key exponent, fill exponents 1 and 2
float4 capTint : register(c91);
float4 cap2Tint : register(c92);
float4 cap2 : register(c93);
float4 capUV : register(c94);
float4 rimColor : register(c95);
float4 rimSettings : register(c96);
float4 rimMix : register(c97);
float4 rimShadeColor : register(c98);
float4 rimShade : register(c99);
float4 backColor : register(c100);
float4 back : register(c101);
float4 rflags : register(c102);
float4 reflTint : register(c103);
float4 cubeTint : register(c104);
float4 refl : register(c105);
float4 reflMix : register(c106);
float4 sparkTint : register(c107);
float4 sparkShape : register(c108);
float4 sparkAnim : register(c109);
float4 sparkMix : register(c110);
float4 sparkNoise : register(c111);
float4 surfaceLimits : register(c112);
float4 rimDir : register(c113);
float4 rimIndirColor : register(c114);
float4 miscControls : register(c115);
float4 shadowEdge : register(c116);
float4 shade3 : register(c117);
float4 shadowExtras : register(c118);
float4 animation : register(c119); // time / 20, rim & glitter backface masks, reserved
float4 surfaceSpec : register(c120);
float4 opacityWeights : register(c121);
float4 transparency : register(c122);
float4 glitterUV : register(c123);
float4 cap2MaskUV : register(c124);
float4 detail : register(c125); // toon AA, specular bump, environment bump, raw Unity BC mips
float4 capTransform : register(c126);
float4 cap2Transform : register(c127);
#if (!LAYER_LAYOUT && !STYLE) || CAP2
sampler2D cap2Map : register(s4);
sampler2D cap2Mask : register(s5);
#endif
#if (!LAYER_LAYOUT && !STYLE) || REFLECTION
sampler2D reflectionMask : register(s6);
sampler2D metallicMask : register(s7);
samplerCUBE environmentMap : register(s8);
samplerCUBE environmentHigh : register(s10);
#endif
#if !STYLE || GLITTER
sampler2D glitterMap : register(s9);
#endif

#if MAIN_DETAIL
#include "../include/main_surface.hlsl"
#endif

struct PixelInput {
    float4 coords : TEXCOORD0;
    float4 pos : TEXCOORD1;
    float4 normal : TEXCOORD2;
    float4 tangent : TEXCOORD3;
    float4 light0:TEXCOORD4, light1:TEXCOORD6, light2:TEXCOORD7;
    float4 color0:TEXCOORD8, color1:TEXCOORD9;
#if MAIN_DETAIL
    float4 mainCoords : TEXCOORD5;
#endif
};
struct Surface {
    float2 uv : TEXCOORD0;
    float3 pos : TEXCOORD1;
    float3 normal : TEXCOORD2;
    float4 tangent : TEXCOORD3;
    float3 fillLight : TEXCOORD4;
#if MAIN_DETAIL
    float4 mainCoords : TEXCOORD5;
#endif
};
// Exponent < 0 disables a slot, zero denotes a non-spot light.
// v.w = -dot(delta,axis) / coneWidth, rgbBias.w = -outerCos / coneWidth.
float3 fillContribution(float3 n,float4 v,float4 rgbBias,float4 falloff,float exponent) {
    [branch] if(exponent<0) return 0;
    float d=length(v.xyz);
    float invD=rcp(max(d,1e-5));
    float strength=saturate(dot(n,v.xyz)*invD)/max(dot(falloff.xyz,float3(1,d,d*d)),0.001);
    if(falloff.w>0 && d>falloff.w) strength=0;
    [branch] if(exponent>0) strength*=pow(saturate(v.w*invD+rgbBias.w),exponent);
    return strength*rgbBias.rgb;
}
float3 unit(float3 v) { return v * rsqrt(max(dot(v,v), 1e-8)); }
float band(float light, float border, float blur, float extra) {
    float lo = saturate(border - 0.5 * blur - extra);
    float width = saturate(border + 0.5 * blur) - lo;
    return saturate((light - lo) / clamp(width + fwidth(light)*detail.x, 0.0001, 1));
}
float band(float light, float border, float blur) {
    return band(light,border,blur,0);
}
// Widen the shadow ramp around its center, including the pixel footprint.
// Keep rim, specular and backlight thresholds independent.
float shadowBand(float light,float border,float blur,float extra=0) {
    float lo=saturate(border-0.5*blur-extra);
    float hi=saturate(border+0.5*blur);
    float width=max(1e-4,1.5*(hi-lo)+fwidth(light)*detail.x);
    return smoothstep(-0.5*width,0.5*width,light-0.5*(lo+hi));
}
float3 blendLayer(float3 dst, float3 src, float3 weight, float mode) {
    float3 target = src;
    if (mode == 1) target = dst+src;
    if (mode == 2) target = max(dst+src-dst*src,dst);
    if (mode == 3) target = dst*src;
    return lerp(dst,target,weight);
}
#if LAYER_LAYOUT
#include "../include/layers.hlsl"
#endif
#if STYLE
#include "style_pixel.hlsl"
#endif
float2 capCoords(float3 view,float3 n,float cancelRoll,float perspective,float4 st) {
    view=lerp(cross(cameraRight.xyz,cameraUp.xyz),view,perspective);
    float3 up = lerp(cameraUp.xyz,float3(0,0,1),cancelRoll);
    float3 right = cross(up,view);
    if(dot(right,right)<0.0001) right=cameraRight.xyz;
    right=unit(right);
    float2 projected=float2(dot(n,right),dot(n,unit(cross(view,right))));
    return 0.5+float2(0.5,detail.w-0.5)*(projected*st.xy+st.zw);
}
float3 composeCap(float3 dst,float4 sampleColor,float3 mask,float4 settings,
                  float3 base,float3 light,float shadow) {
    float3 src=sampleColor.rgb*lerp(1,base,settings.y)*lerp(1,light,settings.z);
    return blendLayer(dst,src,mask*sampleColor.a*settings.x*shadow,settings.w);
}
#if GLITTER
// D3D9 four-cell Voronoi, nearest-seed radius and view-dependent glint.
float3 flakes(float2 uv,float3 n,float3 view,float3 light) {
    float2 grid=uv*sparkShape.xy;
    float2 footprint=fwidth(grid);
    float jitter=frac(sin(dot(floor(grid/floor(footprint+3)),float2(12.9898,78.233)))*46203.4357)+0.5;
    float2 level=floor(footprint+jitter*0.5);
    grid=grid/max(1,level)+sparkShape.xy*level;
    float4 best=float4(0,0,0,1e8);
    [unroll] for(int k=0;k<4;k++) {
        float2 offset=float2(k%2,k/2);
        // Mix three independent fractional coordinates. Avoid the shared,
        // low-precision sine that makes large groups of flakes blink in sync.
        float2 cell=floor(grid)+offset;
        float3 key=frac(cell.xyx*float3(0.1031,0.1030,0.0973));
        key+=dot(key,key.yxz+33.33);
        float3 seed=frac((key.xxy+key.yxx)*key.zyx);
        float2 d=frac(grid)+0.5-offset-seed.xy;
        float dist=dot(d,d)*lerp(1,rcp(max(0.001,seed.z)),sparkNoise.y);
        if(dist<best.w) best=float4(seed,dist);
    }
    float3 facet=unit(abs(frac(best.xyz*14.274+animation.x*sparkAnim.x)*2-1)*2-1);
    // Facet seeds and the camera direction must be in the same (Unity) basis.
    float3 camera=lerp(cross(cameraRight.xyz,cameraUp.xyz),view,sparkNoise.w);
    camera=float3(-camera.y,camera.z,camera.x);
    float phase=abs(frac((dot(facet,camera)+1)*sparkMix.w)-0.5)*4;
    float glint=pow(saturate(1-phase*sparkShape.w),max(0.001,sparkNoise.x));
    glint*=saturate((sparkShape.z-best.w)/max(fwidth(best.w),0.0001));
    glint*=saturate(lerp(1,saturate(dot(n,unit(view+light*sparkAnim.z))),sparkAnim.y));
    return glint*(1-frac(best.xyz*278.436)*sparkAnim.w);
}
#endif
#if SURFACE_P1
float4 main(PixelInput input, float face : VFACE, float2 pixel : VPOS) : COLOR0 {
#else
float4 main(PixelInput input, float face : VFACE) : COLOR0 {
#endif
    // Preserve Unity's compressed blocks and mip chain. Flip coordinates, never the BC block rows.
    Surface i;
    i.uv=input.coords.xy;
    i.pos=input.pos.xyz;
    i.normal=input.normal.xyz;
    i.tangent=input.tangent;
#if MAIN_DETAIL
    i.mainCoords=input.mainCoords;
#endif
    float2 unityUV=float2(i.uv.x,1-i.uv.y);
#if MAIN_DETAIL
#if SURFACE_P1
    clip(coverage.z>0 ? -face : 1);
    i.uv=i.mainCoords.xy+(face<0 ? backFlags.xy : 0);
#else
    i.uv=i.mainCoords.xy;
#endif
    float4 base=mainSurface(i.uv);
#else
    i.uv.y=lerp(i.uv.y,unityUV.y,detail.w);
    float4 base = tex2D(albedoMap, i.uv) * tint;
#endif
#if LAYER_LAYOUT
    float2 rawUV=i.mainCoords.zw;
    rawUV.y=lerp(rawUV.y,1-rawUV.y,detail.w);
    float2 uv2=layerCoord(rawUV,st2,motion2,decal2);
    float2 uv3=layerCoord(rawUV,st3,motion3,decal3);
    float mask2=1, mask3=1;
#if LAYER_LAYOUT <= 3 || defined(SLOT_MASK2)
#if SURFACE_P1
    mask2=sampleLayer(main2Mask,maskCoord(i.uv,layer2MaskST),layerOn.x).r;
#else
    mask2=sampleLayer(main2Mask,i.uv,layerOn.x).r;
#endif
#endif
#if LAYER_LAYOUT <= 3 || defined(SLOT_MASK3)
#if SURFACE_P1
    mask3=sampleLayer(main3Mask,maskCoord(i.uv,layer3MaskST),layerOn.y).r;
#else
    mask3=sampleLayer(main3Mask,i.uv,layerOn.y).r;
#endif
#endif
    float4 unlit2=paint(base,face,sampleLayer(main2Map,uv2,layerOn.x),mask2,uv2,tint2,params2,decal2);
    float4 unlit3=paint(base,face,sampleLayer(main3Map,uv3,layerOn.y),mask3,uv3,tint3,params3,decal3);
    base.a=applyOpacity(base.a,i.uv);
#endif
#if SURFACE_P1
    // Test after layer alpha and the independent opacity mask, before lighting.
    [branch] if(coverage.w>0) base*=preTint;
    base.a=cutAlpha(base.a,pixel);
    clip(coverage.x==3 ? base.a-coverage.y : 1);
#endif
    float3 orig = unit(i.normal);
    float3 n = orig;
#if BUMP
    float3 t = unit(i.tangent.xyz - n * dot(n,i.tangent.xyz));
#if MAIN_DETAIL
    float2 meshUV=i.mainCoords.zw;
    meshUV.y=lerp(meshUV.y,1-meshUV.y,detail.w);
    float3 bump=combinedNormal(i.uv,meshUV);
#else
    float4 packed=tex2D(normalMap,i.uv);
    float3 bump=packed.rgb*2-1;
    bump.xy*=controls.x;
    if(detail.w>0.5) {
        bump.xy=(float2(packed.a*packed.r,packed.g)*2-1)*float2(controls.x,-controls.x);
        bump.z=sqrt(saturate(1-dot(bump.xy,bump.xy)));
    }
#endif
    n=unit(n*bump.z + t*bump.x + cross(n,t)*i.tangent.w*bump.y);
#endif
    if(face<0 && surfaceLimits.z>0.5) { n=-n; orig=-orig; }
    float3 view=unit(eye.xyz-i.pos);
    float3 delta = lightPos.xyz - i.pos * lightPos.w;
    float distance = length(delta);
    float3 L = unit(delta);
    float power = rcp(max(dot(attenuation.xyz,float3(1,distance,distance*distance)),0.001));
    if (attenuation.w > 0 && distance > attenuation.w) power = 0;
    if (cone.x > 0) power *= pow(saturate((-dot(L,spot.xyz)-spot.w)*cone.x),cone.y);
    // Fit the constant and linear SH terms from Source's six axial samples.
    // Evaluate opposite lobes along the combined probe/key direction, not the
    // bump normal. Normal variation belongs to the toon bands below.
    float3 mean=(ambientCube[0].rgb+ambientCube[1].rgb+ambientCube[2].rgb+
                 ambientCube[3].rgb+ambientCube[4].rgb+ambientCube[5].rgb)/6;
    float3 dx=ambientCube[0].rgb-ambientCube[1].rgb;
    float3 dy=ambientCube[2].rgb-ambientCube[3].rgb;
    float3 dz=ambientCube[4].rgb-ambientCube[5].rgb;
    float3 axis=float3(dot(dx,1.0/6),dot(dy,1.0/6),dot(dz,1.0/6));
    float3 key=lightColor.rgb*power;
    float3 combined=axis+L*dot(key,float3(.2126,.7152,.0722));
    float3 shDir=unit(combined);
    L=unit(combined+float3(.001,-.001,.002));
    float3 lobe=(dx*shDir.x+dy*shDir.y+dz*shDir.z)/3;
    float3 ambient=saturate(mean-lobe);
    float3 incident=max(0,mean+lobe)+key;
    float3 lighting=clamp(incident,surfaceLimits.x,surfaceLimits.y);
    float4 color2=float4(input.coords.zw,input.pos.w,input.normal.w);
    i.fillLight=fillContribution(n,input.light0,input.color0,fillFalloff[0],lightColor.w)
               +fillContribution(n,input.light1,input.color1,fillFalloff[1],cone.z)
               +fillContribution(n,input.light2,color2,fillFalloff[2],cone.w);
    float3 scene=incident+i.fillLight;
    float scenePeak=max(scene.r,max(scene.g,scene.b));
    float visibilityInDark=lerp(smoothstep(0.0,0.05,scenePeak),1.0,saturate(probe.y));
    // Ease dark maps toward a display-referred response. Identical gain for
    // all channels preserves warm/cool lights. Respect both material limits.
    float peak=max(lighting.r,max(lighting.g,lighting.b));
    lighting=min(surfaceLimits.y,lighting*lerp(1,rsqrt(max(peak,.04)),saturate(probe.z)*saturate(1-peak)));
    lighting=lerp(lighting,dot(lighting,1.0/3),saturate(probe.x));
    lighting=lerp(lighting,1,saturate(probe.y));
#if STYLE
    float shadowMix;
    float3 color=shadedSurface(base,orig,n,L,face,i.uv,lighting,ambient,shadowMix);
#else
    float halfLambert = dot(n,L)*0.5+0.5;
    float first = shadowBand(halfLambert,bands.x,bands.y);
    float second = shadowBand(halfLambert,bands.z,bands.w);
    float3 shade = lerp(shade1.rgb,shade2.rgb,(1-second)*shade2.a);
    if(shade3.a>0) shade=lerp(shade,shade3.rgb,(1-shadowBand(halfLambert,shadowExtras.x,shadowExtras.y))*shade3.a);
    float3 direct=base.rgb*lighting;
    float3 indirect=min(base.rgb*shade*lerp(1,base.rgb,miscControls.w)*lighting,direct);
    indirect=lerp(indirect,base.rgb,saturate(ambient*shadowExtras.w));
    float border=shadowBand(halfLambert,bands.x,bands.y,miscControls.z);
    indirect=lerp(indirect,direct,border*shadowEdge.rgb);
    float shadowMix=1-(1-first)*controls.y*shadowExtras.z;
    float3 color=lerp(indirect,direct,shadowMix);
#endif
    color=min(color+base.rgb*i.fillLight,base.rgb*surfaceLimits.y);
    lighting=min(lighting+i.fillLight,surfaceLimits.y);
    shadowMix=saturate(shadowMix+dot(i.fillLight,float3(0.2126,0.7152,0.0722)));
#if LAYER_LAYOUT
    color=blendLayer(color,unlit2.rgb,unlit2.a,params2.x);
    color=blendLayer(color,unlit3.rgb,unlit3.a,params3.x);
#endif
#if EDGES
    if(rflags.y>0) {
        float nv=abs(dot(lerp(orig,n,rimShade.w),view));
        float edge=band(pow(saturate(1-nv),rimShade.z),rimShade.x,rimShade.y);
        color*=lerp(1,rimShadeColor.rgb,edge*rimShadeColor.a);
    }
    if(rflags.z>0 && (face>=0 || surfaceLimits.w<0.5)) {
        float nl=dot(unit(L-view*back.w),lerp(orig,n,miscControls.y))*0.5+0.5;
        float facing=0.5-0.5*dot(view,L);
        color+=backColor.rgb*backColor.a*lighting*lerp(1,base.rgb,rflags.w)
               *band(nl,back.x,back.y)*pow(saturate(facing),back.z);
    }
#endif
    // Delay the fiber basis until after shadow evaluation to stay within ps_3_0 temporaries.
#if STYLE && (REFLECTION || MATCAP || CAP2)
    Fiber fiber=fiberBasis(n,orig,t,i.tangent.w,view,i.uv);
#endif
    float layerAlpha=lerp(1,base.a,transparency.x);
    color*=layerAlpha;
#if REFLECTION
    float4 reflectionSample=tex2D(reflectionMask,i.uv);
#if SHARED_METAL
    float metal=saturate(refl.x*reflectionSample.r);
#else
    float metal=saturate(refl.x*tex2D(metallicMask,i.uv).r);
#endif
    float perceptual=1-saturate(refl.y);
#if STYLE
    if(anisoUse.x>0) perceptual*=saturate(1.2-abs(fiber.amount));
#endif
    float rough=max(0.002,perceptual*perceptual);
    float3 f0=lerp(surfaceSpec.z,base.rgb,metal);
    float nv=saturate(dot(view,n));
    float3 fresnel=lerp(f0,saturate(refl.y+lerp(0.04,1,metal)),pow(1-nv,5));
    float4 reflectionColor=reflectionSample*reflTint;
    reflectionColor.a*=lerp(1,layerAlpha,transparency.y);
    color*=1-metal;
    if(refl.z>0) {
        float3 h=unit(L+view);
        float3 specN=lerp(orig,n,detail.y);
        float nh=saturate(dot(specN,h)), nl=saturate(dot(specN,L));
        float a2=rough*rough, d=nh*nh*(a2-1)+1;
        float specNV=saturate(dot(specN,view));
        float visibility=0.5/(nl*lerp(specNV,1,rough)+specNV*lerp(nl,1,rough)+1e-5);
        float3 spec=nl*visibility*a2/(d*d+1e-7)*lerp(f0,1,pow(1-saturate(dot(L,h)),5));
        if(refl.w>0.5) spec=band(pow(nh,rcp(rough)),reflMix.x,reflMix.y);
#if STYLE
        [branch] if(anisoUse.x>0) {
            float term=fiberGGX(fiber,specN,h,view,L,rough);
            spec=refl.w>0.5 ? step(0.5,term) : term*lerp(f0,1,pow(1-saturate(dot(L,h)),5));
        }
#endif
        color=blendLayer(color,reflectionColor.rgb*lighting,spec*reflectionColor.a,reflMix.z);
    }
    if(surfaceSpec.w>0) {
        // Inverse of the asset conversion (Unity Z, -X, Y) -> Source XYZ.
#if STYLE
        float3 r=reflect(-view,anisoUse.x>0 ? fiber.bent : lerp(orig,n,detail.z));
#else
        float3 r=reflect(-view,lerp(orig,n,detail.z));
#endif
        float mip=perceptual*(10.2-4.2*perceptual);
        float4 lookup=float4(-r.y,r.z,r.x,mip);
        float3 env=texCUBElod(environmentMap,lookup).rgb;
        // Linear reconstruction commutes with bilinear/trilinear filtering.
        // Native linear cubes use only s8. Split HDR cubes store two bytes per channel.
        [branch] if(probe.w>0)
            env=(texCUBElod(environmentHigh,lookup).rgb+env/256)*(probe.w*(256.0/257));
        color=blendLayer(color,reflectionColor.rgb,env*cubeTint.rgb*lerp(1,lighting,reflMix.w)
                     *fresnel*reflectionColor.a/(1+rough*rough),reflMix.z);
    }
#endif
#if MATCAP
#if STYLE
    if(lobePower.z>0) {
#elif LAYER_LAYOUT
    if(layerMode.z>0) {
#endif
#if STYLE
    float3 lookupN=anisoUse.y>0 ? fiber.bent : unit(lerp(orig,n,capUV.x));
#else
    float3 lookupN=unit(lerp(orig,n,capUV.x));
#endif
    float2 lookup=capCoords(view,lookupN,controls.z,transparency.z,capTransform);
#if SURFACE_P1
    float3 mask1=tex2D(matcapMask,maskCoord(i.uv,capMaskST)).rgb;
    if(face<0) mask1*=1-backFlags.z;
    color=composeCap(color,tex2Dlod(matcapMap,float4(lookup,0,surfaceSpec.x))*capTint,mask1*lerp(1,layerAlpha,opacityWeights.x),
#else
    color=composeCap(color,tex2Dlod(matcapMap,float4(lookup,0,surfaceSpec.x))*capTint,tex2D(matcapMask,i.uv).rgb*lerp(1,layerAlpha,opacityWeights.x),
#endif
                     cap,base.rgb,lighting,lerp(1,shadowMix,controls.w));
#if LAYER_LAYOUT || STYLE
    }
#endif
#endif
#if CAP2
#if STYLE
    if(lobePower.w>0) {
#elif LAYER_LAYOUT
    if(layerMode.w>0) {
#endif
#if STYLE
    float3 lookup2N=anisoUse.z>0 ? fiber.bent : unit(lerp(orig,n,capUV.y));
#else
    float3 lookup2N=unit(lerp(orig,n,capUV.y));
#endif
    float2 lookup2=capCoords(view,lookup2N,capUV.z,transparency.w,cap2Transform);
#if SURFACE_P1
    float cap2Visible=face<0 ? 1-backFlags.w : 1;
    color=composeCap(color,tex2Dlod(cap2Map,float4(lookup2,0,surfaceSpec.y))*cap2Tint,tex2D(cap2Mask,i.uv*cap2MaskUV.xy+cap2MaskUV.zw).rgb*cap2Visible*lerp(1,layerAlpha,opacityWeights.y),
#else
    color=composeCap(color,tex2Dlod(cap2Map,float4(lookup2,0,surfaceSpec.y))*cap2Tint,tex2D(cap2Mask,i.uv*cap2MaskUV.xy+cap2MaskUV.zw).rgb*lerp(1,layerAlpha,opacityWeights.y),
#endif
                     cap2,base.rgb,lighting,lerp(1,shadowMix,capUV.w));
#if LAYER_LAYOUT || STYLE
    }
#endif
#endif
#if EDGES
    if(rflags.x>0) {
        float3 normal=lerp(orig,n,rimMix.w);
        float edge=pow(saturate(1-abs(dot(normal,view))),rimSettings.z);
        if(face<0 && animation.y>0.5) edge=0;
        float facing=dot(normal,L)*0.5+0.5;
        float front=saturate((facing+rimDir.y)/max(1e-4,1+rimDir.y));
        float rear=saturate((1-facing+rimDir.z)/max(1e-4,1+rimDir.z));
        float amount=band(edge*lerp(1,front,rimDir.x),rimSettings.x,rimSettings.y);
        float3 rimLight=lerp(1,lighting,rimMix.x);
        float litMask=lerp(1,shadowMix,rimMix.y)*lerp(1,layerAlpha,opacityWeights.z);
        color=blendLayer(color,rimColor.rgb*lerp(1,base.rgb,rimSettings.w)*rimLight,
                         amount*rimColor.a*litMask,rimMix.z);
        float opposite=band(edge*rear*rimDir.x,rimDir.w,miscControls.x);
        color=blendLayer(color,rimIndirColor.rgb*rimLight,opposite*rimIndirColor.a*litMask,rimMix.z);
    }
#endif
#if GLITTER
    float4 sparkle=tex2D(glitterMap,i.uv*glitterUV.xy+glitterUV.zw)*sparkTint;
    if(face<0 && animation.z>0.5) sparkle.a=0;
    color+=flakes(unityUV,lerp(orig,n,sparkNoise.z),view,L)*sparkle.rgb*sparkle.a*lerp(1,layerAlpha,opacityWeights.w)
           *lerp(1,base.rgb,sparkMix.x)*lerp(1,shadowMix,sparkMix.y)*lerp(1,lighting,sparkMix.z);
#endif
    // Fade the composed surface once, including HDR accents and unlit
    // MatCaps. Keep emission independent and preserve the linear opt-out.
    color*=probe.z>0 ? visibilityInDark : 1.0;
#if LAYER_LAYOUT
    float4 e1=emitTint*sampleLayer(emit1Map,emitCoord(rawUV,emitST,emitMotion),layerOn.z);
    float4 e2=emit2Tint*sampleLayer(emit2Map,emitCoord(rawUV,emit2ST,emit2Motion),layerOn.w);
#if LAYER_LAYOUT <= 3 || defined(SLOT_GLOW1)
    float2 maskUV1=emitCoord(lerp(i.uv,rawUV,animatedMasks.x),emitMaskST,emitMaskMotion);
#endif
#if LAYER_LAYOUT <= 3 || defined(SLOT_GLOW2)
    float2 maskUV2=emitCoord(lerp(i.uv,rawUV,animatedMasks.y),emit2MaskST,emit2MaskMotion);
#endif
#if LAYER_LAYOUT <= 3 || defined(SLOT_GLOW1)
    e1*=sampleLayer(emit1Mask,maskUV1,layerOn.z);
#endif
#if LAYER_LAYOUT <= 3 || defined(SLOT_GLOW2)
    e2*=sampleLayer(emit2Mask,maskUV2,layerOn.w);
#endif
    if(layerOn.z>0) color=glow(color,base,lighting,e1,emitParams);
    if(layerOn.w>0) color=glow(color,base,lighting,e2,emit2Params);
#endif
#if SURFACE_P1
    if(face<0) color=lerp(color,backTint.rgb*lighting,backTint.a);
    // PreOutType 1/2 bypass lighting. Keep the cutoff test on tinted source alpha.
    if(coverage.w>=2) return coverage.w==3 ? preTint : base;
#endif
    return float4(color,base.a);
}
#endif
