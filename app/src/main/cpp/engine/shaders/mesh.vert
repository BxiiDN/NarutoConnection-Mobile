#version 450
#extension GL_GOOGLE_include_directive : require
layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUv;
layout(location = 3) in uvec4 inBones;
layout(location = 4) in vec4 inWeights;
// 112 bytes: within the 128-byte push-constant minimum every Vulkan driver guarantees.
layout(push_constant) uniform PC { mat4 model; vec4 tint; vec4 material; ivec4 skin; } pc;
// Bone palette of the frame: skin matrices (bone world * inverse bind), indexed from pc.skin.x.
layout(std430, set = 1, binding = 0) readonly buffer Bones { mat4 m[]; } bones;
#include "frame.glsl"
layout(location = 0) out vec2 vUv;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec3 vWorld;
void main() {
    vec4 p = vec4(inPos, 1.0);
    vec3 n = inNormal;
    float wsum = inWeights.x + inWeights.y + inWeights.z + inWeights.w;
    if (pc.skin.x >= 0 && wsum > 0.0) {
        int last = pc.skin.y - 1;
        mat4 s = inWeights.x * bones.m[min(pc.skin.x + int(inBones.x), last)]
               + inWeights.y * bones.m[min(pc.skin.x + int(inBones.y), last)]
               + inWeights.z * bones.m[min(pc.skin.x + int(inBones.z), last)]
               + inWeights.w * bones.m[min(pc.skin.x + int(inBones.w), last)];
        p = s * p / wsum;
        n = mat3(s) * n;
    }
    vec4 w = pc.model * p;
    vUv = inUv;
    vNormal = mat3(pc.model) * n;
    vWorld = w.xyz;
    gl_Position = frame.viewProj * w;
}
