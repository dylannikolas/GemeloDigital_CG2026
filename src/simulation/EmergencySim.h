#pragma once
#include <string>
#include <vector>
#include "../animation/Avatar.h"
#include "Navigation.h"
#include "../scene/Scene.h"

enum class EmergencyScenario {
    NORMAL = 0,
    FIRE = 1,
    EARTHQUAKE = 2,
    CONGESTION = 3
};

enum class AgentFSMState {
    EXPLORAR = 0,
    ADVERTIR = 1,
    EVACUAR = 2,
    AUXILIAR = 3,
    ESPERAR = 4
};

struct AgentEntity {
    Avatar avatar;
    AgentFSMState fsmState = AgentFSMState::ESPERAR;
    std::vector<int> currentPath;
    std::vector<std::string> routeHistory;
    int pathStep = 0;
    int goalNode = -1;
    bool evacuated = false;
    bool trapped = false;
    float distanceTraveled = 0.0f;
    float evacuationTime = 0.0f;
    float currentSpeed = 0.0f;
    float lastStepDisplacement = 0.0f;
    float stuckTimer = 0.0f;
    float contactCooldown = 0.0f;
    float waitTimeSec = 0.0f;
    glm::vec3 segmentStartPos{0.0f};
    int collisionCount = 0;
};

struct SimulationMetrics {
    float elapsedSec = 0.0f;
    int totalAgents = 0;
    int evacuatedCount = 0;
    int trappedCount = 0;
    int totalCollisions = 0;
    int congestionEvents = 0;
    float avgDistance = 0.0f;
    float totalWaitTimeSec = 0.0f;
};

class EmergencySimulation {
public:
    EmergencyScenario scenario = EmergencyScenario::NORMAL;
    std::vector<AgentEntity> agents;
    SimulationMetrics metrics;
    bool running = true;
    float smokeDensity = 0.0f;
    glm::vec3 fireFocus{5.0f, 6.6f, 2.2f};
    float quakeTimer = 0.0f;
    bool blackout = false;
    bool emergencyLights = false;

    void init(NavigationGraph& nav);
    void triggerScenario(EmergencyScenario sc, NavigationGraph& nav, Scene& scene);
    bool triggerFireAt(int nodeId, NavigationGraph& nav, Scene& scene);
    void reset(NavigationGraph& nav, Scene& scene);

    void commandMoveAgent(int agentIdx, int goalNode, const NavigationGraph& nav, AgentFSMState newState);
    void recalculatePath(int agentIdx, const NavigationGraph& nav);
    void relocateAgentsOutsideObstacle(const std::string& obstacleName, const NavigationGraph& nav, const Scene& scene);
    void applyDynamicBlock(const std::string& routeLabel, NavigationGraph& nav, Scene& scene, bool evacuateAll = true);
    void commandEvacuateAll(const NavigationGraph& nav);
    void commandStopAgent(int agentIdx);
    int findFarthestAgentFromExits(const NavigationGraph& nav) const;
    std::string compareRoutesReport(const NavigationGraph& nav, int fromNode) const;

    void stepFixed(float dt, const NavigationGraph& nav, const Scene& scene);
    bool exportMetricsCSV(const std::string& path) const;
    std::string buildSceneStateJSON(const NavigationGraph& nav) const;
};
