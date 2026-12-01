#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <algorithm>
#include <cmath>

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#include "renderer/Shader.h"
#include "renderer/Shaders.h"
#include "scene/Scene.h"
#include "camera/CameraSystem.h"
#include "math/PipelineInspector.h"
#include "simulation/Navigation.h"
#include "simulation/EmergencySim.h"
#include "comm/VoiceBridge.h"
#include "ui/GuiManager.h"

#ifdef _WIN32
extern "C" {
    __declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

static CameraSystem gCam;
static bool gMouseLook = false;
static double gLastX = 640.0, gLastY = 360.0;
static bool gFirstMouse = true;
static bool gRightClickPending = false;
static double gClickX = 0.0, gClickY = 0.0;

void cursorPosCallback(GLFWwindow*, double xpos, double ypos) {
    if (!gMouseLook) { gLastX = xpos; gLastY = ypos; return; }
    if (gFirstMouse) { gLastX = xpos; gLastY = ypos; gFirstMouse = false; }
    float dx = (float)(xpos - gLastX);
    float dy = (float)(gLastY - ypos);
    gLastX = xpos; gLastY = ypos;
    gCam.processMouse(dx, dy);
}

void mouseButtonCallback(GLFWwindow* win, int button, int action, int) {
    if (ImGui::GetIO().WantCaptureMouse) return;
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        gMouseLook = (action == GLFW_PRESS);
        if (gMouseLook) gFirstMouse = true;
    }
    if (button == GLFW_MOUSE_BUTTON_RIGHT && action == GLFW_PRESS) {
        glfwGetCursorPos(win, &gClickX, &gClickY);
        gRightClickPending = true;
    }
}

int main(int argc, char** argv) {
#ifdef _WIN32
    {
        namespace fs = std::filesystem;
        std::error_code ec;
        if (!fs::exists(fs::path("assets"), ec)) {
            char exePathBuf[4096] = {};
            DWORD len = GetModuleFileNameA(nullptr, exePathBuf, static_cast<DWORD>(sizeof(exePathBuf)));
            if (len > 0 && len < sizeof(exePathBuf)) {
                int wlen = MultiByteToWideChar(CP_ACP, 0, exePathBuf, -1, nullptr, 0);
                if (wlen > 0) {
                    std::wstring exePathW(static_cast<size_t>(wlen - 1), L'\0');
                    MultiByteToWideChar(CP_ACP, 0, exePathBuf, -1, exePathW.data(), wlen);
                    fs::path exeDir = fs::path(exePathW).parent_path();
                    fs::path parentDir = exeDir.parent_path();
                    fs::path targetDir;
                    if (fs::exists(exeDir / L"assets", ec)) {
                        targetDir = exeDir;
                    } else if (fs::exists(parentDir / L"assets", ec)) {
                        targetDir = parentDir;
                    }
                    if (!targetDir.empty()) {
                        fs::current_path(targetDir, ec);
                        if (!ec) {
                            const std::wstring& wdir = targetDir.native();
                            int u8len = WideCharToMultiByte(CP_UTF8, 0, wdir.c_str(), -1, nullptr, 0, nullptr, nullptr);
                            if (u8len > 0) {
                                std::string u8dir(static_cast<size_t>(u8len - 1), '\0');
                                WideCharToMultiByte(CP_UTF8, 0, wdir.c_str(), -1, u8dir.data(), u8len, nullptr, nullptr);
                                std::cout << "[Init] Directorio de trabajo fijado a: " << u8dir << std::endl;
                            }
                        }
                    }
                }
            }
        }
    }
#endif

    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) != "--self-test") continue;
        int failures = 0;
        auto check = [&](bool ok, const char* label) {
            std::cout << (ok ? "[OK] " : "[ERROR] ") << label << std::endl;
            if (!ok) ++failures;
        };
        NavigationGraph testNav;
        testNav.initDefaultGraph();
        Scene testScene;
        testScene.buildRealEnvironment();
        EmergencySimulation testSim;
        testSim.init(testNav);
        const int lab = testNav.findNodeByLabel("Laboratorio_A");
        const int exit = testNav.findNodeByLabel("Salida_Principal_Piso1");
        const int east = testNav.findNodeByLabel("Puerta_Este_LabA");
        const int west = testNav.findNodeByLabel("Puerta_Oeste_LabA");
        const auto contains = [](const std::vector<int>& path, int node) {
            return std::find(path.begin(), path.end(), node) != path.end();
        };
        auto primary = testNav.computePathAStar(lab, exit);
        auto secondary = testNav.computeAlternativePath(primary);
        check(contains(primary, east) && contains(secondary, west), "Dos rutas calculadas desde el Lab A");
        testSim.applyDynamicBlock("Puerta_Este_LabA", testNav, testScene, true);
        check(contains(testNav.computePathAStar(lab, exit), west), "Recalculo por la puerta oeste");
        for (int j = 0; j < 3600 && !testSim.agents[1].evacuated; ++j)
            testSim.stepFixed(1.0f / 60.0f, testNav, testScene);
        check(testSim.agents[1].evacuated, "El avatar del Lab A recorre la ruta oeste y evacua");
        testSim.applyDynamicBlock("Puerta_Oeste_LabA", testNav, testScene, true);
        check(testNav.computePathAStar(lab, exit).empty(), "Ambas puertas bloqueadas: sin ruta desde el Lab A");
        testSim.reset(testNav, testScene);
        testSim.applyDynamicBlock("Mampara_Vidrio_Salida", testNav, testScene, true);
        check(testNav.computePathAStar(lab, exit).empty(), "Mampara bloqueada: no se inventa una salida");
        const int center = testNav.findNodeByLabel("Pasillo_Centro");
        check(testSim.triggerFireAt(center, testNav, testScene) && testNav.nodes[center].blocked &&
              glm::distance(testSim.fireFocus, testNav.nodes[center].position) < 0.001f,
              "Foco de incendio parametrizable y bloqueado");
        PipelineInspector testInspector;
        glm::mat4 id(1.0f);
        auto projection = glm::perspective(glm::radians(60.0f), 1.0f, 0.1f, 20.0f);
        auto front = testInspector.evaluateVertex({0, 0, -3}, id, id, projection, 640, 480);
        auto back = testInspector.evaluateVertex({0, 0, 3}, id, id, projection, 640, 480);
        check(!front.isClipped && front.pWindow.x == 320.0f && front.pWindow.y == 240.0f,
              "Punto visible proyectado al centro");
        check(back.isClipped, "Punto detras de la camara recortado");
        const auto bind = ScanRig::bind(false);
        auto weights = ScanRig::weights({0.25f, 1.3f, 0.0f}, false, bind);
        float sumWeights = 0;
        for (float w : weights.weights) sumWeights += w;
        const auto neutral = ScanRig::palette(false, {});
        std::vector<glm::vec3> rotations(ScanRig::count, glm::vec3(0.0f));
        rotations[14].x = 30.0f;
        const auto animated = ScanRig::palette(false, rotations);
        const glm::vec4 sample(bind[16], 1.0f);
        check(std::abs(sumWeights - 1.0f) < 0.0001f &&
              glm::distance(neutral[16] * sample, sample) < 0.0001f &&
              glm::distance(animated[16] * sample, sample) > 0.02f,
              "Rig OBJ: pesos normalizados, bind neutro y jerarquia funcional");
        return failures == 0 ? 0 : 1;
    }

    // Modo batch headless: --export-all-scenarios (no altera el modo interactivo normal)
    bool exportAllScenarios = false;
    bool smokeRender = false;
    std::filesystem::path metricsOut = "metrics";
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--export-all-scenarios") exportAllScenarios = true;
        if (arg == "--smoke-render") smokeRender = true;
        if (arg.rfind("--metrics-dir=", 0) == 0 && arg.size() > 14) metricsOut = arg.substr(14);
    }
    if (exportAllScenarios) {
        std::cout << "=== [Batch] Exportacion automatica de metricas de los 4 escenarios ===" << std::endl;
        Scene batchScene;
        batchScene.buildRealEnvironment();

        NavigationGraph batchNav;
        batchNav.initDefaultGraph();

        EmergencySimulation batchSim;
        batchSim.init(batchNav);

        struct ScenarioSpec {
            const char* name;
            EmergencyScenario type;
            const char* csvPath;
        };
        const ScenarioSpec specs[4] = {
            {"Normal",     EmergencyScenario::NORMAL,     "metricas_normal.csv"},
            {"Incendio",   EmergencyScenario::FIRE,       "metricas_incendio.csv"},
            {"Sismo",      EmergencyScenario::EARTHQUAKE, "metricas_sismo.csv"},
            {"Congestion", EmergencyScenario::CONGESTION, "metricas_congestion.csv"}
        };

        const float FIXED_DT = 1.0f / 60.0f;
        const float MAX_SIM_SEC = 120.0f;
        const int MAX_STEPS = static_cast<int>(MAX_SIM_SEC / FIXED_DT);

        bool allOk = true;
        for (const auto& sp : specs) {
            batchSim.reset(batchNav, batchScene);
            batchSim.triggerScenario(sp.type, batchNav, batchScene);
            if (sp.type == EmergencyScenario::NORMAL) {
                // Evacuacion base sin obstaculos ni humo hacia la Mampara de Vidrio (Salida Unica)
                batchSim.commandEvacuateAll(batchNav);
            }

            for (int step = 0; step < MAX_STEPS; ++step) {
                batchSim.stepFixed(FIXED_DT, batchNav, batchScene);
                bool allDone = true;
                for (const auto& ag : batchSim.agents) {
                    if (!ag.evacuated && !ag.trapped) {
                        allDone = false;
                        break;
                    }
                }
                if (allDone) break;
            }

            const auto out = (metricsOut / sp.csvPath).string();
            bool ok = batchSim.exportMetricsCSV(out);
            if (!ok) allOk = false;
            std::cout << "[Batch] " << sp.name
                      << " -> " << out << (ok ? " [OK]" : " [ERROR]")
                      << " | Tiempo: " << batchSim.metrics.elapsedSec << "s"
                      << " | Evacuados: " << batchSim.metrics.evacuatedCount << "/" << batchSim.metrics.totalAgents
                      << " | Atrapados: " << batchSim.metrics.trappedCount
                      << " | Colisiones: " << batchSim.metrics.totalCollisions
                      << " | EsperaTot: " << batchSim.metrics.totalWaitTimeSec << "s"
                      << " | Congestion: " << batchSim.metrics.congestionEvents
                      << " | DistProm: " << batchSim.metrics.avgDistance << "m"
                      << std::endl;
        }
        std::cout << "=== [Batch] Finalizado " << (allOk ? "sin errores" : "con errores") << " ===" << std::endl;
        return allOk ? 0 : 1;
    }

    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    if (smokeRender) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    GLFWwindow* window = glfwCreateWindow(1366, 768, "Gemelo Digital Inteligente - CG 2026", nullptr, nullptr);
    if (!window) { glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    glfwSetCursorPosCallback(window, cursorPosCallback);
    glfwSetMouseButtonCallback(window, mouseButtonCallback);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::cerr << "Error inicializando GLEW\n";
        return -1;
    }

    std::cout << "[GPU] Vendor: " << glGetString(GL_VENDOR)
              << " | Renderer: " << glGetString(GL_RENDERER)
              << " | OpenGL: " << glGetString(GL_VERSION) << std::endl;

    glEnable(GL_DEPTH_TEST);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    if (smokeRender) ImGui::GetIO().IniFilename = nullptr;
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    Shader mainShader, lineShader, shadowShader;
    mainShader.compileFromSource(MAIN_VERTEX_SHADER, MAIN_FRAGMENT_SHADER);
    lineShader.compileFromSource(LINE_VERTEX_SHADER, LINE_FRAGMENT_SHADER);
    shadowShader.compileFromSource(SHADOW_VERTEX_SHADER, SHADOW_FRAGMENT_SHADER);

    // Shadow Map 2048x2048 para sombras suaves direccionales (PCF 3x3)
    const unsigned int SHADOW_WIDTH = 2048, SHADOW_HEIGHT = 2048;
    unsigned int depthMapFBO = 0, depthMap = 0;
    glGenFramebuffers(1, &depthMapFBO);
    glGenTextures(1, &depthMap);
    glBindTexture(GL_TEXTURE_2D, depthMap);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, SHADOW_WIDTH, SHADOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float borderColor[] = {1.0f, 1.0f, 1.0f, 1.0f};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

    glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthMap, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "[ShadowMap] ERROR: Framebuffer de sombras incompleto!" << std::endl;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    unsigned int lineVAO, lineVBO;
    glGenVertexArrays(1, &lineVAO);
    glGenBuffers(1, &lineVBO);
    glBindVertexArray(lineVAO);
    glBindBuffer(GL_ARRAY_BUFFER, lineVBO);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    Scene scene;
    scene.init();

    // Cargar avatar escaneado probando rutas relativas (raiz y build/) para avatar_tpose.obj y fallback 3DModel.obj
    auto fileExists = [](const std::string& p) {
        std::ifstream f(p);
        return f.good();
    };
    const std::pair<std::string, std::string> objCandidates[] = {
        {"assets/models/avatar_tpose.obj",    "assets/models/avatar_tpose.jpg"},
        {"../assets/models/avatar_tpose.obj", "../assets/models/avatar_tpose.jpg"},
        {"assets/models/3DModel.obj",         "assets/models/3DModel.jpg"},
        {"../assets/models/3DModel.obj",      "../assets/models/3DModel.jpg"}
    };
    bool objLoaded = false;
    for (const auto& [objP, texP] : objCandidates) {
        if (fileExists(objP)) {
            objLoaded = scene.loadCustomOBJ(objP, texP);
            if (objLoaded) break;
        }
    }
    if (!objLoaded) {
        scene.loadCustomOBJ("assets/models/avatar_tpose.obj", "assets/models/avatar_tpose.jpg");
    }

    // Cargar segundo avatar escaneado (sim.agents[1]) desde assets/models/avatar2.obj y avatar2.jpg
    const std::pair<std::string, std::string> obj2Candidates[] = {
        {"assets/models/avatar2.obj",    "assets/models/avatar2.jpg"},
        {"../assets/models/avatar2.obj", "../assets/models/avatar2.jpg"}
    };
    bool obj2Loaded = false;
    for (const auto& [objP, texP] : obj2Candidates) {
        if (fileExists(objP)) {
            obj2Loaded = scene.loadCustomOBJ2(objP, texP);
            if (obj2Loaded) break;
        }
    }
    if (!obj2Loaded) {
        scene.loadCustomOBJ2("assets/models/avatar2.obj", "assets/models/avatar2.jpg");
    }

    NavigationGraph nav;
    nav.initDefaultGraph();
    std::cout << "[Nav] Salida unica del 3er piso configurada en Mampara de Vidrio (Salida Unica) -> Escalera Principal -> Piso 1" << std::endl;

    EmergencySimulation sim;
    sim.init(nav);

    PipelineInspector inspector;
    VoiceBridge voice;
    GuiManager gui;
    DebugVisualFlags flags;
    flags.showAvatarSkeleton = false;
    if (scene.customOBJ.loaded) {
        flags.avatarYawOffsetDeg = scene.customOBJ.facesX ? -90.0f : 0.0f;
        if (!sim.agents.empty()) {
            scene.customOBJ.position = sim.agents[0].avatar.position;
            scene.customOBJ.rotationDeg.y = sim.agents[0].avatar.yawDeg + flags.avatarYawOffsetDeg;
        }
        scene.customOBJ.visible = !flags.showAvatarSkeleton;
    }
    if (scene.customOBJ2.loaded) {
        float yaw2Offset = scene.customOBJ2.facesX ? -90.0f : 0.0f;
        if (sim.agents.size() > 1) {
            scene.customOBJ2.position = sim.agents[1].avatar.position;
            scene.customOBJ2.rotationDeg.y = sim.agents[1].avatar.yawDeg + yaw2Offset;
        }
        scene.customOBJ2.visible = !flags.showAvatarSkeleton;
    }

    const float FIXED_DT = 1.0f / 60.0f;
    float accumulator = 0.0f;
    std::vector<glm::vec3> observedFrustum;
    int smokeFrames = 0;
    bool smokeOK = true;
    float lastTime = (float)glfwGetTime();
    float avatarWalkAmp = 0.0f;
    float avatarWalkPhase = 0.0f;
    float avatar2WalkAmp = 0.0f;
    float avatar2WalkPhase = 0.0f;

    while (!glfwWindowShouldClose(window)) {
        float now = (float)glfwGetTime();
        float frameDt = std::min(0.05f, now - lastTime);
        lastTime = now;
        accumulator += frameDt;

        glfwPollEvents();
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(window, true);

        if (!ImGui::GetIO().WantCaptureKeyboard) {
            // Cambio rapido de camara con teclas numericas: 1=Libre, 2=Primera Persona, 3=Tercera Persona
            if (glfwGetKey(window, GLFW_KEY_1) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_KP_1) == GLFW_PRESS) {
                gCam.setMode(CameraMode::FREE);
            } else if (glfwGetKey(window, GLFW_KEY_2) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_KP_2) == GLFW_PRESS) {
                gCam.setMode(CameraMode::FIRST_PERSON);
            } else if (glfwGetKey(window, GLFW_KEY_3) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_KP_3) == GLFW_PRESS) {
                gCam.setMode(CameraMode::FOLLOW);
            }

            int dir = 0;
            if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) dir |= 1;
            if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) dir |= 2;
            if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) dir |= 4;
            if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) dir |= 8;
            if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) dir |= 16;
            if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) dir |= 32;
            gCam.processKeyboard(dir, frameDt);
        }

        voice.poll(sim, nav, scene);
        while (accumulator >= FIXED_DT) {
            sim.stepFixed(FIXED_DT, nav, scene);
            accumulator -= FIXED_DT;
        }

        // Animacion sutil de llamas cuando el foco de incendio en Laboratorio A esta activo
        if (sim.scenario == EmergencyScenario::FIRE) {
            for (auto& obj : scene.objects) {
                if (!obj.active) continue;
                if (obj.name == "Foco_Incendio_LabA_Llama1") {
                    float f = 1.0f + 0.16f * std::sin(now * 11.5f);
                    obj.scale = {0.90f * (0.95f + 0.08f * std::cos(now * 9.0f)), 1.05f * f, 0.90f * (0.95f + 0.08f * std::sin(now * 8.0f))};
                } else if (obj.name == "Foco_Incendio_LabA_Llama2") {
                    float f = 1.0f + 0.18f * std::cos(now * 13.0f + 1.2f);
                    obj.scale = {0.80f * (0.94f + 0.09f * std::sin(now * 10.0f)), 1.20f * f, 0.80f * (0.94f + 0.09f * std::cos(now * 7.5f))};
                }
            }
        }

        int vpW, vpH;
        glfwGetFramebufferSize(window, &vpW, &vpH);
        if (vpW == 0 || vpH == 0) continue;
        glViewport(0, 0, vpW, vpH);
        float aspect = (float)vpW / (float)vpH;

        int camAgentIdx = (flags.activeCharacterTarget == 1 && sim.agents.size() > 1) ? 1 : 0;
        glm::vec3 inspectPos(0.0f);
        for (const auto& o : scene.objects) if (o.id == flags.selectedObjectId) inspectPos = o.position;
        gCam.shakeIntensity = (sim.quakeTimer > 0.0f) ? 0.09f : 0.0f;
        gCam.update(sim.agents[camAgentIdx].avatar.position, sim.agents[camAgentIdx].avatar.getForward(), inspectPos, now);

        glm::mat4 V = gCam.getViewMatrix();
        glm::mat4 P = gCam.getProjectionMatrix(aspect);

        if (gRightClickPending) {
            gRightClickPending = false;
            int winW = 0, winH = 0;
            glfwGetWindowSize(window, &winW, &winH);
            auto hit = inspector.pickFromWindowClick(
                float(gClickX) * vpW / std::max(1, winW),
                float(gClickY) * vpH / std::max(1, winH), vpW, vpH, V, P, scene);
            if (hit.hit) flags.selectedObjectId = hit.objectId;
        }

        auto updateWalkCycle = [&](const AgentEntity& ag, float& walkAmp, float& walkPhase) {
            bool hasActivePath = !ag.currentPath.empty() && ag.pathStep < (int)ag.currentPath.size();
            bool hasRealMovement = (ag.lastStepDisplacement >= 0.0025f) && (ag.currentSpeed >= 0.15f);
            bool isWalking = hasActivePath && hasRealMovement && (ag.avatar.animState == AvatarAnimState::WALK);
            const float TWO_PI = 6.2831853f;
            const float PI     = 3.1415926f;

            float speedRatio = isWalking
                ? std::clamp(ag.currentSpeed / std::max(0.5f, ag.avatar.speed), 0.25f, 1.0f)
                : 0.0f;

            if (isWalking) {
                float blendUp = std::min(1.0f, frameDt * 8.0f);
                walkAmp += (speedRatio - walkAmp) * blendUp;
                walkPhase = std::fmod(walkPhase + frameDt * (5.2f + 2.5f * walkAmp), TWO_PI);
            } else {
                // Transicion suave al frenar: interpolar walkAmp -> 0 y regresar suavemente las piernas a reposo
                float blendDown = std::min(1.0f, frameDt * 7.5f);
                walkAmp += (0.0f - walkAmp) * blendDown;
                float phaseErr = (walkPhase > PI) ? (TWO_PI - walkPhase) : -walkPhase;
                walkPhase = std::fmod(walkPhase + phaseErr * blendDown + TWO_PI, TWO_PI);
                if (walkAmp < 0.005f) {
                    walkAmp = 0.0f;
                    walkPhase = 0.0f;
                }
            }
        };

        const auto updateScanRig = [&](LoadedOBJMesh& mesh, const Avatar& avatar) {
            mesh.useRig = flags.scanRig || smokeRender;
            if (!mesh.useRig) return;
            std::vector<glm::vec3> angles;
            angles.reserve(avatar.skeleton.size());
            for (const auto& joint : avatar.skeleton) angles.push_back(joint.localRotationDeg);
            mesh.bones = ScanRig::palette(mesh.facesX, angles);
            mesh.viseme = avatar.currentViseme;
            mesh.visemeWeight = avatar.currentVisemeWeight;
        };
        const bool hideSelfFirstPerson = (gCam.mode == CameraMode::FIRST_PERSON);
        if (!sim.agents.empty()) {
            const auto& ag0 = sim.agents[0];
            updateWalkCycle(ag0, avatarWalkAmp, avatarWalkPhase);
            if (scene.customOBJ.loaded) {
                scene.customOBJ.position = ag0.avatar.position;
                scene.customOBJ.rotationDeg.y = ag0.avatar.yawDeg + flags.avatarYawOffsetDeg;
                scene.customOBJ.visible = !flags.showAvatarSkeleton && !(hideSelfFirstPerson && camAgentIdx == 0);
                scene.customOBJ.walkPhase = avatarWalkPhase;
                scene.customOBJ.walkAmp = avatarWalkAmp;
                updateScanRig(scene.customOBJ, ag0.avatar);
            }
        }

        if (sim.agents.size() > 1) {
            const auto& ag1 = sim.agents[1];
            updateWalkCycle(ag1, avatar2WalkAmp, avatar2WalkPhase);
            if (scene.customOBJ2.loaded) {
                float yaw2Offset = scene.customOBJ2.facesX ? -90.0f : 0.0f;
                scene.customOBJ2.position = ag1.avatar.position;
                scene.customOBJ2.rotationDeg.y = ag1.avatar.yawDeg + yaw2Offset;
                scene.customOBJ2.visible = !flags.showAvatarSkeleton && !(hideSelfFirstPerson && camAgentIdx == 1);
                scene.customOBJ2.walkPhase = avatar2WalkPhase;
                scene.customOBJ2.walkAmp = avatar2WalkAmp;
                updateScanRig(scene.customOBJ2, ag1.avatar);
            }
        }

        // 1. Pase de Sombras (Shadow Mapping 2048x2048 desde la luz direccional)
        glm::vec3 dirLightDir = glm::normalize(glm::vec3(-0.35f, -1.0f, -0.30f));
        glm::vec3 shadowCenter(0.0f, 4.5f, 0.0f);
        glm::vec3 lightPos = shadowCenter - dirLightDir * 35.0f;
        glm::mat4 lightView = glm::lookAt(lightPos, shadowCenter, glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 lightProj = glm::ortho(-34.0f, 34.0f, -24.0f, 24.0f, 1.0f, 85.0f);
        glm::mat4 lightSpaceMatrix = lightProj * lightView;

        glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
        glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
        glClear(GL_DEPTH_BUFFER_BIT);
        shadowShader.use();
        shadowShader.setMat4("lightSpaceMatrix", lightSpaceMatrix);
        shadowShader.setBool("uMeshFacesX", scene.customOBJ.facesX);
        shadowShader.setFloat("uWalkPhase", avatarWalkPhase);
        shadowShader.setFloat("uWalkAmp", avatarWalkAmp);
        shadowShader.setFloat("uTimeSec", now);
        shadowShader.setBool("uAnimateAvatar", false);
        scene.renderDepth(shadowShader);
        for (size_t i = 0; i < sim.agents.size(); ++i) {
            if (i == 0 && scene.customOBJ.loaded && !flags.showAvatarSkeleton) {
                continue;
            }
            if (i == 1 && scene.customOBJ2.loaded && !flags.showAvatarSkeleton) {
                continue;
            }
            sim.agents[i].avatar.renderDepth(shadowShader, scene.cubeVAO);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        // 2. Pase Principal con Iluminacion Hemisferica, PCF 3x3, Materiales Procedurales, ACES y Gamma
        glViewport(0, 0, vpW, vpH);
        glClearColor(sim.blackout ? 0.02f : 0.16f, sim.blackout ? 0.02f : 0.22f, sim.blackout ? 0.04f : 0.30f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        mainShader.use();
        mainShader.setMat4("view", V);
        mainShader.setMat4("projection", P);
        mainShader.setMat4("lightSpaceMatrix", lightSpaceMatrix);
        mainShader.setVec3("viewPos", gCam.position);
        mainShader.setBool("blackoutMode", sim.blackout);
        mainShader.setBool("emergencyLightsOn", sim.emergencyLights);
        mainShader.setFloat("timeSec", now);
        mainShader.setFloat("smokeDensity", sim.smokeDensity);
        mainShader.setFloat("shininess", 24.0f);
        mainShader.setFloat("specularStrength", 0.06f);
        mainShader.setFloat("uAlpha", 1.0f);
        mainShader.setVec2("uUVScale", glm::vec2(1.0f, 1.0f));
        mainShader.setBool("uAnimateAvatar", false);
        mainShader.setBool("uMeshFacesX", scene.customOBJ.facesX);
        mainShader.setFloat("uWalkPhase", avatarWalkPhase);
        mainShader.setFloat("uWalkAmp", avatarWalkAmp);
        mainShader.setFloat("uTimeSec", now);

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, depthMap);
        mainShader.setInt("shadowMap", 1);

        mainShader.setVec3("dirLightDir", dirLightDir);
        mainShader.setVec3("dirLightColor", glm::vec3(0.95f, 0.93f, 0.88f));

        glm::vec3 pPos[10] = {
            {-16.0f, 9.4f, 0.0f},
            { -5.0f, 9.4f, 0.0f},
            {  6.0f, 9.4f, 0.0f},
            { 17.0f, 9.4f, 0.0f},
            { 25.5f, 5.0f, 0.0f},
            { 25.5f, 2.0f, 0.0f},
            { 16.0f, 5.9f, 0.0f},
            {  4.0f, 5.9f, 0.0f},
            { -8.0f, 5.9f, 0.0f},
            {-18.5f, 5.9f, 0.0f}
        };
        for (int i = 0; i < 10; ++i) {
            std::string pre = "pointLights[" + std::to_string(i) + "].";
            mainShader.setVec3(pre + "position", pPos[i]);
            glm::vec3 col = sim.blackout ? (i % 2 == 0 ? glm::vec3(1.0f, 0.15f, 0.1f) : glm::vec3(0.1f, 0.95f, 0.3f))
                                         : ((i < 4) ? glm::vec3(0.96f, 0.95f, 0.92f) : glm::vec3(0.90f, 0.88f, 0.82f));
            mainShader.setVec3(pre + "color", col);
            mainShader.setFloat(pre + "constant", 1.0f);
            mainShader.setFloat(pre + "linear", (i < 4) ? 0.045f : ((i == 4 || i == 5) ? 0.07f : 0.09f));
            mainShader.setFloat(pre + "quadratic", (i < 4) ? 0.008f : ((i == 4 || i == 5) ? 0.017f : 0.032f));
            mainShader.setBool(pre + "active", !sim.blackout || sim.emergencyLights);
        }

        mainShader.setVec3("spotLight.position", gCam.position);
        mainShader.setVec3("spotLight.direction", gCam.front);
        mainShader.setFloat("spotLight.cutOff", glm::cos(glm::radians(14.0f)));
        mainShader.setFloat("spotLight.outerCutOff", glm::cos(glm::radians(22.0f)));
        mainShader.setVec3("spotLight.color", glm::vec3(1.0f, 0.98f, 0.9f));
        mainShader.setBool("spotLight.active", flags.spotLightOn || sim.blackout);

        scene.render(mainShader, flags.selectedObjectId);
        for (size_t i = 0; i < sim.agents.size(); ++i) {
            if (hideSelfFirstPerson && (int)i == camAgentIdx) {
                continue;
            }
            if (i == 0 && scene.customOBJ.loaded && !flags.showAvatarSkeleton) {
                continue;
            }
            if (i == 1 && scene.customOBJ2.loaded && !flags.showAvatarSkeleton) {
                continue;
            }
            sim.agents[i].avatar.render(mainShader, scene.cubeVAO);
        }

        lineShader.use();
        lineShader.setMat4("view", V);
        lineShader.setMat4("projection", P);

        if (flags.showNavGraph) {
            nav.renderGraph(lineShader, lineVAO, lineVBO, sim.agents[camAgentIdx].currentPath);
        }
        if (flags.showNormals) {
            scene.renderDebugNormals(lineShader, lineVAO, lineVBO);
        }
        if (flags.showTangents)
            scene.renderDebugTangents(lineShader, lineVAO, lineVBO, flags.selectedObjectId);
        if (flags.showFrustum) {
            if (!flags.freezeFrustum || observedFrustum.empty())
                observedFrustum = gCam.getFrustumLines(aspect);
            const auto& fLines = observedFrustum;
            glBindVertexArray(lineVAO);
            glBindBuffer(GL_ARRAY_BUFFER, lineVBO);
            glBufferData(GL_ARRAY_BUFFER, fLines.size() * sizeof(glm::vec3), fLines.data(), GL_DYNAMIC_DRAW);
            lineShader.setVec3("lineColor", {0.15f, 1.0f, 0.25f});
            glDrawArrays(GL_LINES, 0, 8);
            lineShader.setVec3("lineColor", {1.0f, 0.2f, 0.2f});
            glDrawArrays(GL_LINES, 8, 8);
            lineShader.setVec3("lineColor", {1.0f, 0.9f, 0.1f});
            glDrawArrays(GL_LINES, 16, 8);
        }
        inspector.renderGizmoAndRay(lineShader, lineVAO, lineVBO, scene, flags.selectedObjectId);

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        gui.renderPanels(gCam, inspector, scene, sim, nav, voice, flags, vpW, vpH);
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
        if (smokeRender) {
            for (GLenum err = glGetError(); err != GL_NO_ERROR; err = glGetError()) {
                std::cerr << "Error OpenGL: " << err << std::endl;
                smokeOK = false;
            }
            if (++smokeFrames >= 8) glfwSetWindowShouldClose(window, true);
        }
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwTerminate();
    if (smokeRender) {
        std::cout << (smokeOK && smokeFrames == 8 ? "[OK]" : "[ERROR]") << " Render OpenGL: " << smokeFrames << " fotogramas." << std::endl;
        return smokeOK && smokeFrames == 8 ? 0 : 1;
    }
    return 0;
}
