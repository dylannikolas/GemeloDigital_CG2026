#pragma once

inline const char* SHADOW_VERTEX_SHADER = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 3) in vec4 aJointWeights; // x=legR, y=legL, z=armR, w=armL
layout (location = 4) in vec2 aHeadKnee;     // x=head, y=knee
layout (location = 5) in vec4 aBoneIndex;
layout (location = 6) in vec4 aBoneWeight;
uniform bool uUseScanRig;
uniform mat4 uBones[23];

uniform mat4 lightSpaceMatrix;
uniform mat4 model;
uniform bool uAnimateAvatar;
uniform bool uMeshFacesX;
uniform float uWalkPhase;
uniform float uWalkAmp;
uniform float uTimeSec;

uniform int uViseme;
uniform float uVisemeWeight;

mat4 skinMatrix() {
    return aBoneWeight.x * uBones[int(aBoneIndex.x)] + aBoneWeight.y * uBones[int(aBoneIndex.y)]
         + aBoneWeight.z * uBones[int(aBoneIndex.z)] + aBoneWeight.w * uBones[int(aBoneIndex.w)];
}

vec3 deformLips(vec3 p) {
    if (uViseme == 0 || uVisemeWeight <= 0.0) return p;
    float lateral = uMeshFacesX ? -p.z : p.x;
    float front = uMeshFacesX ? p.x : p.z;
    float y = p.y - 1.52;
    float influence = (1.0 - smoothstep(0.025, 0.068, abs(lateral)))
                    * (1.0 - smoothstep(0.014, 0.050, abs(y)))
                    * smoothstep(0.018, 0.074, front) * uVisemeWeight;
    float opening = uViseme == 1 ? 0.85 : uViseme == 3 ? 0.23 : uViseme == 5 ? 0.26 : uViseme == 7 ? -0.4 : 0.48;
    float spread = uViseme == 4 || uViseme == 5 ? -0.4 : uViseme == 7 ? 0.02 : 0.24;
    float protrusion = uViseme == 4 || uViseme == 5 || uViseme == 6 ? 0.009 : 0.0;
    p.y += y * opening * influence;
    if (uMeshFacesX) {
        p.z += p.z * spread * influence;
        p.x += protrusion * influence;
    } else {
        p.x += p.x * spread * influence;
        p.z += protrusion * influence;
    }
    return p;
}

vec3 rotPivotX(vec3 p, vec3 pivot, float a) {
    vec3 d = p - pivot;
    float c = cos(a), s = sin(a);
    return pivot + vec3(d.x, d.y * c - d.z * s, d.y * s + d.z * c);
}

vec3 rotPivotZ(vec3 p, vec3 pivot, float a) {
    vec3 d = p - pivot;
    float c = cos(a), s = sin(a);
    return pivot + vec3(d.x * c - d.y * s, d.x * s + d.y * c, d.z);
}

vec3 rotPivotY(vec3 p, vec3 pivot, float a) {
    vec3 d = p - pivot;
    float c = cos(a), s = sin(a);
    return pivot + vec3(d.x * c + d.z * s, d.y, -d.x * s + d.z * c);
}

void main() {
    vec3 localPos = aPos;
    if (uUseScanRig) {
        localPos = (skinMatrix() * vec4(deformLips(localPos), 1.0)).xyz;
    } else if (uAnimateAvatar) {
        float vy = aPos.y;
        float lat = uMeshFacesX ? (-aPos.z) : aPos.x; // <0 derecha, >0 izquierda
        float absLat = abs(lat);

        // Pesos suaves con smoothstep para evitar quiebres en axilas, entrepierna, codos, rodillas y cuello
        float armY     = smoothstep(0.66, 0.80, vy) * (1.0 - smoothstep(1.36, 1.48, vy));
        float wArmR    = armY * (1.0 - smoothstep(-0.26, -0.17, lat));
        float wArmL    = armY * smoothstep(0.17, 0.26, lat);
        float armAlong = max(0.0, (absLat - 0.18) * 0.75 + (1.36 - vy) * 0.65);
        float wElbow   = smoothstep(0.24, 0.38, armAlong);

        float legLatGate = 1.0 - smoothstep(0.30, 0.38, absLat);
        float legBand    = (1.0 - smoothstep(0.60, 0.84, vy)) * legLatGate * (1.0 - max(wArmR, wArmL));
        float wLegR      = legBand * (1.0 - smoothstep(-0.055, 0.055, lat));
        float wLegL      = legBand * smoothstep(-0.055, 0.055, lat);
        float wKnee      = 1.0 - smoothstep(0.34, 0.52, vy);

        float wTorso = smoothstep(0.82, 1.34, vy);
        float wNeck  = smoothstep(1.40, 1.54, vy);
        float wChest = smoothstep(0.95, 1.24, vy) * (1.0 - smoothstep(1.36, 1.48, vy));

        // Cinematica organica de 2 segmentos (cadera+rodilla desfasada, hombro+codo en contrafase)
        float strideSin = sin(uWalkPhase);
        float hipSwing  = strideSin * 0.30 * uWalkAmp;
        float armSwing  = strideSin * 0.24 * uWalkAmp;
        float kneeR     = pow(max(0.0,  cos(uWalkPhase + 0.35)), 1.3) * 0.50 * uWalkAmp;
        float kneeL     = pow(max(0.0, -cos(uWalkPhase + 0.35)), 1.3) * 0.50 * uWalkAmp;
        float elbowR    = (0.10 + 0.24 * max(0.0, -sin(uWalkPhase - 0.25))) * uWalkAmp;
        float elbowL    = (0.10 + 0.24 * max(0.0,  sin(uWalkPhase - 0.25))) * uWalkAmp;

        // Contrarrotacion de torso/hombros + estabilizacion de cabeza + respiracion sutil en reposo
        float idleWeight = 1.0 - smoothstep(0.0, 0.60, uWalkAmp);
        float breath     = sin(uTimeSec * 2.1);
        float torsoYaw   = -strideSin * 0.075 * uWalkAmp;
        float headYaw    = -torsoYaw * 0.65 + sin(uWalkPhase * 0.5) * 0.03 * uWalkAmp
                         + sin(uTimeSec * 0.85) * 0.025 * idleWeight;

        if (uMeshFacesX) {
            // Frente en +X -> flexion en eje Z (+a = adelante +X, -a = atras -X)
            if (wLegR > 0.001) {
                localPos = rotPivotZ(localPos, vec3(0.0, 0.45,  0.11), -kneeR * wKnee * wLegR);
                localPos = rotPivotZ(localPos, vec3(0.0, 0.78,  0.11),  hipSwing * wLegR);
            }
            if (wLegL > 0.001) {
                localPos = rotPivotZ(localPos, vec3(0.0, 0.45, -0.11), -kneeL * wKnee * wLegL);
                localPos = rotPivotZ(localPos, vec3(0.0, 0.78, -0.11), -hipSwing * wLegL);
            }
            if (wArmR > 0.001) {
                localPos = rotPivotZ(localPos, vec3(0.0, 1.09,  0.34),  elbowR * wElbow * wArmR);
                localPos = rotPivotZ(localPos, vec3(0.0, 1.35,  0.20), -armSwing * wArmR);
            }
            if (wArmL > 0.001) {
                localPos = rotPivotZ(localPos, vec3(0.0, 1.09, -0.34),  elbowL * wElbow * wArmL);
                localPos = rotPivotZ(localPos, vec3(0.0, 1.35, -0.20),  armSwing * wArmL);
            }
            localPos.x += breath * 0.0045 * wChest * idleWeight;
        } else {
            // Frente en +Z -> flexion en eje X (-a = adelante +Z, +a = atras -Z)
            if (wLegR > 0.001) {
                localPos = rotPivotX(localPos, vec3(-0.11, 0.45, 0.0),  kneeR * wKnee * wLegR);
                localPos = rotPivotX(localPos, vec3(-0.11, 0.78, 0.0), -hipSwing * wLegR);
            }
            if (wLegL > 0.001) {
                localPos = rotPivotX(localPos, vec3( 0.11, 0.45, 0.0),  kneeL * wKnee * wLegL);
                localPos = rotPivotX(localPos, vec3( 0.11, 0.78, 0.0),  hipSwing * wLegL);
            }
            if (wArmR > 0.001) {
                localPos = rotPivotX(localPos, vec3(-0.34, 1.09, 0.0), -elbowR * wElbow * wArmR);
                localPos = rotPivotX(localPos, vec3(-0.20, 1.35, 0.0),  armSwing * wArmR);
            }
            if (wArmL > 0.001) {
                localPos = rotPivotX(localPos, vec3( 0.34, 1.09, 0.0), -elbowL * wElbow * wArmL);
                localPos = rotPivotX(localPos, vec3( 0.20, 1.35, 0.0), -armSwing * wArmL);
            }
            localPos.z += breath * 0.0045 * wChest * idleWeight;
        }

        if (wTorso > 0.001) {
            localPos = rotPivotY(localPos, vec3(0.0, 1.05, 0.0), torsoYaw * wTorso);
        }
        if (wNeck > 0.001) {
            localPos = rotPivotY(localPos, vec3(0.0, 1.48, 0.0), headYaw * wNeck);
        }

        // Rebote vertical suave al caminar + respiracion en reposo + proteccion contra hundimiento en Y = 0
        float walkBounce = abs(sin(uWalkPhase)) * 0.016 * uWalkAmp * smoothstep(0.08, 0.35, vy);
        float idleRise   = breath * 0.005 * smoothstep(0.92, 1.38, vy) * idleWeight;
        localPos.y += walkBounce + idleRise;
        localPos.y = max(localPos.y, 0.0);
    }
    gl_Position = lightSpaceMatrix * model * vec4(localPos, 1.0);
}
)";

inline const char* SHADOW_FRAGMENT_SHADER = R"(
#version 330 core
void main() {
    // Depth-only pass
}
)";

inline const char* MAIN_VERTEX_SHADER = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoord;
layout (location = 3) in vec4 aJointWeights; // x=legR, y=legL, z=armR, w=armL
layout (location = 4) in vec2 aHeadKnee;     // x=head, y=knee
layout (location = 5) in vec4 aBoneIndex;
layout (location = 6) in vec4 aBoneWeight;
uniform bool uUseScanRig;
uniform mat4 uBones[23];

out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoord;
out vec4 FragPosLightSpace;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform mat4 lightSpaceMatrix;
uniform vec2 uUVScale;

uniform bool uAnimateAvatar;
uniform bool uMeshFacesX;
uniform float uWalkPhase;
uniform float uWalkAmp;
uniform float uTimeSec;

uniform int uIsMouthPart;
uniform int uViseme;       // 0=Silencio, 1=A, 2=E, 3=I, 4=O, 5=U/M
uniform float uVisemeWeight;

mat4 skinMatrix() {
    return aBoneWeight.x * uBones[int(aBoneIndex.x)] + aBoneWeight.y * uBones[int(aBoneIndex.y)]
         + aBoneWeight.z * uBones[int(aBoneIndex.z)] + aBoneWeight.w * uBones[int(aBoneIndex.w)];
}

vec3 deformLips(vec3 p) {
    if (uViseme == 0 || uVisemeWeight <= 0.0) return p;
    float lateral = uMeshFacesX ? -p.z : p.x;
    float front = uMeshFacesX ? p.x : p.z;
    float y = p.y - 1.52;
    float influence = (1.0 - smoothstep(0.025, 0.068, abs(lateral)))
                    * (1.0 - smoothstep(0.014, 0.050, abs(y)))
                    * smoothstep(0.018, 0.074, front) * uVisemeWeight;
    float opening = uViseme == 1 ? 0.85 : uViseme == 3 ? 0.23 : uViseme == 5 ? 0.26 : uViseme == 7 ? -0.4 : 0.48;
    float spread = uViseme == 4 || uViseme == 5 ? -0.4 : uViseme == 7 ? 0.02 : 0.24;
    float protrusion = uViseme == 4 || uViseme == 5 || uViseme == 6 ? 0.009 : 0.0;
    p.y += y * opening * influence;
    if (uMeshFacesX) {
        p.z += p.z * spread * influence;
        p.x += protrusion * influence;
    } else {
        p.x += p.x * spread * influence;
        p.z += protrusion * influence;
    }
    return p;
}

vec3 rotPivotX(vec3 p, vec3 pivot, float a) {
    vec3 d = p - pivot;
    float c = cos(a), s = sin(a);
    return pivot + vec3(d.x, d.y * c - d.z * s, d.y * s + d.z * c);
}

vec3 rotVecX(vec3 v, float a) {
    float c = cos(a), s = sin(a);
    return vec3(v.x, v.y * c - v.z * s, v.y * s + v.z * c);
}

vec3 rotPivotZ(vec3 p, vec3 pivot, float a) {
    vec3 d = p - pivot;
    float c = cos(a), s = sin(a);
    return pivot + vec3(d.x * c - d.y * s, d.x * s + d.y * c, d.z);
}

vec3 rotVecZ(vec3 v, float a) {
    float c = cos(a), s = sin(a);
    return vec3(v.x * c - v.y * s, v.x * s + v.y * c, v.z);
}

vec3 rotPivotY(vec3 p, vec3 pivot, float a) {
    vec3 d = p - pivot;
    float c = cos(a), s = sin(a);
    return pivot + vec3(d.x * c + d.z * s, d.y, -d.x * s + d.z * c);
}

vec3 rotVecY(vec3 v, float a) {
    float c = cos(a), s = sin(a);
    return vec3(v.x * c + v.z * s, v.y, -v.x * s + v.z * c);
}

void main() {
    vec3 localPos = aPos;
    vec3 localNorm = aNormal;

    if (uUseScanRig) {
        mat4 skin = skinMatrix();
        localPos = (skin * vec4(deformLips(localPos), 1.0)).xyz;
        localNorm = normalize(mat3(skin) * localNorm);
    } else if (uAnimateAvatar) {
        float vy = aPos.y;
        float lat = uMeshFacesX ? (-aPos.z) : aPos.x; // <0 derecha, >0 izquierda
        float absLat = abs(lat);

        // Pesos suaves con smoothstep para hombros, codos, caderas, rodillas y cuello (sin cortes bruscos)
        float armY     = smoothstep(0.66, 0.80, vy) * (1.0 - smoothstep(1.36, 1.48, vy));
        float wArmR    = armY * (1.0 - smoothstep(-0.26, -0.17, lat));
        float wArmL    = armY * smoothstep(0.17, 0.26, lat);
        float armAlong = max(0.0, (absLat - 0.18) * 0.75 + (1.36 - vy) * 0.65);
        float wElbow   = smoothstep(0.24, 0.38, armAlong);

        float legLatGate = 1.0 - smoothstep(0.30, 0.38, absLat);
        float legBand    = (1.0 - smoothstep(0.60, 0.84, vy)) * legLatGate * (1.0 - max(wArmR, wArmL));
        float wLegR      = legBand * (1.0 - smoothstep(-0.055, 0.055, lat));
        float wLegL      = legBand * smoothstep(-0.055, 0.055, lat);
        float wKnee      = 1.0 - smoothstep(0.34, 0.52, vy);

        float wTorso = smoothstep(0.82, 1.34, vy);
        float wNeck  = smoothstep(1.40, 1.54, vy);
        float wChest = smoothstep(0.95, 1.24, vy) * (1.0 - smoothstep(1.36, 1.48, vy));

        // Articulacion organica de 2 segmentos:
        // - Piernas: cadera + flexion real de rodilla desfasada hacia atras en impulso/balanceo
        // - Brazos: hombro en contrafase con piernas + flexion suave de codo hacia adelante
        float strideSin = sin(uWalkPhase);
        float hipSwing  = strideSin * 0.30 * uWalkAmp;
        float armSwing  = strideSin * 0.24 * uWalkAmp;
        float kneeR     = pow(max(0.0,  cos(uWalkPhase + 0.35)), 1.3) * 0.50 * uWalkAmp;
        float kneeL     = pow(max(0.0, -cos(uWalkPhase + 0.35)), 1.3) * 0.50 * uWalkAmp;
        float elbowR    = (0.10 + 0.24 * max(0.0, -sin(uWalkPhase - 0.25))) * uWalkAmp;
        float elbowL    = (0.10 + 0.24 * max(0.0,  sin(uWalkPhase - 0.25))) * uWalkAmp;

        // Contrarrotacion de hombros/torso + estabilizacion de cabeza + respiracion sutil (idle)
        float idleWeight = 1.0 - smoothstep(0.0, 0.60, uWalkAmp);
        float breath     = sin(uTimeSec * 2.1);
        float torsoYaw   = -strideSin * 0.075 * uWalkAmp;
        float headYaw    = -torsoYaw * 0.65 + sin(uWalkPhase * 0.5) * 0.03 * uWalkAmp
                         + sin(uTimeSec * 0.85) * 0.025 * idleWeight;

        if (uMeshFacesX) {
            // Rostro mira a +X -> rotar piernas y brazos alrededor del eje Z (+a = adelante +X, -a = atras -X)
            if (wLegR > 0.001) {
                float ka = -kneeR * wKnee * wLegR;
                float ha =  hipSwing * wLegR;
                localPos  = rotPivotZ(localPos, vec3(0.0, 0.45,  0.11), ka);
                localNorm = rotVecZ(localNorm, ka);
                localPos  = rotPivotZ(localPos, vec3(0.0, 0.78,  0.11), ha);
                localNorm = rotVecZ(localNorm, ha);
            }
            if (wLegL > 0.001) {
                float ka = -kneeL * wKnee * wLegL;
                float ha = -hipSwing * wLegL;
                localPos  = rotPivotZ(localPos, vec3(0.0, 0.45, -0.11), ka);
                localNorm = rotVecZ(localNorm, ka);
                localPos  = rotPivotZ(localPos, vec3(0.0, 0.78, -0.11), ha);
                localNorm = rotVecZ(localNorm, ha);
            }
            if (wArmR > 0.001) {
                float ea =  elbowR * wElbow * wArmR;
                float aa = -armSwing * wArmR;
                localPos  = rotPivotZ(localPos, vec3(0.0, 1.09,  0.34), ea);
                localNorm = rotVecZ(localNorm, ea);
                localPos  = rotPivotZ(localPos, vec3(0.0, 1.35,  0.20), aa);
                localNorm = rotVecZ(localNorm, aa);
            }
            if (wArmL > 0.001) {
                float ea =  elbowL * wElbow * wArmL;
                float aa =  armSwing * wArmL;
                localPos  = rotPivotZ(localPos, vec3(0.0, 1.09, -0.34), ea);
                localNorm = rotVecZ(localNorm, ea);
                localPos  = rotPivotZ(localPos, vec3(0.0, 1.35, -0.20), aa);
                localNorm = rotVecZ(localNorm, aa);
            }
            localPos.x += breath * 0.0045 * wChest * idleWeight;
        } else {
            // Rostro mira a +Z -> rotar piernas y brazos alrededor del eje X (-a = adelante +Z, +a = atras -Z)
            if (wLegR > 0.001) {
                float ka =  kneeR * wKnee * wLegR;
                float ha = -hipSwing * wLegR;
                localPos  = rotPivotX(localPos, vec3(-0.11, 0.45, 0.0), ka);
                localNorm = rotVecX(localNorm, ka);
                localPos  = rotPivotX(localPos, vec3(-0.11, 0.78, 0.0), ha);
                localNorm = rotVecX(localNorm, ha);
            }
            if (wLegL > 0.001) {
                float ka =  kneeL * wKnee * wLegL;
                float ha =  hipSwing * wLegL;
                localPos  = rotPivotX(localPos, vec3( 0.11, 0.45, 0.0), ka);
                localNorm = rotVecX(localNorm, ka);
                localPos  = rotPivotX(localPos, vec3( 0.11, 0.78, 0.0), ha);
                localNorm = rotVecX(localNorm, ha);
            }
            if (wArmR > 0.001) {
                float ea = -elbowR * wElbow * wArmR;
                float aa =  armSwing * wArmR;
                localPos  = rotPivotX(localPos, vec3(-0.34, 1.09, 0.0), ea);
                localNorm = rotVecX(localNorm, ea);
                localPos  = rotPivotX(localPos, vec3(-0.20, 1.35, 0.0), aa);
                localNorm = rotVecX(localNorm, aa);
            }
            if (wArmL > 0.001) {
                float ea = -elbowL * wElbow * wArmL;
                float aa = -armSwing * wArmL;
                localPos  = rotPivotX(localPos, vec3( 0.34, 1.09, 0.0), ea);
                localNorm = rotVecX(localNorm, ea);
                localPos  = rotPivotX(localPos, vec3( 0.20, 1.35, 0.0), aa);
                localNorm = rotVecX(localNorm, aa);
            }
            localPos.z += breath * 0.0045 * wChest * idleWeight;
        }

        // Contrarrotacion suave de torso/hombros y giro estabilizado de cabeza
        if (wTorso > 0.001) {
            float ty = torsoYaw * wTorso;
            localPos  = rotPivotY(localPos, vec3(0.0, 1.05, 0.0), ty);
            localNorm = rotVecY(localNorm, ty);
        }
        if (wNeck > 0.001) {
            float hy = headYaw * wNeck;
            localPos  = rotPivotY(localPos, vec3(0.0, 1.48, 0.0), hy);
            localNorm = rotVecY(localNorm, hy);
        }
        localNorm = normalize(localNorm);

        // Leve rebote vertical al caminar + respiracion sutil en reposo + pies apoyados cerca de Y = 0
        float walkBounce = abs(sin(uWalkPhase)) * 0.016 * uWalkAmp * smoothstep(0.08, 0.35, vy);
        float idleRise   = breath * 0.005 * smoothstep(0.92, 1.38, vy) * idleWeight;
        localPos.y += walkBounce + idleRise;
        localPos.y = max(localPos.y, 0.0);
    }

    if (uIsMouthPart == 1 && uViseme > 0) {
        float w = uVisemeWeight;
        if (uViseme == 1) {
            localPos.y *= (1.0 + 1.4 * w);
            localPos.x *= (1.0 + 0.15 * w);
        } else if (uViseme == 2) {
            localPos.y *= (1.0 + 0.7 * w);
            localPos.x *= (1.0 + 0.45 * w);
        } else if (uViseme == 3) {
            localPos.y *= (1.0 + 0.35 * w);
            localPos.x *= (1.0 + 0.65 * w);
        } else if (uViseme == 4) {
            localPos.y *= (1.0 + 1.0 * w);
            localPos.x *= (1.0 - 0.35 * w);
            localPos.z += 0.02 * w;
        } else if (uViseme == 5) {
            localPos.y *= (1.0 + 0.25 * w);
            localPos.x *= (1.0 - 0.45 * w);
            localPos.z += 0.03 * w;
        } else if (uViseme == 6) {
            localPos.y *= (1.0 + 0.48 * w);
            localPos.x *= (1.0 + 0.23 * w);
            localPos.z += 0.16 * w;
        } else if (uViseme == 7) {
            localPos.y *= (1.0 - 0.55 * w);
            localPos.x *= (1.0 + 0.08 * w);
        }
    }

    vec4 worldPos = model * vec4(localPos, 1.0);
    FragPos = vec3(worldPos);
    Normal = mat3(transpose(inverse(model))) * localNorm;
    TexCoord = aTexCoord * uUVScale;
    FragPosLightSpace = lightSpaceMatrix * worldPos;
    gl_Position = projection * view * worldPos;
}
)";

inline const char* MAIN_FRAGMENT_SHADER = R"(
#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoord;
in vec4 FragPosLightSpace;

uniform vec3 objectColor;
uniform vec3 viewPos;
uniform int useTexture;
uniform sampler2D diffuseTex;
uniform sampler2D shadowMap;
uniform int uMaterialType; // 0=concreto/pared, 1=piso ceramico, 2=madera, 3=vidrio/metal, 4=avatar, 5=luminaria emisiva
uniform float uAlpha;

uniform bool blackoutMode;
uniform bool emergencyLightsOn;
uniform float timeSec;
uniform float smokeDensity;
uniform float shininess;
uniform float specularStrength;

uniform vec3 dirLightDir;
uniform vec3 dirLightColor;

struct PointLight {
    vec3 position;
    vec3 color;
    float constant;
    float linear;
    float quadratic;
    bool active;
};
uniform PointLight pointLights[10];

struct SpotLight {
    vec3 position;
    vec3 direction;
    float cutOff;
    float outerCutOff;
    vec3 color;
    bool active;
};
uniform SpotLight spotLight;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float noise2D(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

float calcShadowPCF(vec4 fragPosLight, vec3 norm, vec3 lightDir) {
    vec3 projCoords = fragPosLight.xyz / fragPosLight.w;
    projCoords = projCoords * 0.5 + 0.5;
    if (projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 ||
        projCoords.y < 0.0 || projCoords.y > 1.0) {
        return 0.0;
    }

    float bias = max(0.0045 * (1.0 - max(dot(norm, lightDir), 0.0)), 0.0020);
    float shadow = 0.0;
    vec2 texelSize = 1.0 / vec2(textureSize(shadowMap, 0));
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float pcfDepth = texture(shadowMap, projCoords.xy + vec2(x, y) * texelSize).r;
            shadow += (projCoords.z - bias > pcfDepth) ? 1.0 : 0.0;
        }
    }
    return shadow / 9.0;
}

vec3 calcBlinnPhong(vec3 lightDir, vec3 lightColor, vec3 norm, vec3 viewDir,
                    vec3 baseColor, float specStr, float shin) {
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 halfwayDir = normalize(lightDir + viewDir);
    float spec = pow(max(dot(norm, halfwayDir), 0.0), shin);
    vec3 diffuse = diff * lightColor * baseColor;
    vec3 specular = specStr * spec * lightColor;
    return diffuse + specular;
}

vec3 acesToneMap(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec3 norm = normalize(Normal);
    vec3 viewDir = normalize(viewPos - FragPos);

    vec3 baseColor = objectColor;
    if (useTexture == 1) {
        baseColor = texture(diffuseTex, TexCoord).rgb * objectColor;
    }

    float matSpec = specularStrength;
    float matShin = shininess;

    // 5 = Luminaria blanca emisiva de techo
    if (uMaterialType == 5) {
        vec3 emColor = blackoutMode ? (emergencyLightsOn ? vec3(0.45, 0.08, 0.06) : vec3(0.04))
                                    : (baseColor * 1.45);
        vec3 mapped = acesToneMap(emColor);
        mapped = pow(max(mapped, vec3(0.0)), vec3(1.0 / 2.2));
        FragColor = vec4(mapped, 1.0);
        return;
    }

    // Materiales procedurales realistas cuando no hay textura fotografica
    if (useTexture == 0) {
        if (uMaterialType == 1 && abs(norm.y) > 0.7) {
            // 1 = Piso ceramico/terrazo: grilla de losetas 0.50 m SOLO en superficies horizontales
            vec2 tileCoord = FragPos.xz / 0.50;
            vec2 tileId = floor(tileCoord);
            vec2 tileUV = fract(tileCoord);
            vec2 dEdge = min(tileUV, 1.0 - tileUV);
            float grout = smoothstep(0.012, 0.028, min(dEdge.x, dEdge.y));
            float tileTone = 0.96 + 0.06 * hash21(tileId);
            float micro = 0.98 + 0.04 * noise2D(FragPos.xz * 8.0);
            baseColor = mix(baseColor * 0.74, baseColor * tileTone * micro, grout);
            matSpec = 0.06;
            matShin = 20.0;
        } else if (uMaterialType == 0 || uMaterialType == 1) {
            // 0 = Concreto/pared (y caras verticales): micro-ruido sutil liso + AO vertical suave
            vec2 wallUV = (abs(norm.x) > 0.5) ? FragPos.zy : FragPos.xy;
            float stucco = noise2D(wallUV * 14.0) * 0.65 + noise2D(wallUV * 38.0) * 0.35;
            baseColor *= (0.96 + 0.06 * stucco);
            if (abs(norm.y) < 0.7) {
                float localH = mod(max(FragPos.y, 0.0), 3.2);
                float floorAO = mix(0.84, 1.0, smoothstep(0.0, 0.35, localH));
                float ceilAO  = mix(0.93, 1.0, smoothstep(0.0, 0.22, 3.2 - localH));
                baseColor *= floorAO * ceilAO;
            }
            matSpec = 0.06;
            matShin = 16.0;
        } else if (uMaterialType == 2) {
            // 2 = Madera: vetas alargadas con seno/ruido
            vec2 woodUV = (abs(norm.y) > 0.5) ? FragPos.xz
                        : ((abs(norm.x) > 0.5) ? FragPos.zy : FragPos.xy);
            float n1 = noise2D(woodUV * vec2(2.5, 11.0));
            float n2 = noise2D(woodUV * vec2(6.0, 26.0));
            float grain = 0.5 + 0.5 * sin(woodUV.y * 26.0 + n1 * 5.2);
            float fine  = 0.5 + 0.5 * sin(woodUV.y * 72.0 + n2 * 3.0);
            baseColor *= mix(0.82, 1.08, mix(grain, fine, 0.30));
            matSpec = 0.14;
            matShin = 24.0;
        } else if (uMaterialType == 3) {
            // 3 = Vidrio / Metal: tono azulado + reflejo especular marcado
            float fresnel = pow(1.0 - max(dot(norm, viewDir), 0.0), 3.0);
            baseColor = mix(baseColor, vec3(0.62, 0.78, 0.92), 0.18 + 0.26 * fresnel);
            matSpec = 0.72;
            matShin = 96.0;
        } else if (uMaterialType == 4) {
            // 4 = Avatar mate (sin brillo plastico)
            matSpec = 0.03;
            matShin = 8.0;
        }
    } else {
        // Superficies texturizadas: acabado arquitectonico limpio (paredes/piso 0.06, avatar 0.03)
        if (uMaterialType == 0 || uMaterialType == 1) {
            matSpec = 0.06;
            matShin = 16.0;
        } else if (uMaterialType == 4) {
            matSpec = 0.03;
            matShin = 8.0;
        }
    }

    // Convertir albedo sRGB -> espacio lineal antes de iluminar (para ACES + Gamma correcto)
    vec3 albedoLinear = pow(max(baseColor, vec3(0.0)), vec3(2.2));

    // Iluminacion hemisferica ambiental suave y uniforme (evita sombras negras duras en pasillo techado)
    float hemiT = clamp(norm.y * 0.5 + 0.5, 0.0, 1.0);
    vec3 skyColor = vec3(0.82, 0.88, 0.96);
    vec3 groundBounce = vec3(0.46, 0.43, 0.39);
    vec3 hemiAmbient = mix(groundBounce, skyColor, hemiT);
    float ambStrength = blackoutMode ? 0.06 : 0.62;
    vec3 result = ambStrength * hemiAmbient * albedoLinear;

    // Luz direccional principal con Shadow Mapping + PCF 3x3 suave
    if (!blackoutMode) {
        vec3 dDir = normalize(-dirLightDir);
        float shadow = calcShadowPCF(FragPosLightSpace, norm, dDir);
        vec3 dirContrib = calcBlinnPhong(dDir, dirLightColor, norm, viewDir, albedoLinear, matSpec, matShin);
        result += (1.0 - shadow * 0.52) * dirContrib;
    }

    // Luces puntuales interiores (techo de pisos 3, 2 y caja de escalera)
    float pulse = 0.6 + 0.4 * sin(timeSec * 6.0);
    for (int i = 0; i < 10; i++) {
        if (!pointLights[i].active) continue;
        vec3 lVec = pointLights[i].position - FragPos;
        float dist = length(lVec);
        vec3 lDir = normalize(lVec);
        float atten = 1.0 / (pointLights[i].constant + pointLights[i].linear * dist + pointLights[i].quadratic * dist * dist);
        vec3 col = pointLights[i].color * 1.15;
        if (emergencyLightsOn && blackoutMode) {
            col *= pulse;
        }
        result += calcBlinnPhong(lDir, col, norm, viewDir, albedoLinear, matSpec, matShin) * atten;
    }

    // Linterna (solo activa si el usuario la activa manualmente o en modo apagon)
    if (spotLight.active) {
        vec3 lVec = spotLight.position - FragPos;
        float dist = length(lVec);
        vec3 lDir = normalize(lVec);
        float theta = dot(lDir, normalize(-spotLight.direction));
        float epsilon = spotLight.cutOff - spotLight.outerCutOff;
        float intensity = clamp((theta - spotLight.outerCutOff) / epsilon, 0.0, 1.0);
        float atten = 1.0 / (1.0 + 0.07 * dist + 0.017 * dist * dist);
        result += calcBlinnPhong(lDir, spotLight.color, norm, viewDir, albedoLinear, matSpec, matShin) * intensity * atten;
    }

    // Niebla / Humo volumetrico exponencial en espacio lineal
    if (smokeDensity > 0.001) {
        float dist = length(viewPos - FragPos);
        float fogFactor = exp(-pow(dist * smokeDensity, 2.0));
        fogFactor = clamp(fogFactor, 0.0, 1.0);
        vec3 smokeColor = vec3(0.045, 0.024, 0.018);
        result = mix(smokeColor, result, fogFactor);
    }

    // Post-procesado: Tone Mapping ACES + Correccion Gamma (1/2.2)
    result = acesToneMap(result);
    result = pow(max(result, vec3(0.0)), vec3(1.0 / 2.2));

    float outAlpha = (uAlpha > 0.001) ? uAlpha : 1.0;
    FragColor = vec4(result, outAlpha);
}
)";

inline const char* LINE_VERTEX_SHADER = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
uniform mat4 view;
uniform mat4 projection;
void main() {
    gl_Position = projection * view * vec4(aPos, 1.0);
}
)";

inline const char* LINE_FRAGMENT_SHADER = R"(
#version 330 core
out vec4 FragColor;
uniform vec3 lineColor;
void main() {
    FragColor = vec4(lineColor, 1.0);
}
)";
