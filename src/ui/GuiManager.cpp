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
    static char typedOrder[512]{};
    static int selectedFireNode = 14;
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
        ImGui::Checkbox("Tangentes UV del objeto seleccionado", &flags.showTangents);
        if (flags.showFrustum) {
            ImGui::Checkbox("Congelar frustum para verlo desde otra camara", &flags.freezeFrustum);
            ImGui::TextDisabled("Frustum: cercano verde / lejano rojo.");
        } else flags.freezeFrustum = false;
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

        if (selectedFireNode >= 0 && selectedFireNode < int(nav.nodes.size())) {
            if (ImGui::BeginCombo("Ubicacion del incendio", nav.nodes[selectedFireNode].label.c_str())) {
                for (const auto& node : nav.nodes)
                    if (ImGui::Selectable(node.label.c_str(), node.id == selectedFireNode)) selectedFireNode = node.id;
                ImGui::EndCombo();
            }
            if (ImGui::Button("Iniciar incendio en ubicacion elegida"))
                sim.triggerFireAt(selectedFireNode, nav, scene);
        }
        if (ImGui::Button("Bloquear Mampara / Escalera 01")) {
            sim.applyDynamicBlock("Mampara_Vidrio_Salida", nav, scene, true);
        }
        ImGui::SameLine();
        if (ImGui::Button("Bloquear Pasillo Centro")) {
            sim.applyDynamicBlock("Pasillo_Centro", nav, scene, true);
        }
        if (ImGui::Button("Bloquear puerta este del Lab A"))
            sim.applyDynamicBlock("Puerta_Este_LabA", nav, scene, true);
        ImGui::SameLine();
        if (ImGui::Button("Bloquear puerta oeste del Lab A"))
            sim.applyDynamicBlock("Puerta_Oeste_LabA", nav, scene, true);
        int labA = nav.findNodeByLabel("Laboratorio_A");
        ImGui::TextWrapped("%s", sim.compareRoutesReport(nav, labA).c_str());
        if (ImGui::Button("Exportar CSV")) {
            sim.exportMetricsCSV("exports/metrics_export.csv");
        }
        ImGui::Text("Tiempo: %.1fs | Colisiones: %d | Congestion: %d | Dist Prom: %.1fm",
            sim.metrics.elapsedSec, sim.metrics.totalCollisions, sim.metrics.congestionEvents, sim.metrics.avgDistance);
    }

    if (ImGui::CollapsingHeader("4. Avatar y Sincronizacion Labial", ImGuiTreeNodeFlags_DefaultOpen)) {
        auto& av = sim.agents[flags.activeCharacterTarget == 1 && sim.agents.size() > 1 ? 1 : 0].avatar;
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
        ImGui::Text("Visema: %d | Peso: %.2f | Tiempo de audio: %.2f s",
            av.currentViseme, av.currentVisemeWeight, av.speechTimer);
        ImGui::Checkbox("Rig y labios en malla OBJ (experimental)", &flags.scanRig);
        ImGui::Checkbox("Control manual de una articulacion", &av.manualPose);
        if (av.manualPose) {
            ImGui::SliderInt("Articulacion", &av.manualJoint, 0, int(av.skeleton.size()) - 1);
            ImGui::TextUnformatted(av.skeleton[av.manualJoint].name.c_str());
            ImGui::SliderFloat3("Rotacion manual", glm::value_ptr(av.manualRotation), -45.0f, 45.0f);
        }
        ImGui::TextDisabled("Visemas: vista esqueletica o rig OBJ experimental.");
        ImGui::BeginDisabled(voice.busy() || !voice.hasLastResponse());
        if (ImGui::Button("Repetir audio y visemas")) voice.repeatLastResponse(flags.activeCharacterTarget);
        ImGui::EndDisabled();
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
        int operation = int(inspector.gizmoMode);
        const char* ops[] = {"Traslacion", "Rotacion", "Escala"};
        if (ImGui::Combo("Operacion del gizmo", &operation, ops, 3)) inspector.gizmoMode = GizmoMode(operation);
        if (operation == 0)
            ImGui::DragFloat3("Traslacion (T)", glm::value_ptr(selObj->position), 0.1f);
        else if (operation == 1)
            ImGui::DragFloat3("Rotacion (R deg)", glm::value_ptr(selObj->rotationDeg), 1.0f);
        else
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
        if (tr.hasPerspectiveDivision) {
            ImGui::Text("p_ndc    : (%.3f, %.3f, %.3f)", tr.pNDC.x, tr.pNDC.y, tr.pNDC.z);
            ImGui::Text("p_ventana: (%.1f px, %.1f px, z=%.3f)", tr.pWindow.x, tr.pWindow.y, tr.pWindow.z);
        } else {
            ImGui::TextUnformatted("NDC y ventana no definidos: w_clip aproximadamente cero.");
        }
        if (ImGui::TreeNode("Matrices M, V, P y viewport")) {
            auto showMatrix = [](const char* label, const glm::mat4& m) {
                ImGui::TextUnformatted(label);
                for (int row = 0; row < 4; ++row)
                    ImGui::Text("%10.4f %10.4f %10.4f %10.4f", m[0][row], m[1][row], m[2][row], m[3][row]);
            };
            showMatrix("M: local -> mundo", tr.M);
            showMatrix("V: mundo -> vista", tr.V);
            showMatrix("P: vista -> clip", tr.P);
            glm::mat4 viewport(1.0f);
            viewport[0][0] = vpW * 0.5f;
            viewport[1][1] = -vpH * 0.5f;
            viewport[2][2] = 0.5f;
            viewport[3] = glm::vec4(vpW * 0.5f, vpH * 0.5f, 0.5f, 1.0f);
            showMatrix("Viewport: NDC -> ventana (origen arriba)", viewport);
            ImGui::TreePop();
        }
        ImGui::Text("Estado Clipping: %s", tr.isClipped ? "RECORTADO (FUERA)" : "VISIBLE (DENTRO)");
    }
    ImGui::End();

    ImGui::Begin("Comunicacion Usuario-Avatar (STT/IA/TTS)");
    ImGui::Combo("Personaje activo##comm", &flags.activeCharacterTarget, charNames, 3);
    ImGui::BeginDisabled(voice.busy());
    if (ImGui::Button("Hablar (audio enviado a Google STT)"))
        voice.triggerVoiceTurn(sim, nav, scene, flags.activeCharacterTarget);
    ImGui::InputText("Probar orden escrita", typedOrder, sizeof(typedOrder));
    if (ImGui::Button("Interpretar texto") && typedOrder[0] != 0)
        voice.triggerVoiceTurn(sim, nav, scene, flags.activeCharacterTarget, typedOrder);
    ImGui::EndDisabled();
    if (ImGui::Button("Ignorar turno / detener audio")) voice.cancel(sim);
    if (!voice.lastTranscript.empty()) ImGui::TextWrapped("Transcripcion: %s", voice.lastTranscript.c_str());
    ImGui::TextWrapped("Estado: %s", voice.lastStatus.c_str());
    if (!voice.audioStatus.empty()) ImGui::TextWrapped("%s", voice.audioStatus.c_str());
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
