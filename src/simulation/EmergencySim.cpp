#include "EmergencySim.h"
#include <fstream>
#include <filesystem>
#include <sstream>
#include <cmath>
#include <algorithm>
#include <cctype>

namespace {
void trimRedundantFirstWaypoint(const glm::vec3& pos, std::vector<int>& path, const NavigationGraph& nav) {
    if (path.size() < 2) return;
    const glm::vec3& p0 = nav.nodes[path[0]].position;
    const glm::vec3& p1 = nav.nodes[path[1]].position;
    if (std::abs(p0.y - p1.y) > 0.05f) return;
    if (std::abs(pos.y - std::max(0.0f, p0.y - 0.2f)) > 0.55f) return;

    glm::vec2 a(p0.x, p0.z);
    glm::vec2 b(p1.x, p1.z);
    glm::vec2 p(pos.x, pos.z);
    glm::vec2 ab = b - a;
    float abLenSq = glm::dot(ab, ab);
    if (abLenSq < 1e-4f) return;

    float t = glm::dot(p - a, ab) / abLenSq;
    if (t > 0.05f && t < 0.98f) {
        glm::vec2 proj = a + ab * t;
        if (glm::length(p - proj) < 0.45f) {
            path.erase(path.begin());
        }
    }
}

bool collidesWithDynamicObstacle(const AABB& box, const Scene& scene) {
    for (const auto& obj : scene.objects) {
        if (!obj.active || !obj.isDynamicObstacle) continue;
        if (box.intersects(obj.getWorldAABB())) return true;
    }
    return false;
}
} // namespace

void EmergencySimulation::init(NavigationGraph& nav) {
    agents.clear();
    AgentEntity a0;
    a0.avatar.init("Avatar_Dylan", {0.0f, 6.42f, 0.0f}, {0.94f, 0.94f, 0.94f});
    a0.avatar.yawDeg = 90.0f; // Mirando al Este hacia la Mampara de Vidrio
    a0.fsmState = AgentFSMState::ESPERAR;
    agents.push_back(a0);

    AgentEntity a1;
    a1.avatar.init("Agente_LabA", {5.0f, 6.4f, 4.5f}, {0.20f, 0.70f, 0.40f});
    a1.avatar.yawDeg = 180.0f; // Mirando hacia la puerta de Laboratorio A
    a1.fsmState = AgentFSMState::EXPLORAR;
    agents.push_back(a1);

    AgentEntity a2;
    a2.avatar.init("Agente_Aula1", {-10.0f, 6.4f, -4.8f}, {0.80f, 0.55f, 0.15f});
    a2.fsmState = AgentFSMState::EXPLORAR;
    agents.push_back(a2);

    AgentEntity a3;
    a3.avatar.init("Agente_LabC", {19.0f, 6.4f, 4.5f}, {0.75f, 0.25f, 0.55f});
    a3.fsmState = AgentFSMState::ESPERAR;
    agents.push_back(a3);

    metrics = {};
    metrics.totalAgents = (int)agents.size();
}

void EmergencySimulation::reset(NavigationGraph& nav, Scene& scene) {
    scenario = EmergencyScenario::NORMAL;
    smokeDensity = 0.0f;
    quakeTimer = 0.0f;
    blackout = false;
    emergencyLights = false;
    for (auto& n : nav.nodes) n.blocked = false;
    nav.clearHazardPenalties();
    scene.setObstacleActive("Obstaculo_Escalera_01", false);
    scene.setObstacleActive("Obstaculo_Pasillo_Centro", false);
    scene.setObstacleActive("Obstaculo_Incendio_LabA", false);
    scene.setObstacleActive("Obstaculo_Foco_Seleccionado", false);
    scene.setObstacleActive("Obstaculo_Puerta_Este_LabA", false);
    scene.setObstacleActive("Obstaculo_Puerta_Oeste_LabA", false);
    init(nav);
}

void EmergencySimulation::triggerScenario(EmergencyScenario sc, NavigationGraph& nav, Scene& scene) {
    if (sc == EmergencyScenario::NORMAL) {
        reset(nav, scene);
        return;
    }

    // Limpiar obstaculos/penalizaciones previas y restaurar agentes base antes de activar el escenario
    for (auto& n : nav.nodes) n.blocked = false;
    nav.clearHazardPenalties();
    scene.setObstacleActive("Obstaculo_Escalera_01", false);
    scene.setObstacleActive("Obstaculo_Pasillo_Centro", false);
    scene.setObstacleActive("Obstaculo_Incendio_LabA", false);
    scene.setObstacleActive("Obstaculo_Foco_Seleccionado", false);
    scene.setObstacleActive("Obstaculo_Puerta_Este_LabA", false);
    scene.setObstacleActive("Obstaculo_Puerta_Oeste_LabA", false);
    init(nav);

    scenario = sc;
    metrics.elapsedSec = 0.0f;
    if (sc == EmergencyScenario::FIRE) {
        fireFocus = {5.0f, 6.6f, 2.2f};
        smokeDensity = 0.14f;
        blackout = true;
        emergencyLights = true;
        // Penalizacion alta por humo/calor en nodos adyacentes a Laboratorio A (3er piso)
        nav.setNodeHazardPenaltyByLabel("Pasillo_Aula2",     18.0f);
        nav.setNodeHazardPenaltyByLabel("Pasillo_Centro",     7.0f);
        nav.setNodeHazardPenaltyByLabel("Pasillo_Direccion",  7.0f);
        // Foco del incendio en Laboratorio A; mantener libre la Mampara de Vidrio para evacuar
        applyDynamicBlock("Laboratorio_A", nav, scene, true);
    } else if (sc == EmergencyScenario::EARTHQUAKE) {
        quakeTimer = 5.0f;
        smokeDensity = 0.03f;
        blackout = true;
        emergencyLights = true;
        applyDynamicBlock("Pasillo_Centro", nav, scene, true);
    } else if (sc == EmergencyScenario::CONGESTION) {
        smokeDensity = 0.0f;
        blackout = false;
        emergencyLights = false;

        // Aumentar densidad a 12 agentes distribuidos en aulas/laboratorios del 3er piso convergiendo hacia la Mampara de Vidrio
        struct ExtraSpawn { const char* name; glm::vec3 pos; glm::vec3 col; };
        const ExtraSpawn extras[8] = {
            {"Agente_Aula2",      {  5.0f, 6.4f, -4.8f}, {0.22f, 0.56f, 0.85f}},
            {"Agente_Aula3",      { -2.0f, 6.4f, -4.8f}, {0.88f, 0.42f, 0.20f}},
            {"Agente_LabOeste",   {-20.0f, 6.4f, -4.5f}, {0.35f, 0.72f, 0.78f}},
            {"Agente_Cubiculos",  {-20.0f, 6.4f,  3.2f}, {0.65f, 0.35f, 0.82f}},
            {"Agente_SalaProf",   {  9.8f, 6.4f,  4.0f}, {0.92f, 0.74f, 0.18f}},
            {"Agente_Direccion",  { 12.0f, 6.4f, -4.8f}, {0.30f, 0.80f, 0.48f}},
            {"Agente_PasilloE",   { 13.5f, 6.4f,  0.3f}, {0.85f, 0.28f, 0.42f}},
            {"Agente_PasilloO",   { -6.5f, 6.4f, -0.3f}, {0.42f, 0.52f, 0.88f}}
        };
        for (const auto& ex : extras) {
            AgentEntity extra;
            extra.avatar.init(ex.name, ex.pos, ex.col);
            extra.fsmState = AgentFSMState::EVACUAR;
            agents.push_back(extra);
        }
        metrics.totalAgents = (int)agents.size();
        commandEvacuateAll(nav);
    }
}

bool EmergencySimulation::triggerFireAt(int nodeId, NavigationGraph& nav, Scene& scene) {
    if (nodeId < 0 || nodeId >= int(nav.nodes.size())) return false;
    if (nav.nodes[nodeId].label == "Laboratorio_A") {
        triggerScenario(EmergencyScenario::FIRE, nav, scene);
        return true;
    }
    reset(nav, scene);
    scenario = EmergencyScenario::FIRE;
    smokeDensity = 0.14f;
    blackout = true;
    emergencyLights = true;
    fireFocus = nav.nodes[nodeId].position;
    for (auto& obj : scene.objects) {
        if (obj.name != "Obstaculo_Foco_Seleccionado") continue;
        obj.position = fireFocus + glm::vec3(0.0f, 0.55f, 0.0f);
        obj.active = true;
        break;
    }
    nav.setNodeBlocked(nodeId, true);
    const auto& label = nav.nodes[nodeId].label;
    if (label == "Mampara_Vidrio_Salida" || label == "Escalera_01_Piso3") {
        nav.setNodeBlockedByLabel("Mampara_Vidrio_Salida", true);
        nav.setNodeBlockedByLabel("Escalera_01_Piso3", true);
    }
    for (auto& n : nav.nodes) {
        if (std::abs(n.position.y - fireFocus.y) > 1.0f) continue;
        const float d = glm::distance(n.position, fireFocus);
        n.hazardPenalty = 18.0f * std::max(0.0f, 1.0f - d / 8.0f);
    }
    relocateAgentsOutsideObstacle("Obstaculo_Foco_Seleccionado", nav, scene);
    commandEvacuateAll(nav);
    return true;
}

static void recordRoute(AgentEntity& agent, const std::vector<int>& path, const NavigationGraph& nav) {
    std::string route;
    for (int node : path) {
        if (!route.empty()) route += ">";
        route += nav.nodes[node].label;
    }
    if (route.empty()) route = "SIN_RUTA";
    if (agent.routeHistory.empty() || route != agent.routeHistory.back())
        agent.routeHistory.push_back(route);
}

void EmergencySimulation::recalculatePath(int agentIdx, const NavigationGraph& nav) {
    if (agentIdx < 0 || agentIdx >= (int)agents.size()) return;
    running = true;
    auto& ag = agents[agentIdx];
    if (ag.goalNode < 0 || ag.goalNode >= (int)nav.nodes.size()) {
        ag.currentPath.clear();
        ag.pathStep = 0;
        ag.trapped = true;
        ag.avatar.animState = AvatarAnimState::REACT;
        return;
    }

    int start = nav.findNearestNode(ag.avatar.position);
    ag.currentPath = nav.computePathAStar(start, ag.goalNode);
    recordRoute(ag, ag.currentPath, nav);
    trimRedundantFirstWaypoint(ag.avatar.position, ag.currentPath, nav);
    ag.pathStep = 0;
    ag.segmentStartPos = ag.avatar.position;
    ag.stuckTimer = 0.0f;
    ag.trapped = ag.currentPath.empty();
    if (ag.trapped) {
        ag.avatar.animState = AvatarAnimState::REACT;
    } else {
        ag.evacuated = false;
        ag.avatar.animState = AvatarAnimState::WALK;
    }

    int trapCount = 0;
    for (const auto& a : agents) if (a.trapped) trapCount++;
    metrics.trappedCount = trapCount;
}

void EmergencySimulation::commandMoveAgent(int agentIdx, int goalNode, const NavigationGraph& nav, AgentFSMState newState) {
    if (agentIdx < 0 || agentIdx >= (int)agents.size()) return;
    running = true;
    auto& ag = agents[agentIdx];
    ag.goalNode = goalNode;
    ag.fsmState = newState;
    ag.evacuated = false;
    ag.trapped = false;
    ag.stuckTimer = 0.0f;
    recalculatePath(agentIdx, nav);
}

void EmergencySimulation::relocateAgentsOutsideObstacle(const std::string& obstacleName, const NavigationGraph& nav, const Scene& scene) {
    std::vector<AABB> activeObstacleBoxes;
    for (const auto& obj : scene.objects) {
        if (!obj.active || !obj.isDynamicObstacle) continue;
        if (!obstacleName.empty() && obj.name != obstacleName) continue;
        activeObstacleBoxes.push_back(obj.getWorldAABB());
    }
    if (activeObstacleBoxes.empty()) return;

    int mainExit = nav.findNodeByLabel("Salida_Principal_Piso1");
    if (mainExit < 0) mainExit = nav.findNodeByLabel("Mampara_Vidrio_Salida");

    for (size_t i = 0; i < agents.size(); ++i) {
        auto& ag = agents[i];
        AABB agentBox = {
            ag.avatar.position + glm::vec3(-0.28f, 0.35f, -0.28f),
            ag.avatar.position + glm::vec3( 0.28f, 1.65f,  0.28f)
        };
        glm::vec3 agentCenter = ag.avatar.position + glm::vec3(0.0f, 0.9f, 0.0f);

        bool insideObstacle = false;
        for (const auto& obsBox : activeObstacleBoxes) {
            if (agentBox.intersects(obsBox) || obsBox.containsPoint(agentCenter)) {
                insideObstacle = true;
                break;
            }
        }
        if (!insideObstacle) continue;

        int bestNodeId = -1;
        int bestTier = 99;
        float bestDist = 1e9f;
        glm::vec3 bestPos = ag.avatar.position;

        for (const auto& n : nav.nodes) {
            if (n.blocked) continue;
            float baseY = std::max(0.0f, n.position.y - 0.2f);
            float surfaceY = scene.sampleFloorHeight(n.position.x, n.position.z, baseY);
            glm::vec3 candPos(n.position.x, surfaceY, n.position.z);
            AABB candBox = {
                candPos + glm::vec3(-0.28f, 0.35f, -0.28f),
                candPos + glm::vec3( 0.28f, 1.65f,  0.28f)
            };

            bool hitsObs = false;
            for (const auto& obsBox : activeObstacleBoxes) {
                if (candBox.intersects(obsBox) || obsBox.containsPoint(candPos + glm::vec3(0.0f, 0.9f, 0.0f))) {
                    hitsObs = true;
                    break;
                }
            }
            if (hitsObs || scene.checkCollision(candBox)) continue;

            bool sameFloor = (std::abs(candPos.y - ag.avatar.position.y) < 1.2f);
            bool hasFreeNeighbor = false;
            for (int nb : n.neighbors) {
                if (nb >= 0 && nb < (int)nav.nodes.size() && !nav.nodes[nb].blocked) {
                    hasFreeNeighbor = true;
                    break;
                }
            }
            bool canReachExit = false;
            if (sameFloor && hasFreeNeighbor && mainExit >= 0) {
                canReachExit = !nav.computePathAStar(n.id, mainExit).empty();
            }

            int tier = 3;
            if (sameFloor && canReachExit) tier = 0;
            else if (sameFloor && hasFreeNeighbor) tier = 1;
            else if (sameFloor) tier = 2;

            float d = glm::distance(ag.avatar.position, candPos);
            if (tier < bestTier || (tier == bestTier && d < bestDist)) {
                bestTier = tier;
                bestDist = d;
                bestNodeId = n.id;
                bestPos = candPos;
            }
        }

        if (bestNodeId >= 0) {
            ag.avatar.position = bestPos;
            ag.segmentStartPos = bestPos;
            ag.stuckTimer = 0.0f;
            ag.evacuated = false;

            if (ag.goalNode >= 0) {
                recalculatePath((int)i, nav);
            } else if (!ag.currentPath.empty()) {
                ag.goalNode = ag.currentPath.back();
                recalculatePath((int)i, nav);
            }
        }
    }
}

void EmergencySimulation::applyDynamicBlock(const std::string& routeLabel, NavigationGraph& nav, Scene& scene, bool evacuateAll) {
    std::string lbl = routeLabel.empty() ? "Pasillo_Centro" : routeLabel;
    nav.setNodeBlockedByLabel(lbl, true);

    std::string low = lbl;
    std::transform(low.begin(), low.end(), low.begin(),
                   [](unsigned char c) { return (char)std::tolower(c); });

    std::string obstacleName;
    if (lbl == "Puerta_Este_LabA" || lbl == "Puerta_Oeste_LabA") {
        obstacleName = "Obstaculo_" + lbl;
    } else if (low.find("laboratorio") != std::string::npos || low.find("lab") != std::string::npos ||
        low.find("incendio") != std::string::npos || low.find("fuego") != std::string::npos) {
        nav.setNodeBlockedByLabel("Laboratorio_A", true);
        obstacleName = "Obstaculo_Incendio_LabA";
    } else if (low.find("escalera") != std::string::npos || low.find("mampara") != std::string::npos) {
        nav.setNodeBlockedByLabel("Mampara_Vidrio_Salida", true);
        nav.setNodeBlockedByLabel("Escalera_01_Piso3", true);
        obstacleName = "Obstaculo_Escalera_01";
    } else {
        nav.setNodeBlockedByLabel("Pasillo_Centro", true);
        obstacleName = "Obstaculo_Pasillo_Centro";
    }

    scene.setObstacleActive(obstacleName, true);
    relocateAgentsOutsideObstacle(obstacleName, nav, scene);

    if (evacuateAll) {
        commandEvacuateAll(nav);
    }
}

void EmergencySimulation::commandEvacuateAll(const NavigationGraph& nav) {
    running = true;
    // Unica salida oficial del 3er piso: Mampara_Vidrio_Salida -> Escalera Principal -> Salida_Principal_Piso1
    int mainExit = nav.findNodeByLabel("Salida_Principal_Piso1");
    if (mainExit < 0) mainExit = nav.findNodeByLabel("Mampara_Vidrio_Salida");

    int trappedNow = 0;
    for (size_t i = 0; i < agents.size(); ++i) {
        int start = nav.findNearestNode(agents[i].avatar.position);
        std::vector<int> chosen = (mainExit >= 0) ? nav.computePathAStar(start, mainExit) : std::vector<int>{};

        recordRoute(agents[i], chosen, nav);
        trimRedundantFirstWaypoint(agents[i].avatar.position, chosen, nav);
        agents[i].currentPath = chosen;
        agents[i].pathStep = 0;
        agents[i].goalNode = chosen.empty() ? -1 : chosen.back();
        agents[i].segmentStartPos = agents[i].avatar.position;
        agents[i].fsmState = AgentFSMState::EVACUAR;
        agents[i].evacuated = false;
        agents[i].stuckTimer = 0.0f;
        agents[i].trapped = chosen.empty();
        if (agents[i].trapped) {
            agents[i].currentSpeed = 0.0f;
            agents[i].lastStepDisplacement = 0.0f;
            agents[i].avatar.animState = AvatarAnimState::REACT;
            trappedNow++;
        } else {
            agents[i].avatar.animState = AvatarAnimState::WALK;
        }
    }
    metrics.evacuatedCount = 0;
    metrics.trappedCount = trappedNow;
}

void EmergencySimulation::commandStopAgent(int agentIdx) {
    if (agentIdx < 0 || agentIdx >= (int)agents.size()) return;
    agents[agentIdx].currentPath.clear();
    agents[agentIdx].pathStep = 0;
    agents[agentIdx].goalNode = -1;
    agents[agentIdx].currentSpeed = 0.0f;
    agents[agentIdx].lastStepDisplacement = 0.0f;
    agents[agentIdx].stuckTimer = 0.0f;
    agents[agentIdx].fsmState = AgentFSMState::ESPERAR;
    agents[agentIdx].avatar.animState = AvatarAnimState::IDLE;
}

int EmergencySimulation::findFarthestAgentFromExits(const NavigationGraph& nav) const {
    int bestIdx = 0;
    float maxDist = -1.0f;
    int mampara = nav.findNodeByLabel("Mampara_Vidrio_Salida");
    glm::vec3 exitPos = (mampara >= 0) ? nav.nodes[mampara].position : glm::vec3(22.15f, 6.6f, 0.0f);
    for (size_t i = 1; i < agents.size(); ++i) {
        float d = glm::distance(agents[i].avatar.position, exitPos);
        if (d > maxDist) { maxDist = d; bestIdx = (int)i; }
    }
    return bestIdx;
}

std::string EmergencySimulation::compareRoutesReport(const NavigationGraph& nav, int fromNode) const {
    int exitP1 = nav.findNodeByLabel("Salida_Principal_Piso1");
    auto primary = nav.computePathAStar(fromNode, exitP1);
    if (primary.empty()) return "No hay ruta habilitada hacia la salida oficial.";
    auto alternative = nav.computeAlternativePath(primary);
    auto door = [&](const std::vector<int>& path) {
        for (int node : path) {
            const auto& label = nav.nodes[node].label;
            if (label == "Puerta_Este_LabA") return " por puerta este";
            if (label == "Puerta_Oeste_LabA") return " por puerta oeste";
        }
        return "";
    };
    std::ostringstream ss;
    ss << "Ruta principal" << door(primary) << ": " << (int)nav.computePathDistance(primary) << " m.";
    if (alternative.empty()) ss << " Sin ruta alternativa desde esta posicion.";
    else ss << " Ruta alternativa" << door(alternative) << ": "
            << (int)nav.computePathDistance(alternative) << " m.";
    ss << " Salida oficial compartida: Mampara y escalera.";
    return ss.str();
}

void EmergencySimulation::stepFixed(float dt, const NavigationGraph& nav, const Scene& scene) {
    if (!running) return;
    metrics.elapsedSec += dt;
    if (quakeTimer > 0.0f) quakeTimer = std::max(0.0f, quakeTimer - dt);

    const float MIN_STEP_DISP = 0.0025f;

    int evac = 0, trap = 0, cols = 0;
    float sumDist = 0.0f;
    float sumWait = 0.0f;

    for (size_t i = 0; i < agents.size(); ++i) {
        auto& ag = agents[i];
        glm::vec3 prevPos = ag.avatar.position;
        bool movedThisStep = false;
        bool inStairSegment = false;
        bool hasActivePath = !ag.currentPath.empty() && ag.pathStep < (int)ag.currentPath.size();
        bool reachedWaypoint = false;
        glm::vec3 currentTarget = ag.avatar.position;

        auto makeBox = [](const glm::vec3& p, float halfW) -> AABB {
            return { p + glm::vec3(-halfW, 0.35f, -halfW), p + glm::vec3(halfW, 1.65f, halfW) };
        };

        if (hasActivePath) {
            glm::vec3 target = nav.nodes[ag.currentPath[ag.pathStep]].position;
            target.y = std::max(0.0f, target.y - 0.2f);
            currentTarget = target;

            glm::vec3 segOrigin = (ag.pathStep > 0)
                ? nav.nodes[ag.currentPath[ag.pathStep - 1]].position
                : ag.segmentStartPos;
            float yStart = (ag.pathStep > 0) ? std::max(0.0f, segOrigin.y - 0.2f) : segOrigin.y;
            float yEnd   = target.y;
            inStairSegment = (std::abs(yEnd - yStart) > 0.05f) || (std::abs(ag.avatar.position.x) > 22.8f);

            if (nav.nodes[ag.currentPath[ag.pathStep]].blocked) {
                ag.goalNode = ag.currentPath.back();
                recalculatePath((int)i, nav);
                hasActivePath = !ag.currentPath.empty() && ag.pathStep < (int)ag.currentPath.size();
            } else {
                glm::vec2 diffXZ(target.x - ag.avatar.position.x, target.z - ag.avatar.position.z);
                float distXZ = glm::length(diffXZ);
                if (distXZ < 0.28f) {
                    ag.avatar.position.y = yEnd;
                    ag.segmentStartPos = {target.x, yEnd, target.z};
                    ag.pathStep++;
                    ag.stuckTimer = 0.0f;
                    reachedWaypoint = true;
                    if (ag.pathStep >= (int)ag.currentPath.size()) {
                        if (ag.fsmState == AgentFSMState::EVACUAR) {
                            ag.evacuated = true;
                            ag.evacuationTime = metrics.elapsedSec;
                        }
                        ag.currentPath.clear();
                        ag.avatar.animState = AvatarAnimState::IDLE;
                        hasActivePath = false;
                    }
                } else {
                    glm::vec2 toTarget = diffXZ / distXZ;
                    glm::vec2 dirXZ = toTarget;
                    const bool nearDoorway = (!inStairSegment) &&
                                             (std::abs(ag.avatar.position.z) > 0.90f && std::abs(ag.avatar.position.z) < 2.30f);

                    if (ag.contactCooldown > 0.0f) ag.contactCooldown = std::max(0.0f, ag.contactCooldown - dt);

                    // Factores dinamicos de velocidad: humo/visibilidad en Incendio + cuello de botella en Congestion
                    float speedFactor = 1.0f;
                    if (smokeDensity > 0.01f) {
                        // Reduccion global por baja visibilidad en humo
                        speedFactor *= std::max(0.66f, 1.0f - smokeDensity * 1.8f);
                    }
                    if (scenario == EmergencyScenario::FIRE && std::abs(ag.avatar.position.y - fireFocus.y) < 1.0f) {
                        // Zona densa de humo/calor frente y alrededor de Laboratorio A (X=5.0, Z=2.2)
                        float distFire = glm::length(glm::vec2(ag.avatar.position.x - 5.0f, ag.avatar.position.z - 2.2f));
                        if (distFire < 7.5f) {
                            float plumeT = 1.0f - (distFire / 7.5f); // 0 en borde -> 1 cerca del foco
                            speedFactor *= (1.0f - 0.52f * plumeT);
                            // Desvio lateral hacia el lado Norte del pasillo (alejandose de la puerta Sur en llamas)
                            if (!inStairSegment && std::abs(ag.avatar.position.z) < 1.35f &&
                                std::abs(ag.avatar.position.x - fireFocus.x) < 3.5f) {
                                dirXZ.y -= 0.42f * plumeT;
                            }
                        }
                    }

                    // Separacion suave entre agentes, densidad de multitud y registro real de colisiones/esperas en cuellos de botella
                    int nearbyCrowd = 0;
                    bool blockedAheadInQueue = false;
                    bool hadCloseContact = false;
                    const float sepRadius = nearDoorway ? 0.62f : 0.78f;
                    const float crowdRadius = (inStairSegment || ag.avatar.position.x > 18.0f) ? 1.25f : 1.05f;
                    glm::vec2 perp(-toTarget.y, toTarget.x);

                    for (size_t j = 0; j < agents.size(); ++j) {
                        if (i == j || agents[j].evacuated) continue;
                        glm::vec3 sep = ag.avatar.position - agents[j].avatar.position;
                        if (std::abs(sep.y) > 1.15f) continue;
                        glm::vec2 sepXZ(sep.x, sep.z);
                        float dOther = glm::length(sepXZ);

                        if (dOther < crowdRadius) {
                            nearbyCrowd++;
                        }
                        if (dOther < 0.65f && dOther > 0.001f) {
                            // Si otro agente esta delante en nuestra direccion de marcha (cola en Mampara / Escalera)
                            glm::vec2 toOther = -sepXZ / dOther;
                            if (glm::dot(toOther, toTarget) > 0.45f) {
                                blockedAheadInQueue = true;
                            }
                            float contactDist = (inStairSegment || ag.avatar.position.x > 18.0f) ? 0.62f : 0.52f;
                            if (dOther < contactDist) {
                                hadCloseContact = true;
                            }
                        }

                        if (!inStairSegment && dOther < sepRadius && dOther > 0.001f) {
                            float strength = (sepRadius - dOther) / sepRadius;
                            glm::vec2 sepDir = sepXZ / dOther;
                            float sepWeight = nearDoorway ? (0.18f * strength) : (0.36f * strength);
                            dirXZ += sepDir * sepWeight;

                            // Pequena fuerza de separacion lateral para evitar bloqueos frente a frente o en puertas
                            if (nearDoorway || glm::dot(sepDir, toTarget) < -0.25f) {
                                float sideSign = (i < j) ? 1.0f : -1.0f;
                                dirXZ += perp * sideSign * (nearDoorway ? 0.24f : 0.16f) * strength;
                            }
                            metrics.congestionEvents++;
                        } else if (inStairSegment && dOther < 0.85f) {
                            metrics.congestionEvents++;
                        }
                    }

                    if (nearbyCrowd > 0) {
                        // Modelo de flujo peatonal: mayor densidad reduce velocidad en pasillo/mampara/escalera
                        float bottleneckGain = (inStairSegment || ag.avatar.position.x > 18.0f) ? 0.34f : 0.22f;
                        speedFactor *= 1.0f / (1.0f + bottleneckGain * (float)nearbyCrowd);
                    }
                    if (blockedAheadInQueue) {
                        speedFactor *= 0.35f;
                    }
                    if (blockedAheadInQueue || ((inStairSegment || ag.avatar.position.x > 18.0f) && nearbyCrowd >= 2)) {
                        ag.waitTimeSec += dt;
                    }
                    if (hadCloseContact && ag.contactCooldown <= 0.0f) {
                        ag.collisionCount++;
                        ag.contactCooldown = 0.35f;
                    }

                    if (!inStairSegment) {
                        float dl = glm::length(dirXZ);
                        if (dl > 0.001f) dirXZ /= dl;
                    } else {
                        dirXZ = toTarget;
                    }

                    float moveDist = std::min(distXZ, ag.avatar.speed * speedFactor * dt);
                    auto interpY = [&](float nx, float nz) -> float {
                        glm::vec2 aXZ(segOrigin.x, segOrigin.z);
                        glm::vec2 bXZ(target.x, target.z);
                        glm::vec2 ab = bXZ - aXZ;
                        float abLenSq = glm::dot(ab, ab);
                        float segT = (abLenSq > 1e-4f)
                            ? glm::clamp(glm::dot(glm::vec2(nx, nz) - aXZ, ab) / abLenSq, 0.0f, 1.0f)
                            : 1.0f;
                        return glm::mix(yStart, yEnd, segT);
                    };

                    auto tryCandidate = [&](float nx, float nz, float boxHalfW) -> bool {
                        glm::vec3 cand(nx, interpY(nx, nz), nz);
                        AABB box = makeBox(cand, boxHalfW);
                        if (inStairSegment || !scene.checkCollision(box)) {
                            ag.avatar.position = cand;
                            ag.distanceTraveled += glm::length(cand - prevPos);
                            movedThisStep = true;
                            return true;
                        }
                        return false;
                    };

                    // 1. Intento con direccion combinada (ruta + separacion suave)
                    if (!tryCandidate(prevPos.x + dirXZ.x * moveDist, prevPos.z + dirXZ.y * moveDist, 0.21f)) {
                        // 2. Fallback directo hacia waypoint (sin empuje lateral de otros agentes)
                        if (!tryCandidate(prevPos.x + toTarget.x * moveDist, prevPos.z + toTarget.y * moveDist, 0.21f)) {
                            // 3. Deslizamiento separado por ejes X / Z para destrabar marcos de puertas
                            glm::vec3 slideX(prevPos.x + toTarget.x * moveDist, prevPos.y, prevPos.z);
                            glm::vec3 slideZ(prevPos.x, prevPos.y, prevPos.z + toTarget.y * moveDist);
                            bool okX = (std::abs(toTarget.x) > 0.05f) && !scene.checkCollision(makeBox(slideX, 0.21f));
                            bool okZ = (std::abs(toTarget.y) > 0.05f) && !scene.checkCollision(makeBox(slideZ, 0.21f));

                            if (okX && okZ) {
                                float dX = glm::length(glm::vec2(target.x - slideX.x, target.z - slideX.z));
                                float dZ = glm::length(glm::vec2(target.x - slideZ.x, target.z - slideZ.z));
                                if (dX <= dZ) tryCandidate(slideX.x, slideX.z, 0.21f);
                                else          tryCandidate(slideZ.x, slideZ.z, 0.21f);
                            } else if (okX) {
                                tryCandidate(slideX.x, slideX.z, 0.21f);
                            } else if (okZ) {
                                tryCandidate(slideZ.x, slideZ.z, 0.21f);
                            } else {
                                ag.collisionCount++;
                            }
                        }
                    }

                    glm::vec2 actualDir(ag.avatar.position.x - prevPos.x, ag.avatar.position.z - prevPos.z);
                    if (glm::length(actualDir) > 1e-4f) {
                        ag.avatar.yawDeg = glm::degrees(std::atan2(actualDir.x, actualDir.y));
                    } else {
                        ag.avatar.yawDeg = glm::degrees(std::atan2(toTarget.x, toTarget.y));
                    }
                }
            }
        }

        // Medir desplazamiento real del paso antes del ajuste vertical del piso
        float realDisp = inStairSegment
            ? glm::length(ag.avatar.position - prevPos)
            : glm::length(glm::vec2(ag.avatar.position.x - prevPos.x, ag.avatar.position.z - prevPos.z));

        // Detector de atasco (> 1.5s sin desplazarse): aplicar un pequeno empuje hacia el siguiente waypoint A*
        if (hasActivePath && !reachedWaypoint) {
            if (realDisp < MIN_STEP_DISP) {
                ag.stuckTimer += dt;
                if (ag.stuckTimer >= 1.5f) {
                    glm::vec2 toWayXZ(currentTarget.x - ag.avatar.position.x, currentTarget.z - ag.avatar.position.z);
                    float wayDist = glm::length(toWayXZ);
                    if (wayDist > 0.01f) {
                        glm::vec2 toWay = toWayXZ / wayDist;
                        float nudgeDist = std::min(wayDist, 0.35f);
                        bool nudged = false;

                        auto tryNudge = [&](const glm::vec3& cand, float boxHalfW, bool ignoreStaticWalls) -> bool {
                            AABB dynBox = makeBox(cand, 0.22f);
                            if (collidesWithDynamicObstacle(dynBox, scene)) return false;
                            if (!ignoreStaticWalls && scene.checkCollision(makeBox(cand, boxHalfW))) return false;
                            ag.avatar.position = cand;
                            ag.distanceTraveled += glm::length(cand - prevPos);
                            movedThisStep = true;
                            return true;
                        };

                        // A. Empuje directo hacia el siguiente waypoint con caja ligeramente ajustada para librar marco
                        glm::vec3 candDirect = ag.avatar.position + glm::vec3(toWay.x * nudgeDist, 0.0f, toWay.y * nudgeDist);
                        nudged = tryNudge(candDirect, 0.16f, false);

                        // B. Alineacion lateral hacia el centro de la puerta (eje X o Z del waypoint)
                        if (!nudged) {
                            float dxAlign = glm::clamp(toWayXZ.x, -0.32f, 0.32f);
                            float dzAlign = glm::clamp(toWayXZ.y, -0.32f, 0.32f);
                            if (std::abs(dxAlign) > 0.02f) {
                                nudged = tryNudge(ag.avatar.position + glm::vec3(dxAlign, 0.0f, 0.0f), 0.17f, false);
                            }
                            if (!nudged && std::abs(dzAlign) > 0.02f) {
                                nudged = tryNudge(ag.avatar.position + glm::vec3(0.0f, 0.0f, dzAlign), 0.17f, false);
                            }
                        }

                        // C. Pequeno empuje de rescate hacia el waypoint (respetando siempre obstaculos dinamicos)
                        if (!nudged) {
                            float smallNudge = std::min(wayDist, 0.22f);
                            glm::vec3 candEscape = ag.avatar.position + glm::vec3(toWay.x * smallNudge, 0.0f, toWay.y * smallNudge);
                            tryNudge(candEscape, 0.14f, true);
                        }

                        realDisp = inStairSegment
                            ? glm::length(ag.avatar.position - prevPos)
                            : glm::length(glm::vec2(ag.avatar.position.x - prevPos.x, ag.avatar.position.z - prevPos.z));
                    }
                    ag.stuckTimer = 0.0f;
                }
            } else {
                ag.stuckTimer = 0.0f;
            }
        } else {
            ag.stuckTimer = 0.0f;
        }

        // En pisos planos ajustar a la superficie del piso; en escaleras conservar la interpolacion exacta de nodos
        if (!inStairSegment) {
            float surfaceY = scene.sampleFloorHeight(ag.avatar.position.x, ag.avatar.position.z, ag.avatar.position.y);
            float blendY = std::min(1.0f, dt * 18.0f);
            ag.avatar.position.y += (surfaceY - ag.avatar.position.y) * blendY;
        }

        ag.lastStepDisplacement = realDisp;
        float stepSpeed = (dt > 1e-5f) ? (realDisp / dt) : 0.0f;
        ag.currentSpeed = (movedThisStep && realDisp >= MIN_STEP_DISP) ? stepSpeed : 0.0f;

        if (ag.currentSpeed >= 0.15f) {
            ag.avatar.animState = AvatarAnimState::WALK;
        } else {
            ag.avatar.animState = ag.trapped ? AvatarAnimState::REACT : AvatarAnimState::IDLE;
        }

        ag.avatar.update(dt);
        if (ag.evacuated) evac++;
        if (ag.trapped) trap++;
        cols += ag.collisionCount;
        sumDist += ag.distanceTraveled;
        sumWait += ag.waitTimeSec;
    }

    metrics.evacuatedCount = evac;
    metrics.trappedCount = trap;
    metrics.totalCollisions = cols;
    metrics.avgDistance = agents.empty() ? 0.0f : (sumDist / (float)agents.size());
    metrics.totalWaitTimeSec = sumWait;
}

bool EmergencySimulation::exportMetricsCSV(const std::string& path) const {
    std::error_code ec;
    auto parent = std::filesystem::path(path).parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent, ec);
    std::ofstream f(path);
    if (!f.is_open()) return false;
    f << "agent,fsm_state,evacuated,trapped,distance_m,evac_time_s,collisions,wait_time_s,planned_routes\n";
    for (const auto& ag : agents) {
        f << ag.avatar.name << "," << (int)ag.fsmState << "," << ag.evacuated << ","
          << ag.trapped << "," << ag.distanceTraveled << "," << ag.evacuationTime << ","
          << ag.collisionCount << "," << ag.waitTimeSec << ",\"";
        for (size_t i = 0; i < ag.routeHistory.size(); ++i) {
            if (i) f << " | ";
            f << ag.routeHistory[i];
        }
        f << "\"\n";
    }
    return true;
}

std::string EmergencySimulation::buildSceneStateJSON(const NavigationGraph& nav) const {
    std::ostringstream ss;
    const auto& p = agents[0].avatar.position;
    ss << "{\"avatar_pos\":[" << p.x << "," << p.y << "," << p.z << "],"
       << "\"scenario\":" << (int)scenario << ","
       << "\"evacuated\":" << metrics.evacuatedCount << ","
       << "\"trapped\":" << metrics.trappedCount << ","
       << "\"total_agents\":" << metrics.totalAgents << ","
       << "\"blackout\":" << (blackout ? "true" : "false") << ","
       << "\"emergency_lights\":" << (emergencyLights ? "true" : "false") << ","
       << "\"blocked_nodes\":[";
    bool first = true;
    for (const auto& n : nav.nodes) {
        if (n.blocked) {
            if (!first) ss << ",";
            ss << "\"" << n.label << "\"";
            first = false;
        }
    }
    ss << "],\"available_nodes\":[";
    for (size_t i = 0; i < nav.nodes.size(); ++i) {
        if (i != 0) ss << ",";
        ss << "\"" << nav.nodes[i].label << "\"";
    }
    ss << "]}";
    return ss.str();
}
