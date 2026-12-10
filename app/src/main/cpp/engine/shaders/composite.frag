#version 450
// HDR scene + bloom -> exposure -> ACES (Narkowicz fit) -> vignette. a: x bloom intensity, y exposure,
// z tonemap on/off, w vignette strength. b.x = 1: write luma to alpha for FXAA.
layout(set = 0, binding = 0) uniform sampler2D scene;
layout(set = 0, binding = 1) uniform sampler2D bloom;
layout(push_constant) uniform P { vec4 a; vec4 b; } p;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 o;
vec3 aces(vec3 x) { return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
void main() {
    vec4 s = texture(scene, vUv);
    vec3 c = s.rgb;
    if (p.a.x > 0.0) c += texture(bloom, vUv).rgb * p.a.x;
    c *= p.a.y;
    if (p.a.z > 0.5) c = aces(c);
    if (p.a.w > 0.0) {
        vec2 d = vUv - 0.5;
        c *= clamp(1.0 - p.a.w * dot(d, d) * 2.0, 0.0, 1.0);
    }
    c = clamp(c, 0.0, 1.0);
    float a = p.b.x > 0.5 ? dot(c, vec3(0.299, 0.587, 0.114)) : s.a;
    o = vec4(c, a);
}
