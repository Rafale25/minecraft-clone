float3 toLinearSRGB(float3 sRGB) {
    // bool3 cutoff = lessThan(sRGB, float3(0.04045));
    bool3 cutoff = sRGB < float3(0.04045);
    float3 higher = pow((sRGB + float3(0.055))/float3(1.055), float3(2.4));
    float3 lower = sRGB/float3(12.92);
    return lerp(higher, lower, float3(cutoff));
}

float3 fromLinearToSRGB(float3 linearRGB) {
    // bool3 cutoff = lessThan(linearRGB, float3(0.0031308));
    bool3 cutoff = linearRGB < float3(0.0031308);
    float3 higher = float3(1.055)*pow(linearRGB, float3(1.0/2.4)) - float3(0.055);
    float3 lower = linearRGB * float3(12.92);

    return lerp(higher, lower, float3(cutoff));
}
