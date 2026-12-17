#version 450
#extension GL_GOOGLE_include_directive : require
layout(set = 0, binding = 0) uniform sampler2D tex;
layout(set = 2, binding = 1) uniform sampler2DShadow shadowMap;
// material: x shininess (Blinn-Phong exponent), y specular strength, z emissive, w flags
// flags (bit): 1 alpha test, 2 unlit, 4 receive shadow
layout(push_constant) uniform PC { mat4 model; vec4 tint; vec4 material; ivec4 skin; } pc;
#include "frame.glsl"
layout(location = 0) in vec2 vUv;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec3 vWorld;
layout(location = 0) out vec4 outColor;

float shadowFactor(vec3 world, vec3 n) {
    if (frame.counts.y == 0 || (pc.skin.z & 4) == 0) return 1.0;
    vec4 s = frame.shadowViewProj * vec4(world + n * frame.shadowParams.z, 1.0);
    vec3 c = s.xyz / s.w;
    vec2 uv = c.xy * 0.5 + 0.5;
    if (uv.x <= 0.0 || uv.y <= 0.0 || uv.x >= 1.0 || uv.y >= 1.0 || c.z >= 1.0) return 1.0;
    float ref = c.z - frame.shadowParams.x;
    int r = frame.counts.z;
    float sum = 0.0, cnt = 0.0;
    for (int y = -r; y <= r; ++y)
        for (int x = -r; x <= r; ++x) {
            sum += texture(shadowMap, vec3(uv + vec2(x, y) * frame.shadowParams.y, ref));
            cnt += 1.0;
        }
    return sum / cnt;
}

void main() {
    vec4 c = texture(tex, vUv) * pc.tint;
    int flags = pc.skin.z;
    if ((flags & 1) != 0 && c.a < 0.5) discard;
    float mode = frame.sunDir.w;
    if (mode == 2.0) {   // legacy: half-Lambert, no specular/ambient/shadow (renderer self-test reference)
        float l = 0.5 + 0.5 * max(dot(normalize(vNormal), -normalize(frame.sunDir.xyz)), 0.0);
        outColor = vec4(c.rgb * l, c.a);
        return;
    }
    if (mode == 0.0 || (flags & 2) != 0) { outColor = vec4(c.rgb * (1.0 + pc.material.z), c.a); return; }
    vec3 n = normalize(vNormal);
    vec3 v = normalize(frame.camPos.xyz - vWorld);
    if (dot(n, v) < 0.0) n = -n;                       // double-sided lighting
    vec3 L = -normalize(frame.sunDir.xyz);
    float ndl = max(dot(n, L), 0.0);
    float sh = shadowFactor(vWorld, n);
    vec3 hemi = mix(frame.groundAmbient.rgb, frame.skyAmbient.rgb, n.y * 0.5 + 0.5);
    vec3 h = normalize(L + v);
    float spec = pc.material.y * pow(max(dot(n, h), 0.0), pc.material.x) * step(0.0, ndl);
    vec3 lit = c.rgb * (hemi + frame.sunColor.rgb * ndl * sh) + frame.sunColor.rgb * spec * sh;
    for (int i = 0; i < frame.counts.x; ++i) {
        vec3 d = frame.pointPos[i].xyz - vWorld;
        float dist = length(d);
        float att = clamp(1.0 - dist / frame.pointPos[i].w, 0.0, 1.0);
        att *= att;
        vec3 l2 = d / max(dist, 1e-4);
        float nd = max(dot(n, l2), 0.0);
        float sp = pc.material.y * pow(max(dot(n, normalize(l2 + v)), 0.0), pc.material.x) * step(0.0, nd);
        lit += frame.pointColor[i].rgb * att * (c.rgb * nd + sp);
    }
    lit += c.rgb * pc.material.z;                      // emissive
    if (frame.fog.w > 0.0) {
        float dist = length(frame.camPos.xyz - vWorld);
        float f = exp2(-frame.fog.w * frame.fog.w * dist * dist);
        lit = mix(frame.fog.rgb, lit, clamp(f, 0.0, 1.0));
    }
    outColor = vec4(lit, c.a);
}
