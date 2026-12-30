// lilToon 2.4.1 线性空间的主光、补光与投射灯颜色校正。
float3 correctLight(float3 rgb,float2 settings,float unlitTarget) {
    rgb=lerp(rgb,dot(rgb,1.0/3),saturate(settings.x));
    return lerp(rgb,unlitTarget,saturate(settings.y));
}

float toonBand(float light,float border,float blur,float extra,float aa) {
    float lo=saturate(border-0.5*blur-extra);
    float hi=saturate(border+0.5*blur);
    return saturate((light-lo)/clamp(hi-lo+fwidth(light)*aa,0.0001,1));
}

#if !PROJECTED_LIGHT
float4 ambientCube[6] : register(c80);
float4 lightPos : register(c86);
float4 lightColor : register(c87);
float4 attenuation : register(c88);
float4 spot : register(c89);

float3 unit(float3 v) { return v * rsqrt(max(dot(v,v),1e-8)); }

// 用 Source 六面环境光拟合球谐常数和一阶项，沿主光合成方向计算正反两侧。
float3 mainLighting(float3 pos,float3 fill,float2 limits,float2 settings,float2 spotCone,
                    out float3 L,out float3 ambient) {
    float3 delta=lightPos.xyz-pos*lightPos.w;
    float d=length(delta);
    float3 dir=unit(delta);
    float power=rcp(max(dot(attenuation.xyz,float3(1,d,d*d)),0.001));
    if(attenuation.w>0 && d>attenuation.w) power=0;
    if(spotCone.x>0) power*=pow(saturate((-dot(dir,spot.xyz)-spot.w)*spotCone.x),spotCone.y);
    float3 key=lightColor.rgb*power;
    float3 mean=(ambientCube[0].rgb+ambientCube[1].rgb+ambientCube[2].rgb+
                 ambientCube[3].rgb+ambientCube[4].rgb+ambientCube[5].rgb)/6;
    float3 dx=ambientCube[0].rgb-ambientCube[1].rgb;
    float3 dy=ambientCube[2].rgb-ambientCube[3].rgb;
    float3 dz=ambientCube[4].rgb-ambientCube[5].rgb;
    float3 axis=float3(dot(dx,1.0/6),dot(dy,1.0/6),dot(dz,1.0/6));
    float3 combined=axis+dir*dot(key,float3(.2126,.7152,.0722));
    float3 shDir=dot(combined,combined)<1e-6 ? 0 : unit(combined);
    L=unit(combined+float3(.001,-.001,.002));
    float3 lobe=(dx*shDir.x+dy*shDir.y+dz*shDir.z)/3;
    ambient=saturate(mean-lobe);
    // 内置管线默认模式 3：附加灯只加入光色，方向仍由主光和环境光决定。
    float3 incident=max(0,mean+lobe)+key+fill;
    return correctLight(clamp(incident,limits.x,limits.y),settings,1);
}
#endif
