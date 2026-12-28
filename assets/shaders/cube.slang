
// TODO: optimize VS_OUT
// improve layout & compact stuff
uint packData(uint orientation, uint isTranslucent, uint isEmissive, uint textureId) {
    return
        ((orientation       & 7)       ) |
        ((isTranslucent     & 1)   << 3) |
        ((isEmissive        & 1)   << 4) |
        ((textureId         & 511) << 5);
}

void unpackData(uint data, inout uint orientation, inout uint isTranslucent, inout uint isEmissive, inout uint textureId) {
    orientation =       data       & 7;
    isTranslucent =    (data >> 3) & 1;
    isEmissive =       (data >> 4) & 1;
    textureId =        (data >> 5) & 511;
}

struct VSInput {
    uint vertexID     : SV_VertexID;
    uint baseInstance : SV_StartInstanceLocation;
    uint drawID       : SV_DrawIndex;
};

struct VSOutput {
    float4 position : SV_POSITION;
    float3 fragPos;
    float2 uv;
    float ambientOcclusion;

    nointerpolation uint data;
    // orientation 3 bits
    // isTranslucent 1 bit
    // isEmissive 1 bit
    // texture_id 9 bits
};

#include "uniforms.slang"
#include "skyColor.slang"
#include "fog.slang"

static const int2 model_face[8] = {
    int2(0, 0), int2(1, 0), int2(1, 1), int2(0, 1),
    int2(0, 0), int2(0, 1), int2(1, 1), int2(1, 0)
};

static const int2 model_face_flipped[8] = {
    int2(1, 0), int2(1, 1), int2(0, 1), int2(0, 0),
    int2(0, 1), int2(1, 1), int2(1, 0), int2(0, 0)
};

static const int ao_order[8] = {
    1, 2, 3, 0,
    3, 2, 1, 0
};

static const int ao_order_flipped[8] = {
    0, 1, 2, 3,
    0, 3, 2, 1
};

int2 rotate_uv(int2 uv, int rot) {
    switch (rot) {
        case 0: return uv;
        case 1: return int2(uv.y, 1 - uv.x);     // 90°
        case 2: return int2(1 - uv.x, 1 - uv.y); // 180°
        case 3: return int2(1 - uv.y, uv.x);     // 270°
    }
    return uv;
}

[[vk::push_constant]] uniform ImmutablePtr<ShaderData> u;

[shader("vertex")]
VSOutput main(VSInput input) {
    VSOutput output;

    uint64_t* blockFacesData = u.blocks_faces;
    float4* chunkPositions = u.chunk_positions;

    uint64_t data = blockFacesData[input.baseInstance + input.vertexID / 6];

    int3 block_pos = int3(
        int((data >> 0)  & 63),
        int((data >> 6)  & 63),
        int((data >> 12) & 63)
    );


    int orientation = int((data >> 18) & 7);
    int texture_id  = int((data >> 21) & 511);

    int ao[4] = {
        int((data >> 32) & 3),
        int((data >> 34) & 3),
        int((data >> 36) & 3),
        int((data >> 38) & 3)
    };

    uint isTranslucent = uint((data >> 40) & 1);
    uint isEmissive = uint((data >> 41) & 1);

    int offset = (orientation == 1 || orientation == 3) ? 4 : 0;
    int vertex_index = (input.vertexID % 4) + offset;

    bool flip = (ao[0] + ao[2]) > (ao[1] + ao[3]);
    const int2[8] model = flip ? model_face : model_face_flipped;
    const int[8] ao_index = flip ? ao_order_flipped : ao_order;

    int2 uv = model[vertex_index];
    float3 model_offset;

    switch (orientation) {
        case 0: model_offset = float3(uv.x, 1, uv.y); break; // TOP
        case 1: model_offset = float3(uv.x, 0, uv.y); break; // BOTTOM
        case 2: model_offset = float3(uv.x, uv.y, 0); break; // FRONT
        case 3: model_offset = float3(uv.x, uv.y, 1); uv.x = 1 - uv.x; break; // BACK
        case 4: model_offset = float3(0, uv.x, uv.y); uv = rotate_uv(uv, 3); break; // LEFT
        case 5: model_offset = float3(1, uv.y, uv.x); break; // RIGHT
    }

    float ao_factor = float(ao[ao_index[vertex_index]]) / 3.0;

    float3 worldPos = chunkPositions[input.drawID].xyz + block_pos + model_offset;

    // worldPos.y *= -1.0;

    // output.FragPosLightSpace = uniforms.lightSpaceMatrix * float4(worldPos, 1.0);

    output.position = mul(u.projection_view, float4(worldPos, 1.0));

    output.fragPos = worldPos;
    output.uv = uv;
    output.ambientOcclusion = ao_factor;
    output.data = packData(orientation, isTranslucent, isEmissive, uint(texture_id));

    return output;
}

// ---------

// Global bindless texture array
// [[vk::binding(0, 0)]] Sampler2D g_Textures[];

[[vk::binding(0, 0)]] SamplerState g_Sampler;
[[vk::binding(1, 0)]] Texture2D<float4> g_Textures[];


static const float3 orientation_normal_table[6] = {
    float3(0.0, 1.0, 0.0), // Top = 0
    float3(0.0, -1.0, 0.0), // Bottom = 1
    float3(0.0, 0.0, -1.0), // Front = 2
    float3(0.0, 0.0, 1.0), // Back = 3
    float3(-1.0, 0.0, 0.0), // Left = 4
    float3(1.0, 0.0, 0.0), // Right = 5
};

struct FragOutput {
    float4 color  : SV_Target0;
    // float4 normal : SV_Target1;
    // float  depth  : SV_Depth;
};

#include "SRGB.slang"

[shader("fragment")]
FragOutput main(VSOutput input, float4 fragCoord : SV_Position) {

    uint orientation;
    uint isTranslucent;
    uint isEmissive;
    uint texture_id;
    unpackData(input.data, orientation, isTranslucent, isEmissive, texture_id);

    float2 uv = (fragCoord.xy - 0.5*u.resolution.xy) / u.resolution.y;

    // float4 color = float4(0.2, 1.0, 0.0, 1.0);
    // float4 color = texture(texture_handles[fs_in_texture_id], fs_in.uv).rgba;
    // float4 color = g_Textures[0].Sample(input.uv).rgba;
    // float4 color = g_Textures[texture_id].Sample(input.uv).rgba;
    float4 color = g_Textures[NonUniformResourceIndex(texture_id)].Sample(g_Sampler, input.uv);

    color.rgb = toLinearSRGB(color.rgb); // pow(color.rgb, float3(2.2));

    float3 normal = orientation_normal_table[orientation];
    float3 lightColor = float3(255.0, 244.0, 196.0) / 255.0;

    // ambient
    float ambientStrength = 0.15;// 35;
    float3 ambient = ambientStrength * lightColor;

    // diffuse
    float diff = max(dot(normal, normalize(u.sunDirection.xyz)), 0.0);
    float3 diffuse = diff * lightColor;

    if (isTranslucent == 0 && color.a < 0.65) { // magic value
        discard;
    }

    // calculate shadow
    // float shadow = 0.0;
    // if (uniforms.shadows_enabled == 1) {
    //     shadow = ShadowCalculation(u_shadowmap, uniforms.view, fs_in.frag_pos, normal, normalize(uniforms.sunDirection.xyz), uniforms.shadow_bias, uniforms.cascadeCount);
    //     // shadow = float(isInShadow(u_shadowmap, uniforms.view, fs_in.frag_pos)); // non-pcf simple hard shadows
    // }

    // if cube face is not facing light, then it's in its own shadow
    // if (dot(normal, uniforms.sunDirection.xyz) < 0.0
    // || uniforms.sunDirection.y < 0.0) // if sun is under the ground (points up)
    //     shadow = 1.0;


    // if (fs_in_isEmissive == 1) {
    //     shadow = 0.0;
    //     diffuse = lightColor;
    // }

    float3 lighting = (ambient + diffuse) * color.rgb;
    // float3 lighting = (ambient + (1.0 - shadow) * diffuse) * color.rgb;


    if (u.ambient_occlusion_enabled == 1) {
        lighting = lerp(lighting * (1.0 - u.ambient_occlusion_strength), lighting, input.ambientOcclusion);
    }

    { // FOG
        float3 worldPos = input.fragPos;
        float3 delta = worldPos - u.viewPosition.xyz;
        float fragDistance = length(delta);
        float3 ray = normalize(delta);
        float3 skyColor = getSkyColor(ray, u.sunDotAngle);
        float3 rd = normalize(worldPos - u.viewPosition.xyz);
        lighting = applyFog(lighting, fragDistance, rd, u.sunDirection.xyz, skyColor, u.fogDensity);
    }


// #define DEBUG_SHADOWMAP_LAYER
// #ifdef DEBUG_SHADOWMAP_LAYER
//     int layer = getShadowMapLayer(u.view, fs_in.frag_pos, u.cascadeCount);
//     float3 layerColor;
//     if (layer == 0) {
//         layerColor = float3(1.0, 0.0, 0.0);
//     } else if (layer == 1) {
//         layerColor = float3(0.0, 1.0, 0.0);
//     } else if (layer == 2) {
//         layerColor = float3(0.0, 0.0, 1.0);
//     } else if (layer == 3) {
//         layerColor = float3(1.0, 0.0, 1.0);
//     }

//     lighting = mix(lighting, layerColor, 0.4);
// #endif


    FragOutput output;
    // output.color = float4(0.0, 1.0, 0.0, 1.0);
    output.color = float4(lighting, color.a);
    // gPosition = fs_in.frag_pos;
    // gNormals = normal;
    return output;
}





/*
#version 460 core
#extension GL_ARB_bindless_texture : require

layout(std430, binding = 0) readonly buffer ssbo_texture_handles {
    sampler2D texture_handles[];
};

#include "uniforms.glsl"
#include "shadowmapping.glsl"
#include "utils/SRGB.glsl"
#include "utils/fog.glsl"
#include "skyColor.glsl"

layout (location = 0) out float4 FragColor;
layout (location = 1) out float3 gPosition;
layout (location = 2) out float3 gNormals;

uniform sampler2DArray u_shadowmap;

void main()
{
    uint fs_in_orientation;
    uint fs_in_isTranslucent;
    uint fs_in_isEmissive;
    uint fs_in_texture_id;
    unpackData(fs_in.data, fs_in_orientation, fs_in_isTranslucent, fs_in_isEmissive, fs_in_texture_id);

    vec2 uv = (gl_FragCoord.xy - 0.5*uniforms.resolution.xy) / uniforms.resolution.y;

    // float4 color = float4(0.2, 1.0, 0.0, 1.0);
    float4 color = texture(texture_handles[fs_in_texture_id], fs_in.uv).rgba;
    color.rgb = toLinearSRGB(color.rgb);// pow(color.rgb, float3(2.2));

    float3 normal = orientation_normal_table[fs_in_orientation];
    float3 lightColor = float3(255.0, 244.0, 196.0) / 255.0;

    // ambient
    float ambientStrength = 0.15;// 35;
    float3 ambient = ambientStrength * lightColor;

    // diffuse
    float diff = max(dot(normal, normalize(uniforms.sunDirection.xyz)), 0.0);
    float3 diffuse = diff * lightColor;

    if (fs_in_isTranslucent == 0 && color.a < 0.65) { // magic value
        discard;
    }

    // calculate shadow
    float shadow = 0.0;
    if (uniforms.shadows_enabled == 1) {
        shadow = ShadowCalculation(u_shadowmap, uniforms.view, fs_in.frag_pos, normal, normalize(uniforms.sunDirection.xyz), uniforms.shadow_bias, uniforms.cascadeCount);
        // shadow = float(isInShadow(u_shadowmap, uniforms.view, fs_in.frag_pos)); // non-pcf simple hard shadows
    }

    // if cube face is not facing light, then it's in its own shadow
    if (dot(normal, uniforms.sunDirection.xyz) < 0.0
    || uniforms.sunDirection.y < 0.0) // if sun is under the ground (points up)
        shadow = 1.0;


    if (fs_in_isEmissive == 1) {
        shadow = 0.0;
        diffuse = lightColor;
    }

    // float3 lighting = (ambient + diffuse) * color.rgb;
    float3 lighting = (ambient + (1.0 - shadow) * diffuse) * color.rgb;


    if (uniforms.ambient_occlusion_enabled == 1) {
        lighting = mix(lighting * (1.0 - uniforms.ambient_occlusion_strength), lighting, fs_in.ambient_occlusion);
    }


    { // FOG
        float3 worldPos = fs_in.frag_pos;
        float3 delta = worldPos - uniforms.viewPosition.xyz;
        float fragDistance = length(delta);
        float3 ray = normalize(delta);
        float3 skyColor = getSkyColor(ray, uniforms.sunDotAngle);
        float3 rd = normalize(worldPos - uniforms.viewPosition.xyz);
        lighting = applyFog(lighting, fragDistance, rd, uniforms.sunDirection.xyz, skyColor, uniforms.fogDensity);
    }



// #define DEBUG_SHADOWMAP_LAYER
#ifdef DEBUG_SHADOWMAP_LAYER
    int layer = getShadowMapLayer(uniforms.view, fs_in.frag_pos, uniforms.cascadeCount);
    float3 layerColor;
    if (layer == 0) {
        layerColor = float3(1.0, 0.0, 0.0);
    } else if (layer == 1) {
        layerColor = float3(0.0, 1.0, 0.0);
    } else if (layer == 2) {
        layerColor = float3(0.0, 0.0, 1.0);
    } else if (layer == 3) {
        layerColor = float3(1.0, 0.0, 1.0);
    }

    lighting = mix(lighting, layerColor, 0.4);
#endif


    FragColor = float4(lighting, color.a);
    gPosition = fs_in.frag_pos;
    gNormals = normal;
}

*/
