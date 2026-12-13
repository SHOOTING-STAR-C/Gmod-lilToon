// The route supplied in c19..21 is zero for a disabled semantic, otherwise
// the actual register number. Only previously unused 2D slots may be borrowed.
// Explicit gradients avoid implicit derivatives in SM3 dynamic flow control.
#if !GLITTER
sampler2D vacantGlitter : register(s9);
#endif
float4 routedStyle(float2 uv,float2 dx,float2 dy,float slot,float4 missing) {
    [branch] if(slot<1) return missing;
    [branch] if(slot>12.5) {
        [branch] if(slot>14.5) return tex2Dgrad(opacityMap,uv,dx,dy);
        [branch] if(slot>13.5) return tex2Dgrad(emit2Map,uv,dx,dy);
        return tex2Dgrad(emit1Map,uv,dx,dy);
    }
#if !GLITTER
    [branch] if(slot<10) return tex2Dgrad(vacantGlitter,uv,dx,dy);
#endif
    [branch] if(slot<11.5) return tex2Dgrad(main2Map,uv,dx,dy);
    return tex2Dgrad(main3Map,uv,dx,dy);
}
#define READ_STYLE(unused,uv,dx,dy,slot,missing) routedStyle(uv,dx,dy,slot,missing)
#define SLOT_STRENGTH 1
#define SLOT_BORDER 1
#define SLOT_BLUR 1
#define SLOT_COLOR1 1
#define SLOT_COLOR2 1
#define SLOT_COLOR3 1
#define SLOT_FLOW 1
#define SLOT_SCALE 1
#define SLOT_NOISE 1
