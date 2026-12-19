#version 460 core

layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec3 gPosition;

in vec3 f_worldPosition;

void main()
{
    FragColor = vec4(1.0, 0.5, 0.2, 1.0);
    gPosition = f_worldPosition;
};
