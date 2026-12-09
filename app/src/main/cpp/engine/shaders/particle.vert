#version 450
#extension GL_GOOGLE_include_directive : require
// Billboards expanded on the CPU (world-space corners); colour per vertex.
layout(location = 0) in vec3 inPos;
layout(location = 1) in vec2 inUv;
layout(location = 2) in vec4 inColor;
#include "frame.glsl"
layout(location = 0) out vec2 vUv;
layout(location = 1) out vec4 vColor;
void main() { vUv = inUv; vColor = inColor; gl_Position = frame.viewProj * vec4(inPos, 1.0); }
