#version 330 core

out vec4 outColor;

void main()
{
    // Opaque pure green: R = 0, G = 1, B = 0, A = 1.
    outColor = vec4(0.0, 1.0, 0.0, 1.0);
}
