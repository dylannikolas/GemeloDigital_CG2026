#include "CameraSystem.h"
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>

void CameraSystem::setMode(CameraMode newMode) {
    if (newMode == CameraMode::FREE && mode != CameraMode::FREE) {
        glm::vec3 f = glm::normalize(front);
        pitch = glm::clamp(glm::degrees(std::asin(glm::clamp(f.y, -0.99f, 0.99f))), -89.0f, 89.0f);
        yaw = glm::degrees(std::atan2(f.z, f.x));
    }
    if (newMode == CameraMode::FIRST_PERSON) {
        fpYawOffset = 0.0f;
        fpPitchOffset = -4.0f;
    }
    mode = newMode;
}

void CameraSystem::processMouse(float xoffset, float yoffset) {
    float sens = 0.15f;
    if (mode == CameraMode::FREE) {
        yaw += xoffset * sens;
        pitch = glm::clamp(pitch + yoffset * sens, -89.0f, 89.0f);
        glm::vec3 f;
        f.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
        f.y = sin(glm::radians(pitch));
        f.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
        front = glm::normalize(f);
    } else if (mode == CameraMode::FIRST_PERSON) {
        fpYawOffset = glm::clamp(fpYawOffset - xoffset * sens, -75.0f, 75.0f);
        fpPitchOffset = glm::clamp(fpPitchOffset + yoffset * sens, -45.0f, 45.0f);
    } else if (mode == CameraMode::ORBITAL || mode == CameraMode::INSPECTION) {
        orbitAzimuth += xoffset * 0.3f;
        orbitElevation = glm::clamp(orbitElevation - yoffset * 0.3f, 5.0f, 85.0f);
    }
}

void CameraSystem::processKeyboard(int dirFlag, float dt) {
    if (mode != CameraMode::FREE) return;
    float speed = 6.0f * dt;
    glm::vec3 right = glm::normalize(glm::cross(front, up));
    if (dirFlag & 1) position += front * speed;
    if (dirFlag & 2) position -= front * speed;
    if (dirFlag & 4) position -= right * speed;
    if (dirFlag & 8) position += right * speed;
    if (dirFlag & 16) position.y += speed;
    if (dirFlag & 32) position.y -= speed;
}

void CameraSystem::update(const glm::vec3& avatarPos, const glm::vec3& avatarForward, const glm::vec3& inspectPos, float timeSec) {
    if (mode == CameraMode::ORBITAL) {
        float az = glm::radians(orbitAzimuth);
        float el = glm::radians(orbitElevation);
        target = glm::vec3(0.0f, 6.4f, 0.0f);
        position.x = target.x + orbitRadius * cos(el) * sin(az);
        position.y = target.y + orbitRadius * sin(el);
        position.z = target.z + orbitRadius * cos(el) * cos(az);
        front = glm::normalize(target - position);
    } else if (mode == CameraMode::FOLLOW) {
        glm::vec3 fwd = glm::length(glm::vec2(avatarForward.x, avatarForward.z)) > 1e-4f
            ? glm::normalize(glm::vec3(avatarForward.x, 0.0f, avatarForward.z))
            : glm::vec3(1.0f, 0.0f, 0.0f);
        target = avatarPos + glm::vec3(0.0f, 1.45f, 0.0f);
        position = avatarPos - fwd * 3.1f + glm::vec3(0.0f, 2.05f, 0.0f);
        front = glm::normalize(target - position);
    } else if (mode == CameraMode::FIRST_PERSON) {
        glm::vec3 fwd = glm::length(glm::vec2(avatarForward.x, avatarForward.z)) > 1e-4f
            ? glm::normalize(glm::vec3(avatarForward.x, 0.0f, avatarForward.z))
            : glm::vec3(1.0f, 0.0f, 0.0f);
        float baseYaw = std::atan2(fwd.x, fwd.z) + glm::radians(fpYawOffset);
        float pRad = glm::radians(fpPitchOffset);
        glm::vec3 lookDir(
            std::sin(baseYaw) * std::cos(pRad),
            std::sin(pRad),
            std::cos(baseYaw) * std::cos(pRad)
        );
        lookDir = glm::normalize(lookDir);
        position = avatarPos + glm::vec3(0.0f, 1.58f, 0.0f) + fwd * 0.24f;
        front = lookDir;
        target = position + front * 5.0f;
    } else if (mode == CameraMode::ZENITHAL) {
        target = glm::vec3(0.0f, 6.4f, 0.0f);
        position = glm::vec3(0.0f, 44.0f, 0.01f);
        front = glm::normalize(target - position);
    } else if (mode == CameraMode::INSPECTION) {
        float az = glm::radians(orbitAzimuth);
        float el = glm::radians(orbitElevation);
        float r = 4.5f;
        target = inspectPos;
        position.x = target.x + r * cos(el) * sin(az);
        position.y = target.y + r * sin(el);
        position.z = target.z + r * cos(el) * cos(az);
        front = glm::normalize(target - position);
    }

    if (shakeIntensity > 0.001f) {
        position.x += sin(timeSec * 45.0f) * shakeIntensity;
        position.y += cos(timeSec * 52.0f) * shakeIntensity * 0.7f;
    }
}

glm::mat4 CameraSystem::getViewMatrix() const {
    if (mode == CameraMode::FREE) {
        return glm::lookAt(position, position + front, up);
    }
    return glm::lookAt(position, target, up);
}

glm::mat4 CameraSystem::getProjectionMatrix(float aspect) const {
    if (projMode == ProjectionMode::PERSPECTIVE) {
        return glm::perspective(glm::radians(fovDeg), aspect, nearPlane, farPlane);
    }
    float h = orthoSize;
    float w = h * aspect;
    return glm::ortho(-w, w, -h, h, nearPlane, farPlane);
}

std::vector<glm::vec3> CameraSystem::getFrustumLines(float aspect) const {
    glm::mat4 invVP = glm::inverse(getProjectionMatrix(aspect) * getViewMatrix());
    glm::vec3 ndc[8] = {
        {-1,-1,-1}, { 1,-1,-1}, { 1, 1,-1}, {-1, 1,-1},
        {-1,-1, 1}, { 1,-1, 1}, { 1, 1, 1}, {-1, 1, 1}
    };
    glm::vec3 c[8];
    for (int i = 0; i < 8; ++i) {
        glm::vec4 w = invVP * glm::vec4(ndc[i], 1.0f);
        c[i] = glm::vec3(w) / w.w;
    }
    int edges[12][2] = {
        {0,1},{1,2},{2,3},{3,0},
        {4,5},{5,6},{6,7},{7,4},
        {0,4},{1,5},{2,6},{3,7}
    };
    std::vector<glm::vec3> lines;
    for (auto& e : edges) {
        lines.push_back(c[e[0]]);
        lines.push_back(c[e[1]]);
    }
    return lines;
}
