#include "random.slang"

float getSlopeScaledBias(float3 N, float3 L)
{
    float cosAlpha = clamp(dot(N, L), 0.0, 1.0);
    float sinAlpha = sqrt(1.0 - cosAlpha * cosAlpha);     // sin(acos(L*N))
    float tanAlpha = sinAlpha / cosAlpha;                 // tan(acos(L*N))
    return max(0.0001, tanAlpha);
}

int getShadowMapLayer(float4x4 viewMatrix, float3 fragWorldPos, int cascadeCount)
{
    float4 fragPosViewSpace = mul(viewMatrix, float4(fragWorldPos, 1.0));
    float depthValue = abs(fragPosViewSpace.z);
    // float depthValue = distance(fragWorldPos, u.viewPosition.xyz);

    int layer = -1;
    for (int i = 0; i < cascadeCount; ++i)
    {
        if (depthValue < u.cascadePlaneDistances[i])
        {
            layer = i;
            break;
        }
    }
    // if (layer == -1)
    //     layer = cascadeCount;

    return layer;
}

float ShadowCalculation(Sampler2DArray shadowMap, float4x4 viewMatrix, float3 fragWorldPos, float3 normal, float3 lightDirection, float shadowBias, int cascadeCount)
{
    int layer = getShadowMapLayer(viewMatrix, fragWorldPos, cascadeCount);
    if (layer == -1) return 0.0;

    float4 fragPosLightSpace = mul(u.lightSpaceMatrices[layer], float4(fragWorldPos, 1.0));

    // perform perspective divide
    float3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;

    // transform to [0,1] range
    // projCoords = projCoords * 0.5 + 0.5;
    projCoords.xy = float2(projCoords.x * 0.5 + 0.5, 0.5 - projCoords.y * 0.5);

// get closest depth value from light's perspective (using [0,1] range fragPosLight as coords)
    // float closestDepth = texture(shadowMap, float3(projCoords.xy, 0)).r;

    // get depth of current fragment from light's perspective
    float currentDepth = projCoords.z;
    if (currentDepth > 1.0) {
        return 0.0;
    }

    // calculate bias (based on slope and sunDirection)
    float bias = shadowBias * getSlopeScaledBias(normal, lightDirection);

    // const float biasModifier = 0.5;
    // const float farPlane = 1000.0;
    // if (layer == cascadeCount)
    // {
    //     bias *= 1.0 / (farPlane * biasModifier);
    // }
    // else
    // {
    //     bias *= 1.0 / (u_cascadePlaneDistances[layer] * biasModifier);
    // }

    // PCF
    uint width, height, elements;
    shadowMap.GetDimensions(width, height, elements);

    float shadow = 0.0;
    float2 texelSize = 1.0 / float2(width, height);
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y)
        {
            // float2 offset = float2(0.0);
            float2 offset = float2(x, y) + rand(projCoords.xy + float2(x, y)); // smooth out shadows by using random offsets
            float pcfDepth = shadowMap.Sample(float3(projCoords.xy + offset * texelSize, layer)).r;
            shadow += (currentDepth - bias) > pcfDepth  ? 1.0 : 0.0;
        }
    }
    shadow /= 9.0;

    // keep the shadow at 0.0 when outside the far_plane region of the light's frustum.
    if (projCoords.z > 1.0)
        shadow = 0.0;

    return shadow;
}

bool isInShadow(Sampler2DArray shadowMap, float4x4 viewMatrix, float3 fragWorldPos, int cascadeCount)
{
    int layer = getShadowMapLayer(viewMatrix, fragWorldPos, cascadeCount);

    float4 fragPosLightSpace = mul(u.lightSpaceMatrices[layer], float4(fragWorldPos, 1.0));

    // perform perspective divide
    float3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;

    // transform to [0,1] range
    // projCoords = projCoords * 0.5 + 0.5;
    projCoords.xy = float2(projCoords.x * 0.5 + 0.5, 0.5 - projCoords.y * 0.5);

    // keep the shadow at 0.0 when outside the far_plane region of the light's frustum.
    if (projCoords.z > 1.0)
        return false;

    float depth = shadowMap.Sample(float3(projCoords.xy, layer)).r;
    const float bias = 0.00005;
    if (projCoords.z - bias > depth) {
        return true;
    }

    // keep the shadow at 0.0 when outside the far_plane region of the light's frustum.
    if (projCoords.z > 1.0)
        return false;

    return false;
}
