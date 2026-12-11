#version 450

struct Material {
    vec4 baseColor;
    vec4 emission;
    float roughness;
    float metallic;
    float tileScale;
};

struct Exhibit {
    mat4 model;
    Material material;
};

layout(set = 0, binding = 0, std140) uniform Frame {
    mat4 viewProjection;
    mat4 skyFromClip;
    mat4 lightViewProjection;
    vec4 eye;
    vec4 lightPosition;
} frame;

layout(set = 0, binding = 1, std140) uniform Exhibits {
    Exhibit values[8];
} exhibits;

layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;

layout(location = 0) out vec3 worldPosition;
layout(location = 1) out vec3 worldNormal;
layout(location = 2) flat out int exhibitIndex;

void main() {
    exhibitIndex = gl_InstanceIndex;
    mat4 model = exhibits.values[exhibitIndex].model;
    vec4 world = model * vec4(position, 1.0);
    worldPosition = world.xyz;
    worldNormal = mat3(model) * normal;
    gl_Position = frame.viewProjection * world;
}
