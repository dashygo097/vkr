#version 450

layout(set = 0, binding = 0) uniform sampler2D brightness;

layout(location = 0) in vec2 fragUV;
layout(location = 0) out vec4 color;

void main() {
    #ifdef HORIZONTAL
    vec2 axis = vec2(1, 0);
    #else
    vec2 axis = vec2(0, 1);
    #endif
    vec2 stepUV = axis / vec2(textureSize(brightness, 0));
    vec3 filtered = texture(brightness, fragUV).rgb * 0.227027;
    filtered += texture(brightness, fragUV + stepUV * 1.384615).rgb * 0.316216;
    filtered += texture(brightness, fragUV - stepUV * 1.384615).rgb * 0.316216;
    filtered += texture(brightness, fragUV + stepUV * 3.230769).rgb * 0.070270;
    filtered += texture(brightness, fragUV - stepUV * 3.230769).rgb * 0.070270;
    color = vec4(filtered, 1.0);
}
