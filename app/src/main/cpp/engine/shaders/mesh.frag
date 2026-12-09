#version 450
layout(set = 0, binding = 0) uniform sampler2D tex;
layout(push_constant) uniform PC { mat4 mvp; mat4 model; vec4 lightDir; vec4 tint; } pc;
layout(location = 0) in vec2 vUv;
layout(location = 1) in vec3 vNormal;
layout(location = 0) out vec4 outColor;
void main() {
    vec4 c = texture(tex, vUv) * pc.tint;
    // lightDir.w = 0 disables lighting (unlit materials, tests); otherwise half-Lambert.
    float l = pc.lightDir.w > 0.0 ? 0.5 + 0.5 * max(dot(normalize(vNormal), -normalize(pc.lightDir.xyz)), 0.0) : 1.0;
    if (c.a < 0.5) discard;
    outColor = vec4(c.rgb * l, c.a);
}
