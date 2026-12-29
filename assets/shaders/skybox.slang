struct VSInput {
    float3 aPos;
};

struct VSOutput {
    float4 fragPos : SV_POSITION;
    float3 fragPosLocal;
    float3 fragPosWorld;
};

[[vk::push_constant]] uniform ImmutablePtr<ShaderData> u;

#include "uniforms.slang"
#include "skyColor.slang"


[shader("vertex")]
VSOutput main(VSInput input) {
    VSOutput output;

    output.fragPosLocal = input.aPos;
    // output.fragPosLocal.xy *= -1.0; // if y inversed

    output.fragPosWorld = input.aPos + u.viewPosition.xyz;
    output.fragPos = mul(u.projection_view_noviewtranslate, float4(input.aPos, 1.0));

    return output;
}

struct FragOutput {
    float4 color  : SV_Target0;
    float4 fragPos : SV_Target1;
};

[shader("fragment")]
FragOutput main(VSOutput input) {
    float3 ray = normalize(input.fragPosLocal);
    float3 color = getSkyColor(ray, u.sunDotAngle);
    float3 sunColor = float3(1.0, 0.9, 0.7);

    // float3 ro = float3(0, clamp(uniforms.viewPosition.y * 0.0002, -0.5, 0.8), 0);
    // float3 rd = ray;

    // float3 col = float3(0.0);
    // float3 brd = rd;
    // float fade = smoothstep(0.,0.01,abs(brd.y))*0.1+0.9;

    // col = bg(rd, -uniforms.sunDirection.xyz);//*fade;

    // col += stars(rd, uniforms.sunDirection.xyz);
    // if (rd.y > -0.04){
    //     float4 aur = smoothstep(0.0, 1.5, aurora(ro,rd)) * fade;
    //     col = col * (1.0 - aur.a) + aur.rgb;
    // }

    // color = col;

    mixSunColor(color, sunColor, ray, u.sunDirection.xyz);

    FragOutput out;
    out.color = float4(color, 1.0);
    out.fragPos = float4(input.fragPosWorld, 1.0);
    return out;
}
