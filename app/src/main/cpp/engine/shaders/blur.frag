#version 450
// Separable 9-tap Gaussian using 5 bilinear fetches. a.xy = direction * texel size.
layout(set = 0, binding = 0) uniform sampler2D src;
layout(push_constant) uniform P { vec4 a; vec4 b; } p;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 o;
void main() {
    vec2 d = p.a.xy;
    vec3 c = texture(src, vUv).rgb * 0.2270270270;
    c += texture(src, vUv + d * 1.3846153846).rgb * 0.3162162162;
    c += texture(src, vUv - d * 1.3846153846).rgb * 0.3162162162;
    c += texture(src, vUv + d * 3.2307692308).rgb * 0.0702702703;
    c += texture(src, vUv - d * 3.2307692308).rgb * 0.0702702703;
    o = vec4(c, 1.0);
}
