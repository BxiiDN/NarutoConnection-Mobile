#version 450
#extension GL_GOOGLE_include_directive : require
layout(location = 0) in vec3 inPos;
layout(location = 3) in uvec4 inBones;
layout(location = 4) in vec4 inWeights;
layout(push_constant) uniform PC { mat4 model; vec4 tint; vec4 material; ivec4 skin; } pc;
layout(std430, set = 1, binding = 0) readonly buffer Bones { mat4 m[]; } bones;
#include "frame.glsl"
void main() {
    vec4 p = vec4(inPos, 1.0);
    float wsum = inWeights.x + inWeights.y + inWeights.z + inWeights.w;
    if (pc.skin.x >= 0 && wsum > 0.0) {
        int last = pc.skin.y - 1;
        mat4 s = inWeights.x * bones.m[min(pc.skin.x + int(inBones.x), last)]
               + inWeights.y * bones.m[min(pc.skin.x + int(inBones.y), last)]
               + inWeights.z * bones.m[min(pc.skin.x + int(inBones.z), last)]
               + inWeights.w * bones.m[min(pc.skin.x + int(inBones.w), last)];
        p = s * p / wsum;
    }
    gl_Position = frame.shadowViewProj * (pc.model * p);
}
