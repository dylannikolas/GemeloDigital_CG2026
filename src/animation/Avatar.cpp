#include "Avatar.h"
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <algorithm>

void Avatar::init(const std::string& avatarName, const glm::vec3& startPos, const glm::vec3& shirtColor) {
    name = avatarName;
    position = startPos;
    skeleton.clear();

    const bool isMainAvatar = (avatarName == "Avatar_Dylan");

    glm::vec3 shirt = isMainAvatar ? glm::vec3(0.94f, 0.94f, 0.94f) : shirtColor;
    glm::vec3 skin{0.88f, 0.72f, 0.58f};
    glm::vec3 pants = isMainAvatar ? glm::vec3(0.72f, 0.67f, 0.58f) : glm::vec3(0.18f, 0.22f, 0.30f);
    glm::vec3 shoes = isMainAvatar ? glm::vec3(0.12f, 0.12f, 0.14f) : glm::vec3(0.12f, 0.12f, 0.12f);
    glm::vec3 lips{0.75f, 0.28f, 0.28f};

    auto addJoint = [&](const std::string& n, int parent, glm::vec3 off, glm::vec3 scl, glm::vec3 col, bool mouth = false) {
        Joint j;
        j.name = n; j.parentIndex = parent; j.localOffset = off; j.limbScale = scl; j.color = col; j.isMouth = mouth;
        skeleton.push_back(j);
        return (int)skeleton.size() - 1;
    };

    int pelvis = addJoint("00_Pelvis",      -1, {0.0f, 0.95f, 0.0f},  {0.34f, 0.16f, 0.22f}, pants);
    int spine1 = addJoint("01_Spine1",  pelvis, {0.0f, 0.18f, 0.0f},  {0.32f, 0.18f, 0.20f}, shirt);
    int spine2 = addJoint("02_Spine2",  spine1, {0.0f, 0.18f, 0.0f},  {0.35f, 0.18f, 0.21f}, shirt);
    int chest  = addJoint("03_Chest",   spine2, {0.0f, 0.18f, 0.0f},  {0.38f, 0.16f, 0.22f}, shirt);
    int neck   = addJoint("04_Neck",     chest, {0.0f, 0.14f, 0.0f},  {0.11f, 0.10f, 0.11f}, skin);
    int head   = addJoint("05_Head",      neck, {0.0f, 0.16f, 0.0f},  {0.24f, 0.26f, 0.24f}, skin);
    addJoint("06_Jaw_Lips",  head, {0.0f,-0.06f, 0.125f},{0.11f, 0.035f,0.03f}, lips, true);
    addJoint("07_Eye_L",     head, {-0.05f,0.04f,0.125f},{0.035f,0.035f,0.02f},{0.1f,0.1f,0.1f});
    addJoint("08_Eye_R",     head, { 0.05f,0.04f,0.125f},{0.035f,0.035f,0.02f},{0.1f,0.1f,0.1f});

    int lShldr = addJoint("09_Shoulder_L", chest, {-0.24f, 0.06f, 0.0f}, {0.12f, 0.12f, 0.12f}, shirt);
    int lUArm  = addJoint("10_UpperArm_L", lShldr,{-0.06f,-0.16f, 0.0f}, {0.10f, 0.26f, 0.10f}, shirt);
    int lFArm  = addJoint("11_ForeArm_L",  lUArm, { 0.0f, -0.26f, 0.0f}, {0.09f, 0.24f, 0.09f}, skin);
    addJoint("12_Hand_L", lFArm, {0.0f, -0.18f, 0.0f}, {0.08f, 0.10f, 0.06f}, skin);

    int rShldr = addJoint("13_Shoulder_R", chest, { 0.24f, 0.06f, 0.0f}, {0.12f, 0.12f, 0.12f}, shirt);
    int rUArm  = addJoint("14_UpperArm_R", rShldr,{ 0.06f,-0.16f, 0.0f}, {0.10f, 0.26f, 0.10f}, shirt);
    int rFArm  = addJoint("15_ForeArm_R",  rUArm, { 0.0f, -0.26f, 0.0f}, {0.09f, 0.24f, 0.09f}, skin);
    addJoint("16_Hand_R", rFArm, {0.0f, -0.18f, 0.0f}, {0.08f, 0.10f, 0.06f}, skin);

    int lULeg  = addJoint("17_UpperLeg_L", pelvis, {-0.11f,-0.22f, 0.0f}, {0.13f, 0.36f, 0.13f}, pants);
    int lLLeg  = addJoint("18_LowerLeg_L", lULeg,  { 0.0f, -0.36f, 0.0f}, {0.11f, 0.34f, 0.11f}, pants);
    addJoint("19_Foot_L", lLLeg, {0.0f, -0.20f, 0.05f},{0.11f, 0.08f, 0.22f}, shoes);

    int rULeg  = addJoint("20_UpperLeg_R", pelvis, { 0.11f,-0.22f, 0.0f}, {0.13f, 0.36f, 0.13f}, pants);
    int rLLeg  = addJoint("21_LowerLeg_R", rULeg,  { 0.0f, -0.36f, 0.0f}, {0.11f, 0.34f, 0.11f}, pants);
    addJoint("22_Foot_R", rLLeg, {0.0f, -0.20f, 0.05f},{0.11f, 0.08f, 0.22f}, shoes);
}

void Avatar::setVisemeTimeline(const std::vector<VisemeCue>& cues, const std::string& text, bool realTTSAudio) {
    visemeTimeline = cues;
    lastSpokenText = text;
    speechTimer = 0.0f;
    activeVisemeIndex = -1;
    isSpeaking = !cues.empty();
    hasRealTTSAudio = realTTSAudio && !cues.empty();
    observedDesyncMs = 0.0f;
    audioStartWallClock = std::chrono::steady_clock::now();
}

void Avatar::update(float dt) {
    animTime += dt;
    for (auto& j : skeleton) j.localRotationDeg = glm::vec3(0.0f);

    if (animState == AvatarAnimState::IDLE) {
        skeleton[3].localRotationDeg.x = sin(animTime * 2.2f) * 2.5f;
        skeleton[5].localRotationDeg.y = sin(animTime * 1.1f) * 6.0f;
    } else if (animState == AvatarAnimState::WALK) {
        float s = sin(animTime * 7.5f);
        float c = cos(animTime * 7.5f);
        skeleton[17].localRotationDeg.x =  s * 32.0f;
        skeleton[18].localRotationDeg.x =  std::max(0.0f, -c) * 28.0f;
        skeleton[20].localRotationDeg.x = -s * 32.0f;
        skeleton[21].localRotationDeg.x =  std::max(0.0f,  c) * 28.0f;
        skeleton[10].localRotationDeg.x = -s * 26.0f;
        skeleton[14].localRotationDeg.x =  s * 26.0f;
        skeleton[0].localRotationDeg.y  =  s * 4.0f;
    } else if (animState == AvatarAnimState::TURN) {
        skeleton[1].localRotationDeg.y = sin(animTime * 4.0f) * 18.0f;
        skeleton[5].localRotationDeg.y = sin(animTime * 4.0f) * 25.0f;
    } else if (animState == AvatarAnimState::REACT) {
        float wave = sin(animTime * 10.0f) * 15.0f;
        skeleton[10].localRotationDeg.x = -135.0f + wave;
        skeleton[14].localRotationDeg.x = -135.0f - wave;
        skeleton[5].localRotationDeg.y  = sin(animTime * 6.0f) * 20.0f;
    }

    currentViseme = 0;
    activeVisemeIndex = -1;
    currentVisemeWeight = 0.0f;
    if (isSpeaking) {
        speechTimer += dt;
        bool activeFound = false;
        for (size_t idx = 0; idx < visemeTimeline.size(); ++idx) {
            const auto& cue = visemeTimeline[idx];
            if (speechTimer >= cue.startSec && speechTimer <= cue.endSec) {
                activeFound = true;
                activeVisemeIndex = (int)idx;
                if (lipSyncEnabled) {
                    currentViseme = cue.visemeId;
                    float dur = std::max(0.01f, cue.endSec - cue.startSec);
                    float normT = (speechTimer - cue.startSec) / dur;
                    currentVisemeWeight = sin(normT * 3.14159f);
                    skeleton[6].localRotationDeg.x = currentVisemeWeight * 16.0f;
                }
                break;
            }
        }

        if (hasRealTTSAudio && activeVisemeIndex >= 0) {
            float elapsedAudioSec = std::chrono::duration<float>(
                std::chrono::steady_clock::now() - audioStartWallClock
            ).count();
            const auto& activeCue = visemeTimeline[activeVisemeIndex];
            if (elapsedAudioSec < activeCue.startSec) {
                observedDesyncMs = (activeCue.startSec - elapsedAudioSec) * 1000.0f;
            } else if (elapsedAudioSec > activeCue.endSec) {
                observedDesyncMs = (elapsedAudioSec - activeCue.endSec) * 1000.0f;
            } else {
                observedDesyncMs = std::abs(elapsedAudioSec - speechTimer) * 1000.0f;
            }
        } else {
            observedDesyncMs = 0.0f;
        }

        if (!activeFound && !visemeTimeline.empty() && speechTimer > visemeTimeline.back().endSec) {
            isSpeaking = false;
            hasRealTTSAudio = false;
            activeVisemeIndex = -1;
            observedDesyncMs = 0.0f;
        }
    } else {
        observedDesyncMs = 0.0f;
    }

    glm::mat4 rootMat(1.0f);
    rootMat = glm::translate(rootMat, position);
    rootMat = glm::rotate(rootMat, glm::radians(yawDeg), glm::vec3(0, 1, 0));

    for (size_t i = 0; i < skeleton.size(); ++i) {
        glm::mat4 local(1.0f);
        local = glm::translate(local, skeleton[i].localOffset);
        local = glm::rotate(local, glm::radians(skeleton[i].localRotationDeg.y), glm::vec3(0, 1, 0));
        local = glm::rotate(local, glm::radians(skeleton[i].localRotationDeg.x), glm::vec3(1, 0, 0));
        local = glm::rotate(local, glm::radians(skeleton[i].localRotationDeg.z), glm::vec3(0, 0, 1));

        if (skeleton[i].parentIndex < 0) {
            skeleton[i].worldMatrix = rootMat * local;
        } else {
            skeleton[i].worldMatrix = skeleton[skeleton[i].parentIndex].worldMatrix * local;
        }
    }
}

void Avatar::render(const Shader& shader, unsigned int cubeVAO) const {
    shader.setInt("useTexture", 0);
    shader.setInt("uMaterialType", 4);
    shader.setFloat("specularStrength", 0.03f);
    shader.setFloat("shininess", 8.0f);
    glBindVertexArray(cubeVAO);
    for (const auto& j : skeleton) {
        glm::mat4 m = glm::scale(j.worldMatrix, j.limbScale);
        shader.setMat4("model", m);
        shader.setVec3("objectColor", j.color);
        if (j.isMouth) {
            shader.setInt("uIsMouthPart", 1);
            shader.setInt("uViseme", currentViseme);
            shader.setFloat("uVisemeWeight", currentVisemeWeight);
        } else {
            shader.setInt("uIsMouthPart", 0);
        }
        glDrawArrays(GL_TRIANGLES, 0, 36);
    }
    shader.setInt("uIsMouthPart", 0);

    // Accesorios visuales del avatar principal (mantiene intacto el esqueleto de 23 articulaciones)
    if (name == "Avatar_Dylan" && skeleton.size() >= 23) {
        auto drawPart = [&](const glm::mat4& parentWorld, const glm::vec3& localPos,
                            const glm::vec3& localScale, const glm::vec3& col) {
            glm::mat4 m = glm::translate(parentWorld, localPos);
            m = glm::scale(m, localScale);
            shader.setMat4("model", m);
            shader.setVec3("objectColor", col);
            glDrawArrays(GL_TRIANGLES, 0, 36);
        };

        // Suelas blancas en zapatillas negras (joints 19_Foot_L y 22_Foot_R)
        const glm::vec3 whiteSole{0.95f, 0.95f, 0.95f};
        drawPart(skeleton[19].worldMatrix, {0.0f, -0.036f, 0.0f}, {0.116f, 0.024f, 0.228f}, whiteSole);
        drawPart(skeleton[22].worldMatrix, {0.0f, -0.036f, 0.0f}, {0.116f, 0.024f, 0.228f}, whiteSole);

        // Cabello corto oscuro encima y lados/nuca de la cabeza (joint 05_Head)
        const glm::mat4& headWorld = skeleton[5].worldMatrix;
        const glm::vec3 darkHair{0.09f, 0.08f, 0.09f};
        drawPart(headWorld, { 0.0f,   0.132f, -0.008f}, {0.256f, 0.072f, 0.256f}, darkHair);
        drawPart(headWorld, { 0.0f,   0.035f, -0.116f}, {0.248f, 0.165f, 0.040f}, darkHair);
        drawPart(headWorld, {-0.118f, 0.060f, -0.020f}, {0.028f, 0.110f, 0.185f}, darkHair);
        drawPart(headWorld, { 0.118f, 0.060f, -0.020f}, {0.028f, 0.110f, 0.185f}, darkHair);

        // Lentes rectangulares oscuros frente a los ojos (joint 05_Head)
        const glm::vec3 glassesCol{0.10f, 0.10f, 0.12f};
        const float gz = 0.144f;
        for (float side : {-1.0f, 1.0f}) {
            float cx = side * 0.055f;
            drawPart(headWorld, {cx,            0.062f, gz},     {0.084f, 0.011f, 0.014f}, glassesCol);
            drawPart(headWorld, {cx,            0.018f, gz},     {0.084f, 0.011f, 0.014f}, glassesCol);
            drawPart(headWorld, {side * 0.092f, 0.040f, gz},     {0.011f, 0.055f, 0.014f}, glassesCol);
            drawPart(headWorld, {side * 0.018f, 0.040f, gz},     {0.011f, 0.055f, 0.014f}, glassesCol);
            drawPart(headWorld, {side * 0.109f, 0.046f, gz},     {0.032f, 0.011f, 0.014f}, glassesCol);
            drawPart(headWorld, {side * 0.124f, 0.046f, 0.060f}, {0.010f, 0.011f, 0.170f}, glassesCol);
        }
        drawPart(headWorld, {0.0f, 0.046f, gz}, {0.036f, 0.011f, 0.014f}, glassesCol);
    }
    shader.setInt("uMaterialType", 0);
}

void Avatar::renderDepth(const Shader& depthShader, unsigned int cubeVAO) const {
    glBindVertexArray(cubeVAO);
    for (const auto& j : skeleton) {
        glm::mat4 m = glm::scale(j.worldMatrix, j.limbScale);
        depthShader.setMat4("model", m);
        glDrawArrays(GL_TRIANGLES, 0, 36);
    }
}

glm::vec3 Avatar::getForward() const {
    float r = glm::radians(yawDeg);
    return glm::normalize(glm::vec3(sin(r), 0.0f, cos(r)));
}

AABB Avatar::getBoundingBox() const {
    return { position + glm::vec3(-0.32f, 0.0f, -0.32f), position + glm::vec3(0.32f, 1.75f, 0.32f) };
}
