#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf { mat4 qt_Matrix; float qt_Opacity; float dark; vec2 size; float time; vec4 baseIn; vec4 accent; vec4 warm; };
float box(vec2 p, vec2 b, float r) { vec2 q = abs(p) - b + r; return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r; }
mat2 rot(float a) { float s = sin(a), c = cos(a); return mat2(c, -s, s, c); }
void main() {
    vec4 base = vec4(baseIn.rgb / max(baseIn.a, 0.001), baseIn.a);   // uniforms arrive premultiplied
    // two out-of-focus panes sharing one light at the hinge
    float a = size.x / size.y;
    vec2 p = (qt_TexCoord0 - 0.5) * vec2(a, 1.0);
    float k = min(a, 1.35);
    vec2 h = vec2(0.10 * a + 0.012 * sin(time * 0.21), -0.05 + 0.012 * cos(time * 0.17));
    vec2 q = p - h;
    float l = box(rot(0.16) * (q + vec2(0.37 * k, -0.03)), vec2(0.33 * k, 0.40), 0.10);
    float r = box(rot(-0.16) * (q - vec2(0.37 * k, 0.05)), vec2(0.33 * k, 0.40), 0.10);
    float pl = smoothstep(0.012, -0.006, l), pr = smoothstep(0.012, -0.006, r);
    float g = exp(-dot(q, q) * 5.0);
    vec3 c = base.rgb * (1.0 + (0.5 - qt_TexCoord0.y) * mix(0.05, 0.25, dark));
    vec3 pane = mix(mix(base.rgb, accent.rgb, 0.17), mix(base.rgb, accent.rgb, 0.16), dark);
    c = mix(c, pane + g * mix(0.10, 0.05, dark), pl * 0.85);
    c = mix(c, pane * mix(0.985, 0.82, dark) + g * mix(0.08, 0.04, dark), pr * 0.70);
    c = mix(c, warm.rgb, exp(-dot(q, q) * 34.0) * mix(0.30, 0.16, dark));
    c += (fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) / 200.0;
    fragColor = vec4(clamp(c, 0.0, 1.0) * base.a, base.a) * qt_Opacity;
}
