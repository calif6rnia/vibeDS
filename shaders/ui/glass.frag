#version 440
layout(location = 0) in vec2 vUv;
layout(location = 1) in vec2 vScreen;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix; float qt_Opacity; float radius; float depth; float lens;
    vec2 size; vec2 win; vec4 tint; vec2 light; float margin; float dark; float shadow; float rim; float pressed; float px; float tintA; float see; float crisp;
};
layout(binding = 1) uniform sampler2D soft;
layout(binding = 2) uniform sampler2D deep;
layout(binding = 3) uniform sampler2D sharp;   // half-size, unblurred: the thick rim refracts a legible image

float sdf(vec2 p, vec2 b, float r) { vec2 q = abs(p) - b + r; return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r; }

vec4 take(vec2 uv) { uv = clamp(uv, vec2(0.002), vec2(0.998)); vec4 c = mix(texture(soft, uv), texture(deep, uv), depth); return vec4(c.rgb / max(c.a, 0.02), c.a); }
vec4 bend(vec2 uv, float k) { vec4 f = take(uv); if (k <= 0.0) return f; vec4 c = texture(sharp, clamp(uv, vec2(0.002), vec2(0.998))); return mix(f, vec4(c.rgb / max(c.a, 0.02), c.a), k); }

void main() {
    vec2 full = size + 2.0 * margin;
    vec2 p = vUv * full - full * 0.5;
    vec2 b = size * 0.5;
    float r = min(radius, min(b.x, b.y));
    float d = sdf(p, b, r);
    float aa = max(fwidth(d), 0.001);
    float cover = clamp(0.5 - d / aa, 0.0, 1.0);

    // contact + ambient shadow, drawn only outside the body
    float s1 = sdf(p - vec2(0.0, margin * 0.22), b, r);
    float sh = shadow * (0.21 * exp(-pow(max(s1, 0.0) / (margin * 0.46), 2.0)) + 0.09 * exp(-pow(max(d, 0.0) / 2.5, 2.0)));
    sh *= (1.0 - cover) * smoothstep(0.0, margin * 0.25, min(full.x * 0.5 - abs(p.x), full.y * 0.5 - abs(p.y)));

    vec4 outc = vec4(vec3(0.0), sh * mix(0.95, 1.65, dark));
    if (cover > 0.0) {
        float e = 0.75;
        vec2 n = vec2(sdf(p + vec2(e, 0), b, r) - sdf(p - vec2(e, 0), b, r), sdf(p + vec2(0, e), b, r) - sdf(p - vec2(0, e), b, r));
        n /= max(length(n), 0.0001);
        float band = clamp(min(r, min(b.x, b.y)) * 0.9, 6.0, 26.0);
        float t = clamp(1.0 + d / band, 0.0, 1.0);
        // slope of a convex, circular bevel: rises steeply only near the rim
        float slope = 1.0 - sqrt(max(1.0 - t * t, 0.0));
        vec2 off = -n * slope * lens / win;
        float k = crisp * smoothstep(0.02, 0.30, slope) * 0.9;
        vec4 g = bend(vScreen + off, k);
        float ca = 0.07 * slope;
        vec3 c = vec3(bend(vScreen + off * (1.0 - ca * 2.0), k).r, g.g, bend(vScreen + off * (1.0 + ca * 2.0), k).b);
        float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
        c = mix(vec3(lum), c, mix(1.35, 0.95, depth));
        c = mix(pow(max(c, 0.0), vec3(0.62)), c, dark);      // light glass gathers light: bright and clean instead of grey
        lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
        // adaptive tint: pull harder when the backdrop fights with the theme's text colour
        float fight = mix(1.0 - lum, lum, dark);
        float ta = clamp(tintA + (1.0 - tintA) * 0.45 * smoothstep(0.35, 1.0, fight), 0.0, 1.0);
        c = mix(c, tint.rgb, ta * (1.0 - mix(0.55, 0.62, dark) * smoothstep(0.0, 0.75, slope)));

        // light: a window-space point; rim catches it on the facing and the far side
        vec2 L = light * win - vScreen * win;
        float dist = length(L);
        vec2 l = normalize(mix(vec2(-0.45, -0.9), L / max(dist, 1.0), 0.55));
        float facing = dot(n, l);
        float hair = smoothstep(-1.9 * px, -0.7 * px, d) ;
        float inner = smoothstep(-band * 0.55, 0.0, d);
        float spec = pow(max(facing, 0.0), 1.6) + 0.42 * pow(max(-facing, 0.0), 2.2) + 0.10;
        float near = exp(-dist / 260.0);
        // grazing reflection: the rim mirrors what lies just outside the panel
        vec4 o = texture(soft, clamp(vScreen + n * (10.0 - d * 1.6) / win, vec2(0.002), vec2(0.998)));
        vec3 env = o.rgb / max(o.a, 0.02);
        float fres = pow(t, 5.0) * 0.42 * min(rim, 1.0) * o.a;
        c = mix(c, env * 1.12 + 0.05, fres);
        c += rim * hair * spec * mix(0.85, 0.60, dark) * (1.0 + near * 0.6);
        c += rim * inner * inner * max(facing, 0.0) * mix(0.16, 0.07, dark);
        c -= (1.0 - hair) * inner * inner * max(-facing, 0.0) * mix(0.055, 0.09, dark);
        c += near * mix(0.05, 0.035, dark) * rim;
        c -= pressed * 0.05;
        // thin dark contour keeps a light panel readable on a light backdrop
        c *= 1.0 - hair * (1.0 - spec) * mix(0.10, 0.0, dark);
        c += (fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) / 255.0;
        // see = 1: where the backdrop itself is see-through (desktop behind the window), the untinted part of the panel is too
        float solid = mix(1.0, 1.0 - (1.0 - g.a) * (1.0 - ta), see);
        outc = mix(outc, vec4(clamp(c, 0.0, 1.0) * solid, solid), cover);
        outc.rgb *= 1.0;
    }
    if (cover <= 0.0) outc.rgb = vec3(0.0);
    fragColor = outc * qt_Opacity;
}
