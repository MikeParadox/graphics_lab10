#version 330 core

in vec2 aPosition;

void main()
{
    // The supplied coordinates are already in normalized device coordinates.
    gl_Position = vec4(aPosition, 0.0, 1.0);
}
