#include "GuiManager.h"
#include "imgui.h"
#include <glm/gtc/type_ptr.hpp>

void GuiManager::renderPanels(
    CameraSystem& cam,
    PipelineInspector& inspector,
    Scene& scene,
    EmergencySimulation& sim,
    NavigationGraph& nav,
    VoiceBridge& voice,
    DebugVisualFlags& flags,
    int vpW, int vpH)
{
    const char* charNames[] = {"Avatar 1 (Dylan)", "Avatar 2 (Lab A)", "Todos"};
    const char* camNames[] = {
        "Libre (WASD) [Tecla 1]",
        "Orbital",
        "Tercera Persona / Seguimiento [Tecla 3]",
        "Cenital",
        "Inspeccion",
        "Primera Persona [Tecla 2]"
    };

    ImGui::Begin("Gemelo Digital - Control y Simulacion");
    ImGui::Text("FPS: %.1f | Agentes: %d | Evacuados: %d | Atrapados: %d",
        ImGui::GetIO().Framerate, sim.metrics.totalAgents, sim.metrics.evacuatedCount, sim.metrics.trappedCount);
    ImGui::TextColored({0.45f, 0.90f, 1.0f, 1.0f}, "Camara: %s", camNames[(int)cam.mode]);
    ImGui::TextColored({0.95f, 0.85f, 0.35f, 1.0f}, "Personaje activo: %s", charNames[flags.activeCharacterTarget]);
    ImGui::Combo("Seleccionar Personaje", &flags.activeCharacterTarget, charNames, 3);
    ImGui::TextDisabled("Atajos camara: [1] Libre | [2] Primera Persona | [3] Tercera Persona");
    ImGui::Separator();

    if (ImGui::CollapsingHeader("1. Camaras y Proyeccion", ImGuiTreeNodeFlags_DefaultOpen)) {
        int cIdx = (int)cam.mode;
        if (ImGui::Combo("Tipo Camara", &cIdx, camNames, 6)) cam.setMode((CameraMode)cIdx);

        const char* projNames[] = {"Perspectiva", "Ortografica"};
        int pIdx = (int)cam.projMode;
        if (ImGui::Combo("Proyeccion", &pIdx, projNames, 2)) cam.projMode = (ProjectionMode)pIdx;

        ImGui::SliderFloat("FOV (deg)", &cam.fovDeg, 20.0f, 95.0f);
        ImGui::SliderFloat("Near", &cam.nearPlane, 0.05f, 5.0f);
        ImGui::SliderFloat("Far", &cam.farPlane, 15.0f, 150.0f);
        ImGui::Checkbox("Visualizar Frustum", &flags.showFrustum);
        ImGui::SameLine();
        ImGui::Checkbox("Normales", &flags.showNormals);
        ImGui::Checkbox("Grafo A*", &flags.showNavGraph);
    }

    if (ImGui::CollapsingHeader("2. Iluminacion Dinamica", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Modo Apagon (Blackout)", &sim.blackout);
        ImGui::Checkbox("Luces de Emergencia", &sim.emergencyLights);
        ImGui::Checkbox("Luz Focal (Linterna)", &flags.spotLightOn);
        ImGui::SliderFloat("Densidad Humo", &sim.smokeDensity, 0.0f, 0.20f);
    }

    if (ImGui::CollapsingHeader("3. Escenarios de Emergencia y Metricas", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ImGui::Button("Normal")) sim.triggerScenario(EmergencyScenario::NORMAL, nav, scene);
        ImGui::SameLine();
        if (ImGui::Button("Incendio")) sim.triggerScenario(EmergencyScenario::FIRE, nav, scene);
        ImGui::SameLine();
        if (ImGui::Button("Sismo")) sim.triggerScenario(EmergencyScenario::EARTHQUAKE, nav, scene);
        ImGui::SameLine();
        if (ImGui::Button("Congestion")) sim.triggerScenario(EmergencyScenario::CONGESTION, nav, scene);

        if (ImGui::Button("Bloquear Mampara / Escalera 01")) {
            sim.applyDynamicBlock("Mampara_Vidrio_Salida", nav, scene, true);
        }
        ImGui::SameLine();
        if (ImGui::Button("Bloquear Pasillo Centro")) {
            sim.applyDynamicBlock("Pasillo_Centro", nav, scene, true);
        }
        if (ImGui::Button("Exportar CSV")) {
            sim.exportMetricsCSV("exports/metrics_export.csv");
        }
        ImGui::Text("Tiempo: %.1fs | Colisiones: %d | Congestion: %d | Dist Prom: %.1fm",
            sim.metrics.elapsedSec, sim.metrics.totalCollisions, sim.metrics.congestionEvents, sim.metrics.avgDistance);
    }

    if (ImGui::CollapsingHeader("4. Avatar y Sincronizacion Labial", ImGuiTreeNodeFlags_DefaultOpen)) {
        auto& av = sim.agents[0].avatar;
        ImGui::Checkbox("Mostrar Esqueleto 23 Articulaciones / Malla Escaneada", &flags.showAvatarSkeleton);
        std::string vistaLabel = (scene.customOBJ.loaded && !flags.showAvatarSkeleton)
            ? ("Malla Escaneada (" + scene.customOBJ.sourcePath + ")")
            : "Esqueleto 23 Articulaciones + Visemas";
        ImGui::Text("Vista Avatar_Dylan: %s", vistaLabel.c_str());
        if (scene.customOBJ.loaded) {
            ImGui::Text("Malla OBJ: %d vertices | Altura normalizada: 1.72 m", scene.customOBJ.vertexCount);
            ImGui::Text("Frente malla OBJ (desfase): %.0f deg", flags.avatarYawOffsetDeg);
            if (ImGui::Button("0 deg"))   flags.avatarYawOffsetDeg = 0.0f;
            ImGui::SameLine();
            if (ImGui::Button("+90 deg")) flags.avatarYawOffsetDeg = 90.0f;
            ImGui::SameLine();
            if (ImGui::Button("-90 deg")) flags.avatarYawOffsetDeg = -90.0f;
            ImGui::SameLine();
            if (ImGui::Button("180 deg")) flags.avatarYawOffsetDeg = 180.0f;
        } else {
            ImGui::TextColored({1.0f, 0.4f, 0.3f, 1.0f}, "Malla OBJ no cargada (mostrando esqueleto)");
        }
        ImGui::Text("Articulaciones activas: %d (>= 20)", (int)av.skeleton.size());
        ImGui::Checkbox("Sincronizacion Labial (Comparar Con/Sin)", &av.lipSyncEnabled);
        if (av.isSpeaking && av.hasRealTTSAudio) {
            ImGui::Text("Visema actual: %d (idx %d) | Peso: %.2f | Desfase real: %.2f ms (Audio TTS)",
                av.currentViseme, av.activeVisemeIndex, av.currentVisemeWeight, av.observedDesyncMs);
        } else {
            ImGui::Text("Visema actual: %d | Peso: %.2f | Desfase: N/A (0.0 ms - Modo texto)",
                av.currentViseme, av.currentVisemeWeight);
        }
        if (ImGui::Button("Repetir Ultima Respuesta") && !av.lastSpokenText.empty()) {
            av.speechTimer = 0.0f;
            av.activeVisemeIndex = -1;
            av.isSpeaking = true;
            av.hasRealTTSAudio = false;
            av.observedDesyncMs = 0.0f;
        }
    }
    ImGui::End();

    ImGui::Begin("Pipeline Grafico & Interaccion Inversa");
    ImGui::Text("Clic Derecho en escena = Ray Casting Inverso");
    if (inspector.lastRay.hit) {
        ImGui::TextColored({0.2f, 1.0f, 0.4f, 1.0f}, "Objeto: %s (ID %d) | Triangulo #%d",
            inspector.lastRay.objectName.c_str(), inspector.lastRay.objectId, inspector.lastRay.triangleIndex);
        ImGui::Text("Interseccion Mundo: (%.2f, %.2f, %.2f)",
            inspector.lastRay.hitPoint.x, inspector.lastRay.hitPoint.y, inspector.lastRay.hitPoint.z);
        ImGui::TextDisabled("BVH Picking: %d nodos | %d objetos | %d/%d triangulos probados",
            inspector.lastRay.bvhNodesVisited, inspector.lastRay.objectsTested,
            inspector.lastRay.trianglesTested, inspector.lastRay.totalSceneTriangles);
    }

    SceneObject* selObj = nullptr;
    for (auto& o : scene.objects) if (o.id == flags.selectedObjectId) selObj = &o;
    if (selObj) {
        ImGui::Separator();
        ImGui::Text("Gizmo sobre: %s", selObj->name.c_str());
        ImGui::DragFloat3("Traslacion (T)", glm::value_ptr(selObj->position), 0.1f);
        ImGui::DragFloat3("Rotacion (R deg)", glm::value_ptr(selObj->rotationDeg), 1.0f);
        ImGui::DragFloat3("Escala (S)", glm::value_ptr(selObj->scale), 0.05f, 0.05f, 20.0f);

        ImGui::Separator();
        ImGui::DragFloat3("Vertice p_local", glm::value_ptr(flags.inspectLocalVertex), 0.05f);
        glm::mat4 M = selObj->getModelMatrix();
        glm::mat4 V = cam.getViewMatrix();
        glm::mat4 P = cam.getProjectionMatrix((float)vpW / (float)vpH);
        auto tr = inspector.evaluateVertex(flags.inspectLocalVertex, M, V, P, vpW, vpH);

        ImGui::Text("p_local  : (%.2f, %.2f, %.2f, 1.00)", tr.pLocal.x, tr.pLocal.y, tr.pLocal.z);
        ImGui::Text("p_mundo  : (%.2f, %.2f, %.2f, %.2f)", tr.pWorld.x, tr.pWorld.y, tr.pWorld.z, tr.pWorld.w);
        ImGui::Text("p_vista  : (%.2f, %.2f, %.2f, %.2f)", tr.pView.x, tr.pView.y, tr.pView.z, tr.pView.w);
        ImGui::Text("p_clip   : (%.2f, %.2f, %.2f, %.2f)", tr.pClip.x, tr.pClip.y, tr.pClip.z, tr.pClip.w);
        ImGui::Text("p_ndc    : (%.3f, %.3f, %.3f)", tr.pNDC.x, tr.pNDC.y, tr.pNDC.z);
        ImGui::Text("p_ventana: (%.1f px, %.1f px, z=%.3f)", tr.pWindow.x, tr.pWindow.y, tr.pWindow.z);
        ImGui::Text("Estado Clipping: %s", tr.isClipped ? "RECORTADO (FUERA)" : "VISIBLE (DENTRO)");
    }
    ImGui::End();

    ImGui::Begin("Comunicacion Usuario-Avatar (STT/IA/TTS)");
    ImGui::Combo("Personaje activo##comm", &flags.activeCharacterTarget, charNames, 3);
    if (ImGui::Button("Hablar por Microfono (Python STT/IA/TTS)")) {
        voice.triggerVoiceTurn(sim, nav, scene, flags.activeCharacterTarget);
    }
    ImGui::TextWrapped("Estado: %s", voice.lastStatus.c_str());
    ImGui::Separator();
    ImGui::Text("Comandos de Prueba Obligatorios (Modo Offline / Respaldo):");

    if (ImGui::Button("1. Ir al laboratorio y verificar Mampara (Salida Unica)")) {
        voice.executeValidatedCommand("Dirigete al laboratorio, verifica si la Mampara de Vidrio (Salida Unica) esta bloqueada", "inspeccionar", "Laboratorio", sim, nav, scene, true, flags.activeCharacterTarget);
    }
    if (ImGui::Button("2. Simular incendio en Laboratorio A")) {
        voice.executeValidatedCommand("Simula un incendio en el Laboratorio A y evacua hacia la Mampara de Vidrio (Salida Unica)", "evacuar", "Laboratorio_A", sim, nav, scene, true, flags.activeCharacterTarget);
    }
    if (ImGui::Button("3. Acompanar avatar mas alejado")) {
        voice.executeValidatedCommand("Acompana al avatar mas alejado de la Mampara de Vidrio (Salida Unica)", "seguir", "", sim, nav, scene, true, flags.activeCharacterTarget);
    }
    if (ImGui::Button("4. Apagar luces y activar emergencia")) {
        voice.executeValidatedCommand("Apaga las luces principales, activa las de emergencia", "activar_luces", "", sim, nav, scene, true, flags.activeCharacterTarget);
    }
    if (ImGui::Button("5. Detenerse y consultar posicion")) {
        voice.executeValidatedCommand("Detente, cancela la orden anterior y dime tu posicion actual", "detenerse", "", sim, nav, scene, true, flags.activeCharacterTarget);
    }
    if (ImGui::Button("6. Verificar ruta hacia Mampara de Vidrio (Salida Unica)")) {
        voice.executeValidatedCommand("Verifica la distancia y estado hacia la Mampara de Vidrio (Salida Unica)", "comparar_rutas", "", sim, nav, scene, true, flags.activeCharacterTarget);
    }

    ImGui::Separator();
    ImGui::Text("Historial de comandos (%d):", (int)voice.history.size());
    for (int i = (int)voice.history.size() - 1; i >= 0 && i >= (int)voice.history.size() - 5; --i) {
        const auto& h = voice.history[i];
        ImGui::BulletText("[%s] %s -> %s", h.intent.c_str(), h.validated ? "OK" : "RECHAZADO", h.responseText.c_str());
    }
    ImGui::End();
}
