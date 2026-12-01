#pragma once
#include <glm/glm.hpp>
#include <chrono>
#include <string>
#include <vector>
#include "../renderer/Shader.h"
#include "../scene/Scene.h"

enum class AvatarAnimState {
    IDLE = 0,
    WALK = 1,
    TURN = 2,
    REACT = 3
};

struct VisemeCue {
    int visemeId;
    float startSec;
    float endSec;
};

struct Joint {
    std::string name;
    int parentIndex = -1;
    glm::vec3 localOffset{0.0f};
    glm::vec3 localRotationDeg{0.0f};
    glm::vec3 limbScale{0.15f};
    glm::vec3 color{0.2f, 0.5f, 0.8f};
    bool isMouth = false;
    glm::mat4 worldMatrix{1.0f};
};

class Avatar {
public:
    std::string name = "Avatar_Dylan";
    glm::vec3 position{0.0f, 0.0f, 5.0f};
    float yawDeg = 180.0f;
    float speed = 2.4f;

    AvatarAnimState animState = AvatarAnimState::IDLE;
    float animTime = 0.0f;

    std::vector<Joint> skeleton;
    bool manualPose = false;
    int manualJoint = 5;
    glm::vec3 manualRotation{0.0f};

    bool lipSyncEnabled = true;
    int currentViseme = 0;
    int activeVisemeIndex = -1;
    float currentVisemeWeight = 0.0f;
    float speechTimer = 0.0f;
    bool isSpeaking = false;
    bool hasRealTTSAudio = false;
    std::chrono::steady_clock::time_point audioStartWallClock{};
    std::vector<VisemeCue> visemeTimeline;
    std::string lastSpokenText;

    void init(const std::string& avatarName, const glm::vec3& startPos, const glm::vec3& shirtColor);
    void setVisemeTimeline(const std::vector<VisemeCue>& cues, const std::string& text, bool realTTSAudio = false);
    void update(float dt);
    void render(const Shader& shader, unsigned int cubeVAO) const;
    void renderDepth(const Shader& depthShader, unsigned int cubeVAO) const;
    glm::vec3 getForward() const;
    AABB getBoundingBox() const;
};
