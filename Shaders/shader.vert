#version 450

layout(binding = 0) uniform UniformBufferObject 
{
    mat4 model;
    mat4 proj;
    mat4 view;
    mat4 InverseView;
} ubo;

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inColor;
layout(location = 3) in vec2 inUV;
layout(location = 2) in vec3 inNormal;


layout(location = 0) out vec3 fragColor;
layout(location = 1) out vec2 fragTexCoord;

vec3 positions[3] = vec3[]
(
    vec3( 0.0, -0.5, 0.0),
    vec3( 0.5,  0.5, 0.0),
    vec3(-0.5,  0.5, 0.0)
);

vec3 colors[3] = vec3[]
(
    vec3(1.0, 0.0, 0.0),
    vec3(0.0, 1.0, 0.0),
    vec3(0.0, 0.0, 1.0)
);

vec2 uvs[3] = vec2[]
(
    vec2(0.5, 0.0),
    vec2(1.0, 1.0),
    vec2(0.0, 1.0)
);


void main() 
{
    //int index = gl_VertexIndex;

    //gl_Position = ubo.proj * ubo.view * ubo.model * vec4(positions[index], 1.0);

    //fragColor = colors[index];
    //fragTexCoord = uvs[index];
    
    gl_Position = ubo.proj * ubo.view * ubo.model * vec4(inPosition, 1.0);
    fragColor = inColor;
    fragTexCoord = inUV;
}