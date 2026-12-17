// Shared per-frame uniforms (set 2, binding 0). Layout mirrors FrameUbo in renderer.cpp (std140).
layout(std140, set = 2, binding = 0) uniform Frame {
    mat4 viewProj;
    mat4 shadowViewProj;
    vec4 camPos;        // xyz camera, w time (s)
    vec4 sunDir;        // xyz direction the light travels, w: 0 unlit, 1 lit, 2 legacy half-Lambert
    vec4 sunColor;      // rgb * intensity
    vec4 skyAmbient;    // rgb
    vec4 groundAmbient; // rgb
    vec4 fog;           // rgb colour, w density (exp2 fog, 0 = off)
    vec4 pointPos[4];   // xyz position, w radius
    vec4 pointColor[4]; // rgb * intensity
    ivec4 counts;       // x point lights, y shadows on, z PCF radius (0..2)
    vec4 shadowParams;  // x depth bias, y 1/shadow map size, z normal offset (world units)
} frame;
