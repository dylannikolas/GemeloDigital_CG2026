#pragma once
#include <glm/glm.hpp>
#include <vector>

enum class CameraMode {
    FREE = 0,
    ORBITAL = 1,
    FOLLOW = 2,
    ZENITHAL = 3,
    INSPECTION = 4,
    FIRST_PERSON = 5
};

enum class ProjectionMode {
    PERSPECTIVE = 0,
    ORTHOGRAPHIC = 1
};

class CameraSystem {
public:
    CameraMode mode = CameraMode::FREE;
    ProjectionMode projMode = ProjectionMode::PERSPECTIVE;

    float fovDeg = 45.0f;
    float nearPlane = 0.1f;
    float farPlane = 140.0f;
    float orthoSize = 26.0f;

    glm::vec3 position{-8.0f, 8.2f, 0.0f};
    glm::vec3 front{0.9986f, -0.0523f, 0.0f};
    glm::vec3 up{0.0f, 1.0f, 0.0f};
    float yaw = 0.0f;
    float pitch = -3.0f;

    glm::vec3 target{0.0f, 6.4f, 0.0f};
    float orbitRadius = 34.0f;
    float orbitAzimuth = 35.0f;
    float orbitElevation = 28.0f;

    float shakeIntensity = 0.0f;
    float fpYawOffset = 0.0f;
    float fpPitchOffset = -4.0f;

    void setMode(CameraMode newMode);
    void processMouse(float xoffset, float yoffset);
    void processKeyboard(int dirFlag, float dt);
    void update(const glm::vec3& avatarPos, const glm::vec3& avatarForward, const glm::vec3& inspectPos, float timeSec);

    glm::mat4 getViewMatrix() const;
    glm::mat4 getProjectionMatrix(float aspect) const;
    std::vector<glm::vec3> getFrustumLines(float aspect) const;
};
