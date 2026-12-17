#version 450
// Bloom bright pass + 2x downsample: average of 4 bilinear taps, soft threshold (knee 0.5).
layout(set = 0, binding = 0) uniform sampler2D src;
layout(push_constant) uniform P { vec4 a; vec4 b; } p;   // a.xy texel of src, a.z threshold
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 o;
void main() {
    vec2 t = p.a.xy;
    vec3 c = (texture(src, vUv + vec2(-t.x, -t.y)).rgb + texture(src, vUv + vec2(t.x, -t.y)).rgb +
              texture(src, vUv + vec2(-t.x, t.y)).rgb + texture(src, vUv + vec2(t.x, t.y)).rgb) * 0.25;
    float br = max(c.r, max(c.g, c.b));
    float knee = 0.5 * p.a.z;
    float soft = clamp(br - p.a.z + knee, 0.0, 2.0 * knee);
    soft = soft * soft / (4.0 * knee + 1e-4);
    float w = max(soft, br - p.a.z) / max(br, 1e-4);
    o = vec4(c * w, 1.0);
}
