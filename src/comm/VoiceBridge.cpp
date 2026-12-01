#include "VoiceBridge.h"
#include <nlohmann/json.hpp>
#include <chrono>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <cctype>
#include <thread>
#include <cmath>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <mmsystem.h>
#endif

using json = nlohmann::json;

std::string VoiceBridge::httpPostLocal(const std::string& endpoint, const std::string& jsonBody) {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return "";

    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) { WSACleanup(); return ""; }

    DWORD timeout = 27000;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char*)&timeout, sizeof(timeout));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8765);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    if (connect(sock, (sockaddr*)&addr, sizeof(addr)) != 0) {
        closesocket(sock);
        WSACleanup();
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
    size_t sent = 0;
    while (sent < reqStr.size()) {
        int n = send(sock, reqStr.data() + sent, int(reqStr.size() - sent), 0);
        if (n <= 0) { closesocket(sock); WSACleanup(); return ""; }
        sent += size_t(n);
    }

    std::string resp;
    char buf[4096];
    int n = 0;
    while ((n = recv(sock, buf, sizeof(buf) - 1, 0)) > 0) {
        buf[n] = '\0';
        resp.append(buf, size_t(n));
        if (resp.size() > 6 * 1024 * 1024) { closesocket(sock); WSACleanup(); return ""; }
    }

    closesocket(sock);
    WSACleanup();

    auto pos = resp.find("\r\n\r\n");
    return (pos != std::string::npos) ? resp.substr(pos + 4) : "";
#else
    return "";
#endif
}

VoiceBridge::~VoiceBridge() { stopAudio(); }

void VoiceBridge::stopAudio() {
#ifdef _WIN32
    if (!wavBytes.empty()) PlaySoundA(nullptr, nullptr, 0);
#endif
    wavBytes.clear();
}

void VoiceBridge::beginRequest(const std::string& endpoint, const std::string& body) {
    discard = false;
    requestStart = std::chrono::steady_clock::now();
    std::packaged_task<std::string()> task([endpoint, body] { return httpPostLocal(endpoint, body); });
    request = task.get_future();
    std::thread(std::move(task)).detach();
}

void VoiceBridge::cancel(EmergencySimulation& sim) {
    if (busy()) discard = true;
    stopAudio();
    for (auto& ag : sim.agents) ag.avatar.setVisemeTimeline({}, ag.avatar.lastSpokenText);
    lastStatus = "Turno cancelado. No se aplicara una transcripcion pendiente.";
    audioStatus.clear();
}

void VoiceBridge::requestSpeech(const std::string& text, int target) {
    if (busy() || text.empty()) return;
    stopAudio();
    targetIndex = target;
    awaitingSpeech = true;
    speechText = text;
    audioStatus = "Preparando respuesta audible...";
    beginRequest("/speak", json{{"text", text}}.dump());
}

void VoiceBridge::repeatLastResponse(int targetCharacter) {
    if (hasLastResponse()) requestSpeech(speechText, targetCharacter == 2 ? 0 : targetCharacter);
}

void VoiceBridge::triggerVoiceTurn(EmergencySimulation& sim, NavigationGraph& nav, Scene&,
                                   int targetCharacter, const std::string& typed) {
    if (busy() || sim.agents.empty()) return;
    stopAudio();
    for (auto& ag : sim.agents) ag.avatar.setVisemeTimeline({}, ag.avatar.lastSpokenText);
    targetIndex = targetCharacter;
    targetName = targetIndex == 2 ? "" : sim.agents.at(targetIndex).avatar.name;
    awaitingSpeech = false;
    lastTranscript.clear();
    audioStatus.clear();
    lastStatus = typed.empty() ? "Escuchando. La simulacion sigue activa." : "Interpretando texto...";
    auto payload = json::parse(sim.buildSceneStateJSON(nav));
    payload["target_avatar"] = targetName.empty() ? "Todos" : targetName;
    if (targetIndex != 2) {
        const auto& p = sim.agents[targetIndex].avatar.position;
        payload["avatar_pos"] = {p.x, p.y, p.z};
    }
    if (!typed.empty()) payload["text"] = typed;
    beginRequest(typed.empty() ? "/voice_turn" : "/interpret", payload.dump());
}

void VoiceBridge::poll(EmergencySimulation& sim, NavigationGraph& nav, Scene& scene) {
    if (!busy() || request.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready) return;
    try {
        auto raw = request.get();
        if (discard) return;
        if (raw.empty()) {
            if (awaitingSpeech) audioStatus = "Sintesis no disponible. La respuesta queda en texto.";
            else lastStatus = "Servicio de voz no disponible. Usa los controles locales.";
            return;
        }
        const auto j = json::parse(raw);
        if (awaitingSpeech) {
            const std::string hex = j.value("audio", "");
            if (hex.size() < 88 || hex.size() % 2 || hex.size() > 5 * 1024 * 1024 ||
                hex.substr(0, 8) != "52494646" || hex.substr(16, 8) != "57415645") {
                audioStatus = "No hay audio WAV valido. La respuesta queda en texto.";
                return;
            }
            auto digit = [](char c) -> int {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                return -1;
            };
            std::string bytes(hex.size() / 2, '\0');
            for (size_t i = 0; i < bytes.size(); ++i) {
                int hi = digit(hex[i * 2]), lo = digit(hex[i * 2 + 1]);
                if (hi < 0 || lo < 0) throw std::runtime_error("Audio mal formado");
                bytes[i] = static_cast<char>(hi * 16 + lo);
            }
            std::vector<VisemeCue> cues;
            for (const auto& item : j.at("visemes")) {
                int id = item.at("viseme").get<int>();
                float start = item.at("start").get<float>(), end = item.at("end").get<float>();
                if (id >= 0 && id <= 7 && std::isfinite(start) && std::isfinite(end) && start >= 0 && end > start)
                    cues.push_back({id, start, end});
            }
#ifdef _WIN32
            wavBytes = std::move(bytes);
            if (!PlaySoundA(wavBytes.data(), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT)) {
                wavBytes.clear();
                audioStatus = "El dispositivo de audio no acepto la reproduccion.";
                return;
            }
            audioStatus = cues.empty() ? "Audio listo (sin marcas de visemas)." :
                          "Audio y visemas reproducidos con el mismo reloj.";
            if (targetIndex >= 0 && targetIndex < int(sim.agents.size()))
                sim.agents[targetIndex].avatar.setVisemeTimeline(cues, speechText, true);
#endif
            return;
        }

        lastTranscript = j.value("transcript", "");
        if (j.value("simulated", false) || lastTranscript.empty()) {
            lastStatus = "No se ejecuto ninguna accion. STT: " +
                         j.value("stt_status", std::string("sin_transcripcion")) + ".";
            return;
        }
        if (targetIndex != 2 && (targetIndex < 0 || targetIndex >= int(sim.agents.size()) ||
            sim.agents[targetIndex].avatar.name != targetName)) {
            lastStatus = "Cambio el avatar activo del turno. Repite la orden.";
            return;
        }
        const auto& actions = j.at("actions");
        if (!actions.is_array() || actions.empty() || actions.size() > 8)
            throw std::runtime_error("Lista de acciones invalida");
        std::vector<std::pair<std::string, std::string>> checked;
        for (const auto& item : actions) {
            if (!item.is_object()) throw std::runtime_error("Accion invalida");
            auto action = item.at("intent").get<std::string>();
            auto parameter = item.at("parameter").get<std::string>();
            if (action.size() > 40 || parameter.size() > 100) throw std::runtime_error("Accion demasiado larga");
            checked.emplace_back(action, parameter);
        }
        std::string reply;
        auto started = requestStart;
        for (const auto& action : checked) {
            executeValidatedCommand(lastTranscript, action.first, action.second, sim, nav, scene, false, targetIndex);
            history.back().latencyMs = std::chrono::duration<float, std::milli>(
                std::chrono::steady_clock::now() - started).count();
            if (!reply.empty()) reply += " ";
            reply += lastStatus;
        }
        lastStatus = reply + " [Interpretacion: " + j.value("interpreter", "reglas") + "]";
        if (j.contains("post_capture_ms") && j["post_capture_ms"].is_number())
            lastStatus += " [Servidor STT/NLU tras la captura: " +
                          std::to_string(int(j["post_capture_ms"].get<float>())) + " ms]";
        requestSpeech(reply, targetIndex == 2 ? 0 : targetIndex);
    } catch (const std::exception&) {
        if (awaitingSpeech) audioStatus = "Respuesta de audio invalida.";
        else lastStatus = "Respuesta de voz invalida. Usa los controles locales.";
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
        std::string normalized = transcript;
        std::transform(normalized.begin(), normalized.end(), normalized.begin(),
                       [](unsigned char c) { return (char)std::tolower(c); });
        bool fire = normalized.find("incendio") != std::string::npos ||
                    normalized.find("fuego") != std::string::npos || normalized.find("llamas") != std::string::npos;
        if (normalized.find("sin incendio") != std::string::npos ||
            normalized.find("sin fuego") != std::string::npos) fire = false;
        const int node = param.empty() ? -1 : nav.findNodeByLabel(param);
        if (fire && !sim.triggerFireAt(node, nav, scene)) {
            valid = false;
            reply = "Indica un nodo valido donde iniciar el incendio.";
        } else {
            if (!fire) sim.commandEvacuateAll(nav);
            int cur = nav.findNearestNode(sim.agents[leadIdx].avatar.position);
            reply = fire ? ("Incendio simulado en " + nav.nodes[node].label + ". ") : "Evacuacion iniciada. ";
            reply += sim.compareRoutesReport(nav, cur);
            reply += " Agentes sin ruta al iniciar la orden: " + std::to_string(sim.metrics.trappedCount) + ".";
        }
    } else if (intent == "bloquear_ruta" && (param == "Pasillo_Centro" || param == "Mampara_Vidrio_Salida" ||
               param == "Escalera_01_Piso3" || param == "Puerta_Este_LabA" || param == "Puerta_Oeste_LabA")) {
        const std::string& lbl = param;
        sim.applyDynamicBlock(lbl, nav, scene, true);
        int cur = nav.findNearestNode(sim.agents[leadIdx].avatar.position);
        reply = "Ruta " + lbl + " bloqueada dinamicamente. Agentes reubicados fuera del obstaculo y rutas A estrella recalculadas hacia la Mampara de Vidrio (Salida Unica). "
              + sim.compareRoutesReport(nav, cur)
              + ". Atrapados: " + std::to_string(sim.metrics.trappedCount) + ".";
    } else if (intent == "activar_luces") {
        std::string normalized = transcript;
        std::transform(normalized.begin(), normalized.end(), normalized.begin(),
                       [](unsigned char c) { return (char)std::tolower(c); });
        if (normalized.find("activa las luces principales") != std::string::npos ||
            normalized.find("enciende las luces principales") != std::string::npos) {
            sim.blackout = false;
            reply = "Se restauro la iluminacion principal.";
        } else {
            if (normalized.find("apaga") != std::string::npos || normalized.find("apagon") != std::string::npos)
                sim.blackout = true;
            sim.emergencyLights = true;
            reply = sim.blackout ? "Luces principales apagadas y luces de emergencia activadas."
                                 : "Luces de emergencia activadas; la iluminacion principal sigue activa.";
        }
        reply += " No se ha medido una distancia de visibilidad.";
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

    if (requestTTS) requestSpeech(reply, leadIdx);
}
