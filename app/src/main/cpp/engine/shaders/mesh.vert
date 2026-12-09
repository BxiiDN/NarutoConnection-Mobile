#version 450
layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUv;
layout(push_constant) uniform PC { mat4 mvp; mat4 model; vec4 lightDir; vec4 tint; } pc;
layout(location = 0) out vec2 vUv;
layout(location = 1) out vec3 vNormal;
void main() {
    vUv = inUv;
    vNormal = mat3(pc.model) * inNormal;
    gl_Position = pc.mvp * vec4(inPos, 1.0);
}
