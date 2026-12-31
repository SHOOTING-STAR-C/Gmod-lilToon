// SPDX-License-Identifier: MIT
#define nonuniformEXT(i) (i)
[[vk::binding(0,0)]] StructuredBuffer<float4> lilToonRows;
[[vk::binding(1,0)]] RWStructuredBuffer<float4> result;
[[vk::binding(2,0)]] Texture2D<float4> textures[1];
[[vk::binding(3,0)]] SamplerState samplers[1];
#include "liltoon.slangh"
[shader("compute")]
[numthreads(16,1,1)]
void main(uint3 id:SV_DispatchThreadID) {
    LilToonMaterial m;
    m.start=(id.x/2)*152;
    m.samplerId=0;
    m.gradX=float2(0.01,0);
    m.gradY=float2(0,0.01);
    if (id.x>=32 && id.x<44) {
        // Target the red and green corners in D3D cube order (+X,-X,+Y,-Y,+Z,-Z).
        float t=(id.x&1)==0 ? .75 : -.75;
        float3 rays[6]={float3(1,t,-.75),float3(-1,t,.75),float3(.75,1,-t),
                        float3(.75,-1,t),float3(.75,t,1),float3(-.75,t,-1)};
        result[id.x]=float4(m.environment(rays[(id.x-32)/2],0),1);
        return;
    }
    LilToonHit h;
    h.uv=float2(0.1,0.1);
    h.pos=0;
    h.normal=float3(0,0,1);
    h.tangent=float4(1,0,0,1);
    h.mainCoords=0;
    // The view vector at the hit points back along the reflected ray.
    float3 incident=normalize(float3(-1,0,0.1));
    float3 reflected=reflect(incident,float3(0,0,1));
    result[id.x]=m.shade(h,(id.x&1)==0 ? float3(0,0,1) : -reflected,uint2(id.x&1,0));
}
