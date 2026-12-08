#version 330 core
// ---------------------------------------------------------------------------
//  Backrooms surface shader.
//  Every material (damp wallpaper, worn carpet, ceiling tiles, fluorescent
//  panels, doors, metal cabinets, cardboard, wet patches, the distant figure)
//  is produced procedurally here -- the project ships no image files at all.
// ---------------------------------------------------------------------------
in vec3 vWorld;
in vec3 vNormal;
in float vMat;
in float vBaseY;
in float vAO;

out vec4 FragColor;

uniform vec3  uCamPos;
uniform int   uNumLights;
uniform vec3  uLightPos[16];
uniform vec3  uLightColor[16];
uniform float uLightIntensity[16];
uniform vec3  uFogColor;
uniform float uFogDensity;
uniform float uTime;
uniform float uAlpha;
uniform float uExposure;

// ---------------------------------------------------------------- noise ----
float hash11(float p)
{
    p = fract(p * 0.1031);
    p *= p + 33.33;
    p *= p + p;
    return fract(p);
}

float hash21(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

float vnoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p)
{
    float s = 0.0;
    float a = 0.5;
    for (int i = 0; i < 5; ++i) {
        s += a * vnoise(p);
        p = p * 2.03 + 17.7;
        a *= 0.5;
    }
    return s;
}

// ------------------------------------------------------------ materials ----
struct Surface {
    vec3  albedo;
    float gloss;        // Blinn-Phong exponent
    float specStrength;
    vec3  emissive;
};

Surface wallSurface(vec3 P, vec3 N)
{
    Surface s;
    float y = P.y - vBaseY;
    vec2 uv = (abs(N.x) > 0.5) ? vec2(P.z, y) : vec2(P.x, y);

    // aged mustard wallpaper
    vec3 col = vec3(0.640, 0.565, 0.315);
    col *= 0.978 + 0.022 * sin(uv.x * 47.0);          // very faint wall paper print

    // large damp stains
    float n = fbm(uv * vec2(0.78, 0.50) + 3.1);
    col = mix(col, col * vec3(0.50, 0.455, 0.330), smoothstep(0.40, 0.80, n) * 0.95);
    float n2 = fbm(uv * 2.6 + 21.0);
    col *= 0.89 + 0.20 * n2;                          // grime

    // water damage creeping up from the carpet
    float damp = smoothstep(1.15, 0.05, y) * smoothstep(0.30, 0.78, fbm(uv * 1.35 + 7.7));
    col = mix(col, col * vec3(0.42, 0.40, 0.31), damp * 0.85);

    // peeling corner / scuffs near the floor
    float peel = smoothstep(0.55, 0.90, fbm(uv * 3.1 + 31.0)) * smoothstep(0.9, 0.0, y);
    col = mix(col, vec3(0.46, 0.41, 0.30), peel * 0.5);

    // dark wooden base board
    float bb = smoothstep(0.155, 0.135, y);
    col = mix(col, vec3(0.105, 0.076, 0.052), bb);
    col = mix(col, vec3(0.26, 0.20, 0.14), 0.55 * smoothstep(0.012, 0.0, abs(y - 0.152)));

    s.albedo = col;
    s.gloss = 18.0;
    s.specStrength = 0.05;
    s.emissive = vec3(0.0);
    return s;
}

Surface floorSurface(vec3 P)
{
    Surface s;
    vec2 uv = P.xz;

    // flattened, dirty office carpet
    vec3 col = vec3(0.205, 0.168, 0.092);
    float fiber = vnoise(uv * 95.0) * 0.5 + vnoise(uv * 23.0) * 0.5;
    col *= 0.76 + 0.36 * fiber;

    float stain = fbm(uv * 0.72 + 11.0);
    col = mix(col, col * vec3(0.55, 0.50, 0.38), smoothstep(0.44, 0.80, stain) * 0.85);

    // faint carpet tile seams every 6.4 m
    vec2 g = abs(fract(uv / 6.4) - 0.5);
    float seam = smoothstep(0.495, 0.5, max(g.x, g.y));
    col *= 1.0 - 0.14 * seam;

    // damp patches: soft-edged, glossy, generated from the world position
    float wet = smoothstep(0.585, 0.735, fbm(uv * 0.40 + 37.0));
    col = mix(col, col * vec3(0.30, 0.31, 0.31), wet * 0.92);
    col *= 1.0 - 0.35 * wet * smoothstep(0.9, 0.2, vnoise(uv * 4.0));   // wet mottling

    s.albedo = col;
    s.gloss = mix(12.0, 150.0, wet);
    s.specStrength = mix(0.04, 0.9, wet);
    s.emissive = vec3(0.0);
    return s;
}

Surface ceilingSurface(vec3 P)
{
    Surface s;
    vec2 uv = P.xz;
    vec2 tile = floor(uv / 0.61);
    vec2 f = fract(uv / 0.61);

    // acoustic tiles: slightly different shade per tile, pitted surface
    float shade = 0.80 + 0.16 * hash21(tile);
    vec3 col = vec3(0.640, 0.618, 0.535) * shade;
    col *= 0.92 + 0.14 * vnoise(uv * 130.0);

    // tile gaps (metal grid)
    float gx = smoothstep(0.0, 0.028, f.x) * smoothstep(1.0, 0.972, f.x);
    float gy = smoothstep(0.0, 0.028, f.y) * smoothstep(1.0, 0.972, f.y);
    float grid = 1.0 - gx * gy;
    col = mix(col, vec3(0.40, 0.38, 0.32), grid * 0.85);

    // water stains spreading from above
    float st = fbm(uv * 0.55 + 4.4);
    col = mix(col, col * vec3(0.55, 0.50, 0.40), smoothstep(0.50, 0.86, st) * 0.9);
    float ring = smoothstep(0.03, 0.0, abs(st - 0.54));
    col *= 1.0 - 0.25 * ring;

    s.albedo = col;
    s.gloss = 22.0;
    s.specStrength = 0.03;
    s.emissive = vec3(0.0);
    return s;
}

Surface lampSurface(vec3 P, vec3 N)
{
    Surface s;
    // a dying fluorescent tube: slight uneven brightness along the panel
    float x = abs(N.x) > 0.5 ? P.z : P.x;
    float bands = 0.86 + 0.14 * sin(x * 9.0 + uTime * 0.7);
    float grit = 0.94 + 0.06 * vnoise(P.xz * 30.0);
    s.albedo = vec3(1.0);
    s.emissive = vec3(1.00, 0.965, 0.84) * (2.35 * bands * grit);
    s.gloss = 64.0;
    s.specStrength = 0.0;
    return s;
}

Surface doorSurface(vec3 P, vec3 N)
{
    Surface s;
    float y = P.y - vBaseY;
    vec2 uv = (abs(N.x) > 0.5) ? vec2(P.z, y) : vec2(P.x, y);

    vec3 col = vec3(0.205, 0.150, 0.104);
    col *= 0.88 + 0.20 * fbm(vec2(uv.x * 9.0, uv.y * 1.3) + 5.0);   // wood grain

    // recessed panels
    vec2 q = vec2(uv.x, uv.y);
    float panelA = step(0.14, q.y) * step(q.y, 0.86) * step(0.16, fract(q.y * 2.0 + 0.5));
    col *= 0.86 + 0.14 * panelA;

    // tarnished metal handle
    float handle = smoothstep(0.055, 0.028, length(vec2(uv.x - 0.42, uv.y - 1.02)));
    col = mix(col, vec3(0.55, 0.50, 0.40), handle * 0.9);
    s.albedo = col;
    s.gloss = 26.0;
    s.specStrength = 0.14;
    s.emissive = vec3(0.0);
    return s;
}

Surface metalSurface(vec3 P)
{
    Surface s;
    float brush = vnoise(vec2(P.y * 220.0, P.x * 3.0 + P.z * 3.0));
    vec3 col = vec3(0.235, 0.245, 0.235) * (0.85 + 0.25 * brush);
    // rust / dirt
    float rust = smoothstep(0.55, 0.85, fbm(P.xz * 1.7 + P.y * 0.9 + 2.0));
    col = mix(col, vec3(0.28, 0.20, 0.13), rust * 0.8);
    s.albedo = col;
    s.gloss = 42.0;
    s.specStrength = 0.35;
    s.emissive = vec3(0.0);
    return s;
}

Surface cardboardSurface(vec3 P)
{
    Surface s;
    vec3 col = vec3(0.375, 0.285, 0.170);
    col *= 0.90 + 0.18 * vnoise(P.xz * 40.0 + P.y * 40.0);
    float tape = smoothstep(0.06, 0.0, abs(fract(P.x * 1.6) - 0.5) - 0.42);
    col = mix(col, vec3(0.36, 0.30, 0.22), tape * 0.4);
    s.albedo = col;
    s.gloss = 8.0;
    s.specStrength = 0.03;
    s.emissive = vec3(0.0);
    return s;
}

Surface wetSurface(vec3 P)
{
    Surface s;
    vec2 uv = P.xz;
    vec3 col = vec3(0.085, 0.082, 0.070);
    float ripple = fbm(uv * 2.4 + uTime * 0.03);
    col *= 0.70 + 0.55 * ripple;
    // dark wet rim
    float rim = smoothstep(0.0, 0.22, ripple);
    col *= 0.55 + 0.65 * rim;
    s.albedo = col;
    s.gloss = 130.0;
    s.specStrength = 0.85;
    s.emissive = vec3(0.0);
    return s;
}

Surface paperSurface(vec3 P)
{
    Surface s;
    vec3 col = vec3(0.560, 0.545, 0.470);
    col *= 0.88 + 0.18 * vnoise(P.xz * 60.0);
    // a few printed lines so it reads as a form / log sheet
    float lines = step(0.75, fract(P.x * 9.0)) * step(0.18, fract(P.z * 9.0));
    col *= 1.0 - 0.35 * lines * step(0.5, fract(P.x * 2.0 + P.z));
    s.albedo = col;
    s.gloss = 6.0;
    s.specStrength = 0.02;
    s.emissive = vec3(0.0);
    return s;
}

Surface exitSurface(vec3 P)
{
    Surface s;
    s.albedo = vec3(0.02, 0.10, 0.05);
    s.emissive = vec3(0.22, 1.0, 0.38) * 2.6;
    s.gloss = 40.0;
    s.specStrength = 0.0;
    return s;
}

Surface figureSurface(vec3 P)
{
    Surface s;
    float n = fbm(P.xz * 6.0 + P.y);
    s.albedo = vec3(0.030, 0.032, 0.036) * (0.7 + 0.5 * n);
    s.gloss = 4.0;
    s.specStrength = 0.0;
    s.emissive = vec3(0.0);
    return s;
}

// ------------------------------------------------------------------ main ---
void main()
{
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCamPos - vWorld);

    int mat = int(vMat + 0.5);
    Surface surf;
    if (mat == 1)       surf = wallSurface(vWorld, N);
    else if (mat == 2)  surf = floorSurface(vWorld);
    else if (mat == 3)  surf = ceilingSurface(vWorld);
    else if (mat == 4)  surf = lampSurface(vWorld, N);
    else if (mat == 5)  surf = doorSurface(vWorld, N);
    else if (mat == 6)  surf = metalSurface(vWorld);
    else if (mat == 7)  surf = exitSurface(vWorld);
    else if (mat == 8)  surf = paperSurface(vWorld);
    else if (mat == 9)  surf = wetSurface(vWorld);
    else if (mat == 10) surf = cardboardSurface(vWorld);
    else                surf = figureSurface(vWorld);

    vec3 albedo = surf.albedo;
    float ao = clamp(vAO, 0.0, 1.0);

    // ambient: a very dim warm bounce, darker towards the floor
    float upness = 0.5 + 0.5 * N.y;
    vec3 ambient = albedo * mix(vec3(0.042, 0.040, 0.032), vec3(0.082, 0.078, 0.063), upness) * ao;

    vec3 color = ambient;
    vec3 specSum = vec3(0.0);

    for (int i = 0; i < 16; ++i) {
        if (i >= uNumLights) break;
        vec3 Lv = uLightPos[i] - vWorld;
        float dist = length(Lv);
        vec3 L = Lv / max(dist, 1e-4);
        float att = 1.0 / (1.0 + 0.22 * dist + 0.078 * dist * dist);
        float ndl = max(dot(N, L), 0.0);
        vec3 lc = uLightColor[i] * uLightIntensity[i];
        color += albedo * lc * ndl * att * ao;
        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0), surf.gloss);
        specSum += lc * spec * att * surf.specStrength;
    }

    color += specSum;
    color += surf.emissive;

    // exponential-squared distance fog with a bit of light-scattering glow
    float distCam = length(vWorld - uCamPos);
    float fogAmt = 1.0 - exp(-pow(distCam * uFogDensity, 2.0));
    vec3 fogCol = uFogColor;
    for (int i = 0; i < 16; ++i) {
        if (i >= uNumLights) break;
        float d = length(uLightPos[i] - vWorld);
        fogCol += uLightColor[i] * uLightIntensity[i] * 0.020 / (1.0 + 0.10 * d + 0.05 * d * d);
    }
    color = mix(color, fogCol, clamp(fogAmt, 0.0, 0.96));

    // film grain so flat gradients do not band
    float grain = hash21(gl_FragCoord.xy + fract(uTime) * 91.7) - 0.5;
    color += grain * 0.012;

    // exposure + simple filmic curve + gamma
    color *= uExposure;
    color = color / (color + vec3(0.85));
    color = pow(max(color, 0.0), vec3(1.0 / 2.2));

    // keep a slight warm bias, as if the light itself has aged
    color *= vec3(1.03, 1.00, 0.94);

    FragColor = vec4(color, uAlpha);
}
