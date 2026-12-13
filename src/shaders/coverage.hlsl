// Shared by the surface and hull. These are uniform draw settings, not new samplers.
float4 backTint : register(c143);
float4 backFlags : register(c144); // main UV delta, suppress cap 1/2
float4 coverage : register(c145); // 0 legacy / 1 smooth / 2 dither / 3 clip, cutoff, cull front, pre mode+1
float4 preTint : register(c146);
float4 capMaskST : register(c147);
float4 pattern0 : register(c57);
float4 pattern1 : register(c58);
float4 pattern2 : register(c59);
float4 pattern3 : register(c60);

// DX9 VPOS is in pixels. The CPU supplies normalized (rank+1)/(max+2).
float threshold4(float2 pixel) {
    float2 cell=frac(floor(pixel)*0.25)*4;
    float4 row=cell.y<2 ? (cell.y<1 ? pattern0 : pattern1) : (cell.y<3 ? pattern2 : pattern3);
    return cell.x<2 ? (cell.x<1 ? row.x : row.y) : (cell.x<3 ? row.z : row.w);
}
float cutAlpha(float a,float2 pixel) {
    float span=max(fwidth(a),0.0001);
    if(coverage.x==1)
        return saturate((a-coverage.y)/span+0.5);
    [branch] if(coverage.x==2)
        return step(threshold4(pixel),a);
    return a;
}
float2 maskCoord(float2 uv,float4 delta) {
    return uv+uv*delta.xy+delta.zw;
}
