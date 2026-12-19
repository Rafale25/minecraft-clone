#define MAT4 float4x4
#define VEC4 float4
#define VEC2 float2
#define INIT(x)

struct ShaderData {
    #include "../../src/game/renderer/uniforms_raw"
};
