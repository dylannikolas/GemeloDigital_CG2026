#include "VoiceBridge.h"
#include <nlohmann/json.hpp>
#include <chrono>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <cctype>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

using json = nlohmann::json;

std::string VoiceBridge::httpPostLocal(const std::string& endpoint, const std::string& jsonBody) {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return "";

    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) { WSACleanup(); return ""; }

    DWORD timeout = 8000;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char*)&timeout, sizeof(timeout));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8765);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    if (connect(sock, (sockaddr*)&addr, sizeof(addr)) != 0) {
        closesocket(sock);
        WSACleanup();
        serviceOnline = false;
        return "";
    }

    std::ostringstream req;
    req << "POST " << endpoint << " HTTP/1.1\r\n"
        << "Host: 127.0.0.1:8765\r\n"
        << "Content-Type: application/json\r\n"
        << "Content-Length: " << jsonBody.size() << "\r\n"
        << "Connection: close\r\n\r\n"
        << jsonBody;

    std::string reqStr = req.str();
    send(sock, reqStr.c_str(), (int)reqStr.size(), 0);

    std::string resp;
    char buf[4096];
    int n = 0;
    while ((n = recv(sock, buf, sizeof(buf) - 1, 0)) > 0) {
        buf[n] = '\0';
        resp += buf;
    }

    closesocket(sock);
    WSACleanup();
    serviceOnline = true;

    auto pos = resp.find("\r\n\r\n");
    return (pos != std::string::npos) ? resp.substr(pos + 4) : "";
#else
    return "";
#endif
}

void VoiceBridge::triggerVoiceTurn(EmergencySimulation& sim, NavigationGraph& nav, Scene& scene, int targetCharacter) {
    auto t0 = std::chrono::steady_clock::now();
    std::string stateJson = sim.buildSceneStateJSON(nav);
    std::string raw = httpPostLocal("/voice_turn", stateJson);
    if (raw.empty()) {
        lastStatus = "Servicio Python no disponible. Continuando en modo offline seguro.";
        return;
    }

    try {
        auto j = json::parse(raw);
        std::string transcript = j.value("transcript", "");
        bool simulated         = j.value("simulated", false);
        if (simulated && transcript.rfind("[SIMULADO]", 0) != 0) {
            transcript = "[SIMULADO] " + transcript;
        }

        std::vector<std::pair<std::string, std::string>> actions;
        if (j.contains("actions") && j["actions"].is_array() && !j["actions"].empty()) {
            for (const auto& item : j["actions"]) {
                actions.emplace_back(
                    item.value("intent", "desconocido"),
                    item.value("parameter", "")
                );
            }
        } else {
            actions.emplace_back(
                j.value("intent", "desconocido"),
                j.value("parameter", "")
            );
        }

        std::string combinedReply;
        for (size_t k = 0; k < actions.size(); ++k) {
            bool isLast = (k + 1 == actions.size());
            executeValidatedCommand(
                transcript,
                actions[k].first,
                actions[k].second,
                sim, nav, scene,
                isLast,
                targetCharacter
            );
            if (!combinedReply.empty()) combinedReply += " | ";
            combinedReply += lastStatus;
        }
        if (simulated && combinedReply.rfind("[SIMULADO]", 0) != 0) {
            combinedReply = "[SIMULADO] " + combinedReply;
        }
        lastStatus = combinedReply;

        auto t1 = std::chrono::steady_clock::now();
        if (!history.empty()) {
            history.back().latencyMs = std::chrono::duration<float, std::milli>(t1 - t0).count();
        }
    } catch (...) {
        lastStatus = "Error interpretando JSON del servicio STT/NLU.";
    }
}

void VoiceBridge::executeValidatedCommand(
    const std::string& transcript,
    const std::string& intent,
    const std::string& param,
    EmergencySimulation& sim,
    NavigationGraph& nav,
    Scene& scene,
    bool requestTTS,
    int targetCharacter)
{
    CommandExecutionLog log;
    log.transcript = transcript;
    log.intent = intent;
    log.parameter = param;

    std::vector<int> targetIndices;
    if (!sim.agents.empty()) {
        if (targetCharacter == 2) {
            for (int i = 0; i < (int)sim.agents.size(); ++i) targetIndices.push_back(i);
        } else {
            int idx = std::clamp(targetCharacter, 0, (int)sim.agents.size() - 1);
            targetIndices.push_back(idx);
        }
    }
    int leadIdx = targetIndices.empty() ? 0 : targetIndices.front();
    std::string actorLabel = (targetCharacter == 2)
        ? "Todos los personajes"
        : (sim.agents.empty() ? "Avatar" : sim.agents[leadIdx].avatar.name);

    std::string reply;
    bool valid = true;

    if (intent == "moverse") {
        int targetNode = nav.findNodeByLabel(param.empty() ? "Laboratorio" : param);
        if (targetNode < 0 || targetIndices.empty()) {
            valid = false;
            reply = "Comando rechazado: destino no encontrado en el plano del edificio.";
        } else {
            int trappedTargets = 0;
            for (int idx : targetIndices) {
                sim.commandMoveAgent(idx, targetNode, nav, AgentFSMState::EXPLORAR);
                if (sim.agents[idx].trapped) trappedTargets++;
            }
            if (trappedTargets == (int)targetIndices.size()) {
                reply = "[" + actorLabel + "] La ruta hacia " + nav.nodes[targetNode].label + " esta bloqueada.";
            } else {
                reply = "[" + actorLabel + "] Dirigiendose hacia " + nav.nodes[targetNode].label + ". Distancia calculada: "
                      + std::to_string((int)nav.computePathDistance(sim.agents[leadIdx].currentPath)) + " metros.";
            }
        }
    } else if (intent == "detenerse") {
        for (int idx : targetIndices) {
            sim.commandStopAgent(idx);
        }
        if (targetCharacter == 2) {
            reply = "Orden cancelada. Todos los personajes se detuvieron en su posicion actual.";
        } else if (!sim.agents.empty()) {
            auto p = sim.agents[leadIdx].avatar.position;
            reply = "[" + actorLabel + "] Orden cancelada. Detenido en X=" + std::to_string((int)p.x) + " Z=" + std::to_string((int)p.z) + ".";
        }
    } else if (intent == "seguir") {
        int farIdx = sim.findFarthestAgentFromExits(nav);
        // Si el personaje seleccionado ya es el mas alejado, elegir el siguiente mas alejado para evitar seguirse a si mismo
        if (targetIndices.size() == 1 && farIdx == leadIdx && sim.agents.size() > 1) {
            int mampara = nav.findNodeByLabel("Mampara_Vidrio_Salida");
            glm::vec3 exitPos = (mampara >= 0) ? nav.nodes[mampara].position : glm::vec3(22.15f, 6.6f, 0.0f);
            float maxD = -1.0f;
            for (int i = 0; i < (int)sim.agents.size(); ++i) {
                if (i == leadIdx) continue;
                float d = glm::distance(sim.agents[i].avatar.position, exitPos);
                if (d > maxD) { maxD = d; farIdx = i; }
            }
        }
        int targetNode = nav.findNearestNode(sim.agents[farIdx].avatar.position);
        for (int idx : targetIndices) {
            if (idx == farIdx) continue;
            sim.commandMoveAgent(idx, targetNode, nav, AgentFSMState::AUXILIAR);
        }
        reply = "[" + actorLabel + "] Acompanando a " + sim.agents[farIdx].avatar.name
              + ", el agente mas alejado de la Mampara de Vidrio, usando ruta optima A estrella.";
    } else if (intent == "inspeccionar") {
        sim.relocateAgentsOutsideObstacle("", nav, scene);

        std::string pLow = param;
        std::transform(pLow.begin(), pLow.end(), pLow.begin(),
                       [](unsigned char c) { return (char)std::tolower(c); });
        int requestedLab = (!pLow.empty() && pLow != "laboratorio") ? nav.findNodeByLabel(param) : -1;

        int chosenLabForLead = requestedLab;
        int movedCount = 0;
        const char* labCandidates[] = {"Laboratorio_A", "Laboratorio_Computo_Oeste", "Laboratorio_C"};

        for (int idx : targetIndices) {
            int labNode = requestedLab;
            if (labNode < 0 || (labNode >= 0 && nav.nodes[labNode].blocked)) {
                int startNode = nav.findNearestNode(sim.agents[idx].avatar.position);
                float bestDist = 1e9f;
                labNode = -1;
                for (const char* candLabel : labCandidates) {
                    int candId = nav.findNodeByLabel(candLabel);
                    if (candId < 0 || nav.nodes[candId].blocked) continue;
                    auto p = nav.computePathAStar(startNode, candId);
                    if (p.empty()) continue;
                    float d = nav.computePathDistance(p);
                    if (candId == startNode) d += 1000.0f;
                    if (d < bestDist) {
                        bestDist = d;
                        labNode = candId;
                    }
                }
            }
            if (labNode < 0) labNode = nav.findNodeByLabel("Laboratorio");
            if (idx == leadIdx) chosenLabForLead = labNode;

            if (labNode >= 0) {
                sim.running = true;
                auto& ag = sim.agents[idx];
                ag.evacuated = false;
                ag.trapped = false;
                ag.stuckTimer = 0.0f;
                ag.fsmState = AgentFSMState::EXPLORAR;
                ag.goalNode = labNode;
                sim.recalculatePath(idx, nav);
                if (!ag.trapped) movedCount++;
            }
        }

        if (chosenLabForLead >= 0 && !sim.agents.empty()) {
            if (movedCount > 0) {
                reply = "[" + actorLabel + "] Dirigiendose a " + nav.nodes[chosenLabForLead].label
                      + " para inspeccionar y verificar la Mampara de Vidrio (Salida Unica) ("
                      + std::to_string((int)nav.computePathDistance(sim.agents[leadIdx].currentPath)) + " m). "
                      + sim.compareRoutesReport(nav, chosenLabForLead);
            } else {
                reply = "[" + actorLabel + "] Ruta hacia " + nav.nodes[chosenLabForLead].label + " bloqueada. "
                      + sim.compareRoutesReport(nav, chosenLabForLead);
            }
        } else {
            valid = false;
            reply = "No se encontro un laboratorio disponible en el grafo del 3er piso.";
        }
    } else if (intent == "localizar") {
        int farIdx = sim.findFarthestAgentFromExits(nav);
        auto p = sim.agents[farIdx].avatar.position;
        reply = "Agente en mayor riesgo localizado: " + sim.agents[farIdx].avatar.name + " en posicion (" + std::to_string((int)p.x) + ", " + std::to_string((int)p.z) + ").";
    } else if (intent == "evacuar") {
        std::string pLow = param;
        std::transform(pLow.begin(), pLow.end(), pLow.begin(),
                       [](unsigned char c) { return (char)std::tolower(c); });
        if (pLow.find("mampara") != std::string::npos ||
            pLow.find("escalera") != std::string::npos ||
            pLow.find("acceso") != std::string::npos) {
            sim.reset(nav, scene);
            sim.scenario = EmergencyScenario::FIRE;
            sim.smokeDensity = 0.14f;
            sim.blackout = true;
            sim.emergencyLights = true;
            nav.setNodeHazardPenaltyByLabel("Pasillo_LabC", 18.0f);
            sim.applyDynamicBlock("Mampara_Vidrio_Salida", nav, scene, true);
            int cur = nav.findNearestNode(sim.agents[leadIdx].avatar.position);
            reply = "Incendio simulado en Acceso Principal (Mampara de Vidrio / Escalera 01). "
                  + sim.compareRoutesReport(nav, cur)
                  + ". Agentes atrapados: " + std::to_string(sim.metrics.trappedCount) + ".";
        } else if (pLow.find("pasillo") != std::string::npos) {
            sim.reset(nav, scene);
            sim.scenario = EmergencyScenario::FIRE;
            sim.smokeDensity = 0.14f;
            sim.blackout = true;
            sim.emergencyLights = true;
            sim.applyDynamicBlock(param, nav, scene, true);
            int cur = nav.findNearestNode(sim.agents[leadIdx].avatar.position);
            reply = "Incendio simulado en " + param + ". Evacuacion iniciada hacia la Mampara de Vidrio (Salida Unica). "
                  + sim.compareRoutesReport(nav, cur)
                  + ". Agentes atrapados: " + std::to_string(sim.metrics.trappedCount) + ".";
        } else {
            sim.triggerScenario(EmergencyScenario::FIRE, nav, scene);
            int cur = nav.findNearestNode(sim.agents[leadIdx].avatar.position);
            reply = "Incendio simulado en Laboratorio A (3er piso). Evacuacion iniciada hacia la Mampara de Vidrio (Salida Unica). "
                  + sim.compareRoutesReport(nav, cur)
                  + ". Agentes atrapados: " + std::to_string(sim.metrics.trappedCount) + ".";
        }
    } else if (intent == "bloquear_ruta") {
        std::string lbl = param.empty() ? "Pasillo_Centro" : param;
        sim.applyDynamicBlock(lbl, nav, scene, true);
        int cur = nav.findNearestNode(sim.agents[leadIdx].avatar.position);
        reply = "Ruta " + lbl + " bloqueada dinamicamente. Agentes reubicados fuera del obstaculo y rutas A estrella recalculadas hacia la Mampara de Vidrio (Salida Unica). "
              + sim.compareRoutesReport(nav, cur)
              + ". Atrapados: " + std::to_string(sim.metrics.trappedCount) + ".";
    } else if (intent == "activar_luces") {
        sim.blackout = true;
        sim.emergencyLights = true;
        reply = "Luces principales apagadas y luces de emergencia activadas. Visibilidad ambiental reducida de 28% a 5% con iluminacion focal de respaldo.";
    } else if (intent == "consultar_estado") {
        auto p = sim.agents[leadIdx].avatar.position;
        reply = "[" + actorLabel + "] Posicion actual: X=" + std::to_string((int)p.x) + ", Z=" + std::to_string((int)p.z)
              + ". Evacuados: " + std::to_string(sim.metrics.evacuatedCount)
              + " | Atrapados: " + std::to_string(sim.metrics.trappedCount)
              + " de " + std::to_string(sim.metrics.totalAgents) + ".";
    } else if (intent == "comparar_rutas") {
        int cur = nav.findNearestNode(sim.agents[leadIdx].avatar.position);
        reply = "[" + actorLabel + "] Estado hacia la Mampara de Vidrio (Salida Unica): " + sim.compareRoutesReport(nav, cur);
    } else {
        valid = false;
        reply = "Instruccion rechazada por validacion: intencion ambigua o fuera de las 10 permitidas.";
    }

    log.validated = valid;
    log.responseText = reply;
    history.push_back(log);
    lastStatus = reply;

    std::vector<VisemeCue> cues;
    bool audioPlayed = false;
    if (requestTTS) {
        json payload = {{"text", reply}};
        std::string ttsResp = httpPostLocal("/speak", payload.dump());
        if (!ttsResp.empty()) {
            try {
                auto j = json::parse(ttsResp);
                audioPlayed = j.value("audio_played", false);
                for (const auto& item : j["visemes"]) {
                    cues.push_back({item["viseme"].get<int>(), item["start"].get<float>(), item["end"].get<float>()});
                }
            } catch (...) {}
        }
    }

    if (cues.empty()) {
        float t = 0.0f;
        for (char ch : reply) {
            char c = (char)tolower(ch);
            int v = 0;
            if (c == 'a') v = 1;
            else if (c == 'e') v = 2;
            else if (c == 'i') v = 3;
            else if (c == 'o') v = 4;
            else if (c == 'u' || c == 'm' || c == 'p' || c == 'b') v = 5;
            if (v > 0) cues.push_back({v, t, t + 0.085f});
            t += 0.065f;
        }
    }
    if (!sim.agents.empty()) {
        sim.agents[leadIdx].avatar.setVisemeTimeline(cues, reply, audioPlayed);
    }
}
