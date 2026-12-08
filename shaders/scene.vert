#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in float aMat;
layout(location = 3) in float aBaseY;
layout(location = 4) in float aAO;

uniform mat4 uProjection;
uniform mat4 uView;

out vec3 vWorld;
out vec3 vNormal;
out float vMat;
out float vBaseY;
out float vAO;

void main()
{
    vWorld  = aPos;
    vNormal = aNormal;
    vMat    = aMat;
    vBaseY  = aBaseY;
    vAO     = aAO;

    gl_Position = uProjection * uView * vec4(aPos, 1.0);
}
