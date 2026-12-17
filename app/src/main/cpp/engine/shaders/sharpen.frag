#version 450
// Contrast-adaptive sharpening (own implementation): a 5-tap unsharp filter whose strength falls where the
// neighbourhood already has high contrast, and whose result never leaves the local min/max by more than a
// small margin, so edges do not ring. a.xy = texel size, a.z = strength 0..1.
layout(set = 0, binding = 0) uniform sampler2D src;
layout(push_constant) uniform P { vec4 a; vec4 b; } p;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 o;
void main() {
    vec2 t = p.a.xy;
    vec3 c = texture(src, vUv).rgb;
    vec3 n = texture(src, vUv + vec2(0.0, -t.y)).rgb, s = texture(src, vUv + vec2(0.0, t.y)).rgb;
    vec3 w = texture(src, vUv + vec2(-t.x, 0.0)).rgb, e = texture(src, vUv + vec2(t.x, 0.0)).rgb;
    vec3 lo = min(c, min(min(n, s), min(w, e)));
    vec3 hi = max(c, max(max(n, s), max(w, e)));
    vec3 range = hi - lo;
    vec3 k = p.a.z * 1.5 * (1.0 - range);                  // adaptive: strong detail gets less
    vec3 r = c + (c - 0.25 * (n + s + w + e)) * k;
    vec3 margin = range * 0.25 * p.a.z;
    o = vec4(clamp(r, max(lo - margin, 0.0), min(hi + margin, 1.0)), 1.0);
}
