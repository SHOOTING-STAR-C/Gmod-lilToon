// Optional geometry bank. c236..247 follow the ordinary model palette.
// axis.w stores the outline UV packing stride, spin.w is in degrees/second.
float4 pivotCos : register(c236);
float4 axisSin : register(c237);
float4 cameraRight : register(c238);
float4 cameraUp : register(c239);
float4 orbitShape[4] : register(c240);
float4 orbitLife[4] : register(c244);
float3 spinVector(float3 v) {
    return v*pivotCos.w+cross(axisSin.xyz,v)*axisSin.w+
           axisSin.xyz*(dot(axisSin.xyz,v)*(1-pivotCos.w));
}
float4 randomOrbit(float seed) {
    return frac(sin(seed*float4(13.931,7.915,1.334,8.225)+float4(1,2,3,4))*43758.5453);
}
void prepareGeometry(inout float3 pos,inout float3 n,inout float3 tangent,inout float2 uv,
                     out float width,out float3 particle,out float2 expansion) {
    width=1; particle=0; expansion=0;
    if(cameraRight.w>0) {
        float tile=floor(uv.x/cameraRight.w+0.5);
        uv.x-=tile*cameraRight.w;
        width=saturate(tile/255);
    }
    // A material can opt into four independent populations of billboard quads.
    // U=8+2*population+corner.x, imported V=1-2*particleID-corner.y.
    [branch] if(orbitShape[0].w>0 && uv.x>=7.75 && uv.x<15.25) {
        int group=(int)floor((uv.x-7.75)*0.5);
        float4 shape=orbitShape[group], life=orbitLife[group];
        float id=floor((1.25-uv.y)*0.5);
        float2 corner=float2(uv.x-8-group*2,1-uv.y-id*2)-0.5;
        float cycle=(cameraUp.w*shape.z-id)/max(1,shape.w);
        float age=frac(cycle)*shape.w/max(shape.z,0.0001);
        float4 r=randomOrbit(id+group*211+floor(cycle)*137);
        float4 q=randomOrbit(id+group*317+floor(cycle)*223+19);
        float fac=saturate(age/lerp(life.x,life.y,r.x));
        float radius=shape.x*sqrt(1-0.0591*q.x)+age*(0.002+0.007*q.y+0.008*q.z)*shape.x*3;
        float ang=r.z*6.283185307+age*shape.y;
        float3 helper=abs(axisSin.z)<0.98 ? float3(0,0,1):float3(0,1,0);
        float3 side=normalize(cross(helper,axisSin.xyz));
        float3 radial=cos(ang)*side+sin(ang)*cross(axisSin.xyz,side);
        float3 jitter=sin(ang*float3(3.41,6.15,11.21)+age*float3(2.3,1.7,2.9))*shape.x*0.012;
        pos=pivotCos.xyz+radial*radius+jitter;
        n=normalize(cross(axisSin.xyz,radial)); tangent=radial;
        particle=float3(fac,q.w,group+1);
        expansion=corner*lerp(life.z,life.w,r.y)*(1-smoothstep(0,1,fac));
    } else {
        pos=pivotCos.xyz+spinVector(pos-pivotCos.xyz);
        n=spinVector(n); tangent=spinVector(tangent);
    }
}
