#pragma once

// Проход генерации карты теней (упаковка глубины в RGBA8 для совместимости со всеми GPU)
inline const char* DEPTH_VS = R"(
#version 330
in vec3 vertexPosition;
uniform mat4 matModel;
uniform mat4 lightVP;
out float depthVal;
void main() {
    vec4 pos = lightVP * matModel * vec4(vertexPosition, 1.0);
    gl_Position = pos;
    depthVal = (pos.z / pos.w) * 0.5 + 0.5;
}
)";

inline const char* DEPTH_FS = R"(
#version 330
in float depthVal;
out vec4 finalColor;
vec4 packDepth(float d) {
    const vec4 bitShift = vec4(1.0, 255.0, 65025.0, 16581375.0);
    const vec4 bitMask  = vec4(1.0/255.0, 1.0/255.0, 1.0/255.0, 0.0);
    vec4 comp = fract(d * bitShift);
    comp -= comp.yzww * bitMask;
    return comp;
}
void main() {
    finalColor = packDepth(clamp(depthVal, 0.0, 1.0));
}
)";

// Основной шейдер освещения: PCF-тени, Blinn-Phong, Rim-свет, точечные источники, туман
inline const char* LIGHT_VS = R"(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform mat4 lightVP;

out vec3 fragPos;
out vec2 fragTexCoord;
out vec3 fragNormal;
out vec4 fragPosLightSpace;

void main() {
    vec4 worldPos = matModel * vec4(vertexPosition, 1.0);
    fragPos = worldPos.xyz;
    fragTexCoord = vertexTexCoord;
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    fragPosLightSpace = lightVP * worldPos;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

inline const char* LIGHT_FS = R"(
#version 330
in vec3 fragPos;
in vec2 fragTexCoord;
in vec3 fragNormal;
in vec4 fragPosLightSpace;

uniform sampler2D texture0;
uniform sampler2D shadowMap;
uniform vec4 colDiffuse;

uniform vec3 viewPos;
uniform vec3 lightDir;
uniform vec3 lightColor;
uniform vec3 ambientColor;
uniform vec3 fogColor;
uniform float fogDensity;

uniform int pointCount;
uniform vec3 pointPos[4];
uniform vec3 pointColor[4];

out vec4 finalColor;

float unpackDepth(vec4 rgba) {
    const vec4 bitShift = vec4(1.0, 1.0/255.0, 1.0/65025.0, 1.0/16581375.0);
    return dot(rgba, bitShift);
}

float calcShadow(vec4 lightSpacePos, vec3 normal, vec3 lDir) {
    vec3 projCoords = lightSpacePos.xyz / lightSpacePos.w;
    projCoords = projCoords * 0.5 + 0.5;
    if (projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 ||
        projCoords.y < 0.0 || projCoords.y > 1.0) {
        return 0.0;
    }
    float bias = max(0.0028 * (1.0 - dot(normal, lDir)), 0.0007);
    float currentDepth = projCoords.z;
    float shadow = 0.0;
    vec2 texelSize = 1.0 / vec2(2048.0, 2048.0);
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float pcfDepth = unpackDepth(texture(shadowMap, projCoords.xy + vec2(x, y) * texelSize));
            shadow += (currentDepth - bias > pcfDepth) ? 1.0 : 0.0;
        }
    }
    return shadow / 9.0;
}

void main() {
    vec4 texel = texture(texture0, fragTexCoord) * colDiffuse;
    if (texel.a < 0.1) discard;

    vec3 N = normalize(fragNormal);
    vec3 V = normalize(viewPos - fragPos);
    vec3 L = normalize(lightDir);

    // Полусферический ambient (небо сверху, земля снизу)
    float hemi = N.y * 0.5 + 0.5;
    vec3 ambient = mix(ambientColor * 0.55, ambientColor * 1.15, hemi);

    // Направленный солнечный/лунный свет + Blinn-Phong блик
    float diff = max(dot(N, L), 0.0);
    vec3 H = normalize(L + V);
    float spec = pow(max(dot(N, H), 0.0), 32.0) * 0.28 * diff;

    float shadow = calcShadow(fragPosLightSpace, N, L);
    vec3 direct = (diff * lightColor + vec3(spec) * lightColor) * (1.0 - shadow * 0.78);

    // Легкий контурный rim-свет для объема моделей
    float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0) * 0.14;
    vec3 rimCol = lightColor * rim * hemi;

    // Динамические точечные источники (костры, магия)
    vec3 pointContrib = vec3(0.0);
    for (int i = 0; i < pointCount && i < 4; ++i) {
        vec3 toLight = pointPos[i] - fragPos;
        float dist = length(toLight);
        vec3 pL = toLight / max(dist, 0.001);
        float atten = 1.0 / (1.0 + 0.07 * dist + 0.018 * dist * dist);
        float pDiff = max(dot(N, pL), 0.0);
        pointContrib += pointColor[i] * pDiff * atten * 2.2;
    }

    vec3 color = texel.rgb * (ambient + direct + pointContrib) + rimCol;

    // Экспоненциальный туман
    float distToCam = length(viewPos - fragPos);
    float fogFactor = 1.0 - exp(-pow(distToCam * fogDensity, 2.0));
    color = mix(color, fogColor, clamp(fogFactor, 0.0, 1.0));

    // Легкая тональная коррекция (Reinhard)
    color = color / (color + vec3(0.85)) * 1.65;
    finalColor = vec4(color, texel.a);
}
)";
