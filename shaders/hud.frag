#version 330 core
in vec2 vUV;
in vec4 vColor;
out vec4 FragColor;

uniform int   uMode;      // 0 = solid, 1 = vignette
uniform float uStrength;

void main()
{
    if (uMode == 1) {
        float d = distance(vUV, vec2(0.5));
        float v = smoothstep(0.34, 0.95, d);
        FragColor = vec4(0.0, 0.0, 0.0, v * uStrength);
    } else {
        FragColor = vColor;
    }
}
