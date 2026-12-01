#pragma once
#include "../camera/CameraSystem.h"
#include "../math/PipelineInspector.h"
#include "../scene/Scene.h"
#include "../simulation/EmergencySim.h"
#include "../simulation/Navigation.h"
#include "../comm/VoiceBridge.h"

struct DebugVisualFlags {
    bool showFrustum = false;
    bool freezeFrustum = false;
    bool showNormals = false;
    bool showTangents = false;
    bool showNavGraph = true;
    bool spotLightOn = false;
    bool showAvatarSkeleton = false;
    bool scanRig = false;
    int activeCharacterTarget = 0; // 0 = Avatar 1 (Dylan), 1 = Avatar 2 (Lab A), 2 = Todos
    float avatarYawOffsetDeg = -90.0f;
    int selectedObjectId = -1;
    glm::vec3 inspectLocalVertex{0.5f, 0.5f, 0.5f};
};

class GuiManager {
public:
    void renderPanels(
        CameraSystem& cam,
        PipelineInspector& inspector,
        Scene& scene,
        EmergencySimulation& sim,
        NavigationGraph& nav,
        VoiceBridge& voice,
        DebugVisualFlags& flags,
        int vpW, int vpH
    );
};
