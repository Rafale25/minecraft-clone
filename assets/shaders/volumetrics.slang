struct VSInput {
    float3 position;
    float2 texcoord;
};

struct VSOutput {
    float4 Pos : SV_POSITION;
    float2 texcoord;
};


#include "./uniforms.slang"
[[vk::push_constant]] uniform ImmutablePtr<ShaderData> u;

[shader("vertex")]
VSOutput main(VSInput input) {
    VSOutput out;

    out.Pos = float4(input.position, 1.0);
    out.texcoord = input.texcoord;
    return out;
}


// ----

#include "skyColor.slang"
#include "fog.slang"
#include "tonemapping.slang"
#include "SRGB.slang"
#include "raymarching.slang"

[[vk::binding(0, 0)]] Sampler2D g_worldPosTexture;
[[vk::binding(1, 0)]] Sampler2DArray g_shadowmap;

[shader("fragment")]
float4 main(VSOutput input) {
    float2 res = u.resolution / 4.0;
    float2 uv = (input.Pos.xy - 0.5*res.xy) / res.y;

    float3 worldPos = g_worldPosTexture.Sample(input.texcoord).rgb;
    float dist = distance(u.viewPosition.xyz, worldPos);

    float volumetric_light = raymarchVolumetricLighting(
        u.viewPosition.xyz,
        worldPos,
        input.texcoord,
        u.volumetricDensity,
        u.volumetricHGphaseFront,
        u.volumetricHGphaseBack,
        u.volumetricAmbiantLight
    );

    float3 sunColor = float3(1.0, 0.9, 0.7);
    float3 finalColor = sunColor * volumetric_light;

    return float4(finalColor, 1.0);
    // return float4(input.texcoord, 0.0, 1.0);
}
