#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf { mat4 qt_Matrix; float qt_Opacity; vec2 dir; };
layout(binding = 1) uniform sampler2D source;
void main() {
    // 25-tap gaussian folded to 13 bilinear fetches, sigma 5 texels
    vec4 c = texture(source, qt_TexCoord0) * 0.0808;
    const float o[6] = float[](1.4882, 3.4726, 5.4571, 7.4419, 9.4270, 11.4125);
    const float w[6] = float[](0.1534, 0.1257, 0.0879, 0.0524, 0.0267, 0.0116);
    for (int i = 0; i < 6; ++i) {
        c += texture(source, qt_TexCoord0 + dir * o[i]) * w[i];
        c += texture(source, qt_TexCoord0 - dir * o[i]) * w[i];
    }
    fragColor = c / 0.9962 * qt_Opacity;
}
