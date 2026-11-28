#version 330 core
in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in float vAO;
in float vMatId;
in float vZoneId;

out vec4 FragColor;

const int MAX_LIGHTS = 20;

uniform vec3 uViewPos;
uniform float uTime;
uniform vec3 uFogColor;
uniform float uFogDensity;
uniform int uRenderMode; // 0=Final, 1=Lighting/Clay Only, 2=Normals & Fog Debug

uniform int uNumLights;
uniform vec3 uLightPos[MAX_LIGHTS];
uniform vec3 uLightColor[MAX_LIGHTS];
uniform float uLightIntensity[MAX_LIGHTS];
uniform vec3 uLightDir[MAX_LIGHTS];
uniform float uLightSpotBias[MAX_LIGHTS];

uniform int uFlashlightOn;
uniform vec3 uFlashPos;
uniform vec3 uFlashDir;

uniform sampler2D uTexWallpaper;
uniform sampler2D uTexCarpet;
uniform sampler2D uTexCeiling;
uniform sampler2D uTexTrim;
uniform sampler2D uTexDoor;
uniform sampler2D uTexWallpaperNormal;
uniform sampler2D uTexCarpetNormal;
uniform sampler2D uTexCeilingNormal;
uniform sampler2D uTexTallyDecal;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float valueNoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p) {
    float v = 0.0;
    float a = 0.5;
    for (int i = 0; i < 3; ++i) {
        v += a * valueNoise(p);
        p = p * 2.03 + vec2(17.1, 31.7);
        a *= 0.5;
    }
    return v;
}

// Screen-space cotangent frame for procedural tangent-space normal mapping (works on flat & sloped geometry)
vec3 perturbNormal(vec3 N, vec3 pos, vec2 uv, vec3 mapN, float strength) {
    vec3 dp1 = dFdx(pos);
    vec3 dp2 = dFdy(pos);
    vec2 duv1 = dFdx(uv);
    vec2 duv2 = dFdy(uv);

    vec3 dp2perp = cross(dp2, N);
    vec3 dp1perp = cross(N, dp1);
    vec3 T = dp2perp * duv1.x + dp1perp * duv2.x;
    vec3 B = dp2perp * duv1.y + dp1perp * duv2.y;
    float invmax = inversesqrt(max(dot(T, T), dot(B, B)) + 1e-8);
    mat3 TBN = mat3(T * invmax, B * invmax, N);

    vec3 tn = mapN * 2.0 - 1.0;
    tn.xy *= strength;
    return normalize(TBN * tn);
}

void main() {
    int mat = int(vMatId + 0.5);
    int zone = int(vZoneId + 0.5);

    // Charcoal tally-mark wall decal (mat == 7): alpha-tested/blended procedural markings
    if (mat == 7) {
        vec4 dec = texture(uTexTallyDecal, vUV);
        if (dec.a < 0.04) discard;
        float viewDist = length(uViewPos - vWorldPos);
        float fogFactor = clamp(1.0 - exp(-pow(viewDist * uFogDensity, 2.0)), 0.0, 0.96);
        vec3 col = mix(dec.rgb * vAO * 0.9, uFogColor, fogFactor);
        FragColor = vec4(col, dec.a * (1.0 - fogFactor * 0.85));
        return;
    }

    vec3 N = normalize(vNormal);
    vec3 V = normalize(uViewPos - vWorldPos);

    vec3 albedo = vec3(0.75);
    float roughness = 0.85;
    float specularStrength = 0.08;

    float worldNoise = fbm(vWorldPos.xz * 0.32 + vec2(vWorldPos.y * 0.45));
    float fineNoise = valueNoise(vWorldPos.xz * 2.4 + vWorldPos.y * 2.4);

    if (mat == 0) {
        vec4 tex = texture(uTexWallpaper, vUV);
        albedo = tex.rgb;
        vec3 mapN = texture(uTexWallpaperNormal, vUV).rgb;
        N = perturbNormal(N, vWorldPos, vUV, mapN, 0.55);

        float dampPatch = smoothstep(0.50, 0.82, fbm(vec2(vWorldPos.x + vWorldPos.z, vWorldPos.y * 1.4) * 0.45));
        float lowerDamp = smoothstep(0.45, 0.0, fract(vUV.y)) * 0.22;
        albedo *= mix(1.0, 0.72, dampPatch * 0.55 + lowerDamp);
        if (zone == 1) albedo *= vec3(0.84, 0.88, 0.78);
        else if (zone == 2) albedo *= vec3(0.86, 0.94, 0.96);
        else if (zone == 3) albedo *= vec3(0.82, 0.80, 0.72);
        roughness = mix(0.86, 0.52, dampPatch * 0.45);
        specularStrength = mix(0.06, 0.18, dampPatch);
    } else if (mat == 1) {
        vec4 tex = texture(uTexCarpet, vUV);
        albedo = tex.rgb;
        vec3 mapN = texture(uTexCarpetNormal, vUV).rgb;
        N = perturbNormal(N, vWorldPos, vUV, mapN, 0.65);

        float wetness = clamp(tex.a * 0.7 + smoothstep(0.56, 0.82, worldNoise) * 0.65, 0.0, 1.0);
        if (zone == 1) {
            wetness = clamp(wetness + 0.35, 0.0, 1.0);
            albedo *= vec3(0.76, 0.80, 0.70);
        } else if (zone == 2) {
            albedo *= vec3(0.80, 0.86, 0.88);
        }
        albedo *= mix(1.0, 0.64, wetness * 0.65);
        roughness = mix(0.90, 0.30, wetness);
        specularStrength = mix(0.06, 0.45, wetness);
    } else if (mat == 2) {
        vec4 tex = texture(uTexCeiling, vUV);
        albedo = tex.rgb;
        vec3 mapN = texture(uTexCeilingNormal, vUV).rgb;
        N = perturbNormal(N, vWorldPos, vUV, mapN, 0.70);

        float leak = smoothstep(0.62, 0.86, fbm(vWorldPos.xz * 0.38 + vec2(4.2, 9.1)));
        albedo = mix(albedo, albedo * vec3(0.72, 0.66, 0.52), leak * 0.65);
        if (zone == 2) albedo *= vec3(0.92, 0.97, 1.00);
        roughness = 0.88;
        specularStrength = 0.07;
    } else if (mat == 3) {
        vec4 tex = texture(uTexTrim, vUV);
        albedo = tex.rgb * mix(0.85, 1.08, fineNoise);
        roughness = 0.42;
        specularStrength = 0.38;
    } else if (mat == 4) {
        vec4 tex = texture(uTexDoor, vUV);
        albedo = tex.rgb;
        roughness = 0.55;
        specularStrength = 0.25;
    } else if (mat == 5) {
        vec2 rippleUV = vWorldPos.xz * 3.8;
        float r1 = sin(rippleUV.x * 2.1 + uTime * 0.55) * cos(rippleUV.y * 2.3 - uTime * 0.42);
        float r2 = valueNoise(vWorldPos.xz * 6.0 + vec2(uTime * 0.08)) - 0.5;
        N = normalize(vec3((r1 * 0.018 + r2 * 0.02), 1.0, (r1 * 0.015 - r2 * 0.02)));
        albedo = vec3(0.14, 0.16, 0.13);
        roughness = 0.08;
        specularStrength = 1.15;
    } else {
        albedo = vec3(0.015, 0.018, 0.02);
        roughness = 1.0;
        specularStrength = 0.0;
    }

    // Debug Render Mode 2: World-space Perturbed Normal Map Visualization
    if (uRenderMode == 2) {
        FragColor = vec4(N * 0.5 + 0.5, 1.0);
        return;
    }

    // Debug Render Mode 1: Untextured Clay / Lighting & AO Inspection Mode
    if (uRenderMode == 1) {
        albedo = (mat == 6) ? vec3(0.02) : vec3(0.72);
    }

    float shininess = mix(96.0, 8.0, clamp(roughness, 0.0, 1.0));

    vec3 ambientColor = vec3(0.038, 0.035, 0.024);
    if (zone == 1) ambientColor = vec3(0.022, 0.028, 0.021);
    else if (zone == 2) ambientColor = vec3(0.028, 0.038, 0.040);
    else if (zone == 3) ambientColor = vec3(0.015, 0.014, 0.011);

    vec3 lighting = ambientColor * albedo * vAO;

    for (int i = 0; i < uNumLights; ++i) {
        float inten = uLightIntensity[i];
        if (inten <= 0.001) continue;

        vec3 toLight = uLightPos[i] - vWorldPos;
        float dist = length(toLight);
        if (dist > 18.5) continue;

        vec3 L = toLight / max(dist, 0.0001);

        float atten = 1.0 / (1.0 + 0.16 * dist + 0.095 * dist * dist);
        float rangeFade = clamp(1.0 - pow(dist / 18.5, 4.0), 0.0, 1.0);
        atten *= rangeFade;

        vec3 lightToFrag = -L;
        float dirMatch = dot(normalize(uLightDir[i]), lightToFrag);
        float dirFactor = mix(1.0, smoothstep(-0.35, 0.85, dirMatch), uLightSpotBias[i]);

        float NdotL = dot(N, L);
        float diff = max(NdotL, 0.0);
        float softBounce = (mat == 2) ? max(0.0, 0.20 * (1.0 - abs(NdotL))) : 0.0;

        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0), shininess) * specularStrength * step(0.0, NdotL);

        if (mat == 5) {
            float fresnel = pow(1.0 - max(dot(N, V), 0.0), 3.0);
            spec *= (1.0 + 2.2 * fresnel);
        }

        vec3 contrib = (albedo * (diff + softBounce) + vec3(spec)) * uLightColor[i] * inten * atten * dirFactor;
        lighting += contrib * mix(0.45, 1.0, vAO);
    }

    if (uFlashlightOn != 0) {
        vec3 toFlash = uFlashPos - vWorldPos;
        float fDist = length(toFlash);
        if (fDist < 16.0) {
            vec3 L = toFlash / max(fDist, 0.0001);
            float theta = dot(-L, normalize(uFlashDir));
            float cone = smoothstep(0.82, 0.96, theta);
            float atten = 1.0 / (1.0 + 0.14 * fDist + 0.07 * fDist * fDist);
            float diff = max(dot(N, L), 0.0);
            vec3 H = normalize(L + V);
            float spec = pow(max(dot(N, H), 0.0), shininess) * specularStrength * step(0.0, diff);
            lighting += (albedo * diff + vec3(spec)) * vec3(1.0, 0.96, 0.86) * 0.95 * cone * atten * mix(0.55, 1.0, vAO);
        }
    }

    float viewDist = length(uViewPos - vWorldPos);
    float localDensity = uFogDensity * ((zone == 1) ? 1.18 : 1.0);
    float lowMist = (vWorldPos.y < -0.5) ? smoothstep(-0.3, -1.6, vWorldPos.y) * 0.14 : 0.0;
    float fogFactor = 1.0 - exp(-pow(viewDist * localDensity, 2.0));
    fogFactor = clamp(fogFactor + lowMist * clamp(viewDist / 12.0, 0.0, 1.0), 0.0, 0.97);

    vec3 finalColor = mix(lighting, uFogColor, fogFactor);
    FragColor = vec4(finalColor, 1.0);
}
