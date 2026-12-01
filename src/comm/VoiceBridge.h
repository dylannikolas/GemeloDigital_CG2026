#pragma once
#include <string>
#include <future>
#include <chrono>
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
    std::string lastTranscript;
    std::string audioStatus;
    bool busy() const { return request.valid(); }
    void poll(EmergencySimulation& sim, NavigationGraph& nav, Scene& scene);
    void cancel(EmergencySimulation& sim);
    void repeatLastResponse(int targetCharacter);
    bool hasLastResponse() const { return !speechText.empty(); }
    ~VoiceBridge();
    std::string lastStatus = "Modo local listo (inicie python_service/server.py para voz)";
    std::vector<CommandExecutionLog> history;

    void triggerVoiceTurn(EmergencySimulation& sim, NavigationGraph& nav, Scene& scene,
                          int targetCharacter = 0, const std::string& typed = "");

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

private:
    static std::string httpPostLocal(const std::string& endpoint, const std::string& jsonBody);
    void beginRequest(const std::string& endpoint, const std::string& body);
    void requestSpeech(const std::string& text, int target);
    void stopAudio();
    std::future<std::string> request;
    std::chrono::steady_clock::time_point requestStart;
    bool awaitingSpeech = false;
    bool discard = false;
    int targetIndex = 0;
    std::string targetName;
    std::string speechText;
    std::string wavBytes;
};
