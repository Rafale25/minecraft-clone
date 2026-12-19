// https://www.shadertoy.com/view/4ljBRy
// quick and pretty sky colour
float3 SkyColour(float3 ray)
{
    return exp2(-ray.y/float3(.1,.3,.6)); // blue
//    return exp2(-ray.y/float3(.18,.2,.28))*float3(1,.95,.8); // overcast
//    return exp2(-ray.y/float3(.1,.2,.8))*float3(1,.75,.5); // dusk
//    return exp2(-ray.y/float3(.03,.2,.9)); // tropical blue
//    return exp2(-ray.y/float3(.4,.06,.01)); // orange-red
//    return exp2(-ray.y/float3(.1,.2,.01)); // green
}

float3 SkyColourMorning(float3 ray)
{
   return exp2(-ray.y/float3(.1,.2,.8))*float3(1,.75,.5); // dusk
}

float3 skyray(float2 uv, float fieldOfView, float aspectRatio)
{
    float d = 0.5 / tan(fieldOfView / 2.0);
    return float3((uv.x - 0.5) * aspectRatio, uv.y - 0.5, -d);
}

float3 getSkyColor(float3 ray, float sunAngle) {
    // Dynamic horizon height based on camera.y
    // const float horizon_height = -u_viewPosition.y * 0.001; //-0.15;
    // ray = normalize(ray - float3(0.0, horizon_height, 0.0));

    float3 tint = float3(1);
    float3 skyColorMorning = SkyColourMorning(ray.xyz);
    float3 skyColorZenit = SkyColour(ray.xyz);

    float3 color = lerp(skyColorMorning, skyColorZenit, clamp(sunAngle, 0.0, 1.0));
    color *= tint;

    // corrections
    color = 0.6 + (clamp(color, 0.0, 1.0) - 0.6);
    color = pow(color, float3(1.0/2.2));

    return color;
}

void mixSunColor(inout float3 color, float3 sunColor, float3 ray, float3 sunDirection)
{
    // sun glow (mimics athmosphere scattering)
    float sunAmount = max( dot(ray, sunDirection), 0.0 );
    // color = mix( color, sunColor, pow(sunAmount, 4.0) );

    // sun
    float sun = pow(max(0.0, dot(ray, normalize(sunDirection))), 4096.0) * 1.0;
    float groundToSkyT = smoothstep(-0.1, 0.0, ray.y);
    float sunMask = (groundToSkyT >= 1.0) ? 1.0 : 0.0;
    color += sun * groundToSkyT;
}
