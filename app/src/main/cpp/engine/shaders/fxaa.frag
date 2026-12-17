#version 450
// FXAA (console-quality variant after T. Lottes), luma in alpha. a.xy = texel size.
layout(set = 0, binding = 0) uniform sampler2D src;
layout(push_constant) uniform P { vec4 a; vec4 b; } p;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 o;
void main() {
    vec2 t = p.a.xy;
    float lNW = texture(src, vUv + vec2(-t.x, -t.y)).a, lNE = texture(src, vUv + vec2(t.x, -t.y)).a;
    float lSW = texture(src, vUv + vec2(-t.x, t.y)).a, lSE = texture(src, vUv + vec2(t.x, t.y)).a;
    vec4 m = texture(src, vUv);
    float lM = m.a;
    float lMin = min(lM, min(min(lNW, lNE), min(lSW, lSE)));
    float lMax = max(lM, max(max(lNW, lNE), max(lSW, lSE)));
    if (lMax - lMin < max(0.0312, lMax * 0.125)) { o = vec4(m.rgb, 1.0); return; }
    vec2 dir = vec2(-((lNW + lNE) - (lSW + lSE)), ((lNW + lSW) - (lNE + lSE)));
    float red = max((lNW + lNE + lSW + lSE) * 0.25 * 0.125, 1.0 / 128.0);
    float rcp = 1.0 / (min(abs(dir.x), abs(dir.y)) + red);
    dir = clamp(dir * rcp, vec2(-8.0), vec2(8.0)) * t;
    vec3 a = 0.5 * (texture(src, vUv + dir * (1.0 / 3.0 - 0.5)).rgb + texture(src, vUv + dir * (2.0 / 3.0 - 0.5)).rgb);
    vec3 b = a * 0.5 + 0.25 * (texture(src, vUv - dir * 0.5).rgb + texture(src, vUv + dir * 0.5).rgb);
    float lB = dot(b, vec3(0.299, 0.587, 0.114));
    o = vec4((lB < lMin || lB > lMax) ? a : b, 1.0);
}
