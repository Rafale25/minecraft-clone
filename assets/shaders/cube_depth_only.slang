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
    float2 uv;
    nointerpolation uint texture_id;
};

#include "uniforms.slang"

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

// [[vk::push_constant]] uniform ImmutablePtr<ShaderData> u;
struct PC {
    ImmutablePtr<ShaderData> u;
    uint cascade;
};
[[vk::push_constant]] PC pc;

#define u pc.u

[shader("vertex")]
VSOutput main(VSInput input) {
    uint64_t* blockFacesData = u.blocks_faces;
    float4* chunkPositions = u.chunk_positions;

    int* header = ((int*)blockFacesData) + input.baseInstance * 2; // *2: one uint64 = two ints
    float3 chunkPos = float3(header[0], header[1], header[2]) * u.chunkSize;
    int headerOffset = 2;
    uint64_t data = blockFacesData[input.baseInstance + headerOffset + input.vertexID / 6];

    int3 block_pos = int3(
        int((data >> 0)  & 63),
        int((data >> 6)  & 63),
        int((data >> 12) & 63)
    );

    int orientation = int((data >> 18) & 7);
    int texture_id  = int((data >> 21) & 511);

    int offset = (orientation == 1 || orientation == 3) ? 4 : 0;
    int vertex_index = (input.vertexID % 4) + offset;

    // bool flip = (ao[0] + ao[2]) > (ao[1] + ao[3]);
    // const int2[8] model = flip ? model_face : model_face_flipped;

    int2 uv = model_face[vertex_index];
    float3 model_offset;

    switch (orientation) {
        case 0: model_offset = float3(uv.x, 1, uv.y); break; // TOP
        case 1: model_offset = float3(uv.x, 0, uv.y); break; // BOTTOM
        case 2: model_offset = float3(uv.x, uv.y, 0); break; // FRONT
        case 3: model_offset = float3(uv.x, uv.y, 1); uv.x = 1 - uv.x; break; // BACK
        case 4: model_offset = float3(0, uv.x, uv.y); uv = rotate_uv(uv, 3); break; // LEFT
        case 5: model_offset = float3(1, uv.y, uv.x); break; // RIGHT
    }

    float3 worldPos = chunkPos + block_pos + model_offset;
    // float4 position = mul(u.lightSpaceMatrix, float4(worldPos, 1.0));
    float4 position = mul(u.lightSpaceMatrices[pc.cascade], float4(worldPos, 1.0));
    // float4 position = float4(worldPos, 1.0);


    VSOutput output;
    output.position = position;
    output.uv = uv;
    output.texture_id = texture_id;
    return output;
}

// ----

[[vk::binding(0, 0)]] SamplerState g_Sampler;
[[vk::binding(1, 0)]] Sampler2DArray g_shadowmap;
[[vk::binding(2, 0)]] Texture2D<float4> g_Textures[];

[shader("fragment")]
void main(VSOutput input) {
    float4 color = g_Textures[NonUniformResourceIndex(input.texture_id)].Sample(g_Sampler, input.uv);

    if (color.a < 0.65) { // magic value
        discard;
    }
}
