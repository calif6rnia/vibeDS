#version 440
layout(location = 0) in vec4 qt_Vertex;
layout(location = 1) in vec2 qt_MultiTexCoord0;
layout(location = 0) out vec2 vUv;
layout(location = 1) out vec2 vScreen;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix; float qt_Opacity; float radius; float depth; float lens;
    vec2 size; vec2 win; vec4 tint; vec2 light; float margin; float dark; float shadow; float rim; float pressed; float px; float tintA; float see; float crisp;
};
void main() {
    vUv = qt_MultiTexCoord0;
    gl_Position = qt_Matrix * qt_Vertex;
    vec2 ndc = gl_Position.xy / gl_Position.w;
    vScreen = vec2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
}
