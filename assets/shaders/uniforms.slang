#define MAT4 float4x4
#define VEC4 float4
#define VEC2 float2
#define U64 uint64_t

// #define BufferBlockFaces uint64_t
// #define BufferChunkPositions uint64_t
#define BufferBlockFaces uint64_t*
#define BufferChunkPositions float4*

#define INIT(x)

struct ShaderData {
    #include "../../src/game/renderer/uniforms_raw"
};
