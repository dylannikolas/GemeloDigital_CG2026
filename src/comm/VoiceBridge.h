#pragma once
#include <string>
#include <vector>
#include "../simulation/EmergencySim.h"
#include "../simulation/Navigation.h"
#include "../scene/Scene.h"

struct CommandExecutionLog {
    std::string transcript;
    std::string intent;
    std::string parameter;
    std::string responseText;
    bool validated = false;
    float latencyMs = 0.0f;
};

class VoiceBridge {
public:
    bool serviceOnline = false;
    std::string lastStatus = "Modo local listo (inicie python_service/server.py para voz)";
    std::vector<CommandExecutionLog> history;

    std::string httpPostLocal(const std::string& endpoint, const std::string& jsonBody);
    void triggerVoiceTurn(EmergencySimulation& sim, NavigationGraph& nav, Scene& scene, int targetCharacter = 0);

    void executeValidatedCommand(
        const std::string& transcript,
        const std::string& intent,
        const std::string& param,
        EmergencySimulation& sim,
        NavigationGraph& nav,
        Scene& scene,
        bool requestTTS = true,
        int targetCharacter = 0
    );
};
