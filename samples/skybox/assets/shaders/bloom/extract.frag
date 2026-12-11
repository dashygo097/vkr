#version 450

layout(set = 0, binding = 0) uniform sampler2D sceneColor;

layout(location = 0) in vec2 fragUV;
layout(location = 0) out vec4 color;

vec3 highlights(vec3 sampleColor) {
    float brightness = max(sampleColor.r, max(sampleColor.g, sampleColor.b));
    const float threshold = 1.1;
    const float knee = 0.45;
    float soft = clamp(brightness - threshold + knee, 0.0, 2.0 * knee);
    float contribution = max(brightness - threshold, soft * soft / (4.0 * knee));
    return sampleColor * (contribution / max(brightness, 0.0001));
}

void main() {
    vec2 stepUV = 1.0 / vec2(textureSize(sceneColor, 0));
    vec3 result = vec3(0.0);
    for (int y = -1; y <= 1; y += 2) {
        for (int x = -1; x <= 1; x += 2) {
            result += highlights(texture(sceneColor, fragUV + vec2(x, y) * stepUV).rgb);
        }
    }
    color = vec4(result * 0.25, 1.0);
}
