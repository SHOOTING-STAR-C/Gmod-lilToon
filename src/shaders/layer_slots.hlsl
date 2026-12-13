// Layered programs reserve s11..14 for RGBA maps and s15 for the final alpha mask.
// Two 4-slot banks are multiplexed at build time. s9 always belongs to glitter.
sampler2D main2Map : register(s11);
sampler2D main3Map : register(s12);
sampler2D emit1Map : register(s13);
sampler2D emit2Map : register(s14);
sampler2D opacityMap : register(s15);
#if COMPACT
#ifdef SLOT_MASK2
sampler2D main2Mask : register(SLOT_MASK2);
#endif
#ifdef SLOT_MASK3
sampler2D main3Mask : register(SLOT_MASK3);
#endif
#ifdef SLOT_GLOW1
sampler2D emit1Mask : register(SLOT_GLOW1);
#endif
#ifdef SLOT_GLOW2
sampler2D emit2Mask : register(SLOT_GLOW2);
#endif
#ifdef SLOT_ADJUST
sampler2D adjustMap : register(SLOT_ADJUST);
#endif
#ifdef SLOT_RAMP
sampler2D gradationMap : register(SLOT_RAMP);
#endif
#ifdef SLOT_NORMAL2
sampler2D secondNormalMap : register(SLOT_NORMAL2);
#endif
#ifdef SLOT_WEIGHT
sampler2D secondStrengthMap : register(SLOT_WEIGHT);
#endif
#else
#if LAYER_LAYOUT == 1 || LAYER_LAYOUT == 3
sampler2D main2Mask : register(s2);
sampler2D main3Mask : register(s3);
sampler2D emit1Mask : register(s4);
sampler2D emit2Mask : register(s5);
#elif LAYER_LAYOUT == 2
sampler2D main2Mask : register(s6);
sampler2D main3Mask : register(s7);
sampler2D emit1Mask : register(s8);
sampler2D emit2Mask : register(s10);
#endif
#if LAYER_LAYOUT == 1 || LAYER_LAYOUT == 5
sampler2D adjustMap : register(s6);
sampler2D gradationMap : register(s7);
sampler2D secondNormalMap : register(s8);
sampler2D secondStrengthMap : register(s10);
#elif LAYER_LAYOUT == 6
sampler2D adjustMap : register(s2);
sampler2D gradationMap : register(s3);
sampler2D secondNormalMap : register(s4);
sampler2D secondStrengthMap : register(s5);
#else
#define NO_EXTRA_DETAIL 1
#endif
#endif // COMPACT
