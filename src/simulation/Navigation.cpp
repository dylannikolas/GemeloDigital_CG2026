#include "Navigation.h"
#include <queue>
#include <unordered_map>
#include <algorithm>
#include <cmath>

void NavigationGraph::initDefaultGraph() {
    nodes.clear();
    auto add = [&](int id, const std::string& lbl, glm::vec3 pos, std::vector<int> nb) {
        nodes.push_back({id, lbl, pos, false, nb});
    };

    // 3er Piso (Y = 6.6m -> piso 6.4m): Pasillo Central en Z = 0
    // Unica entrada y salida del 3er piso: Mampara_Vidrio_Salida (X = 22.15) -> Escalera_01_Piso3 -> Planta Baja.
    // El extremo Oeste (X = -22.9) esta cerrado con pared y ventana fija (sin salida alterna).
    add(0, "Pasillo_Oeste",             {-20.0f, 6.6f,  0.0f}, {1, 8, 13});
    add(1, "Pasillo_Aula1",             {-10.0f, 6.6f,  0.0f}, {0, 2, 9});
    add(2, "Pasillo_Centro",            { -2.0f, 6.6f,  0.0f}, {1, 3, 10, 32});
    add(3, "Pasillo_Aula2",             {  5.0f, 6.6f,  0.0f}, {2, 4, 11, 31});
    add(4, "Pasillo_Direccion",         { 12.0f, 6.6f,  0.0f}, {3, 5, 12, 15});
    add(5, "Pasillo_LabC",              { 19.0f, 6.6f,  0.0f}, {4, 6, 16});
    add(6, "Mampara_Vidrio_Salida",     { 22.15f, 6.6f, 0.0f}, {5, 7});
    add(7, "Escalera_01_Piso3",         { 23.1f, 6.6f, -1.1f}, {6, 17});

    // 3er Piso - Ala Norte (Z < 0)
    add(8,  "Laboratorio_Computo_Oeste",{-20.0f, 6.6f, -4.5f}, {0});
    add(9,  "Aula_1",                   {-10.0f, 6.6f, -4.8f}, {1});
    add(10, "Aula_3",                   { -2.0f, 6.6f, -4.8f}, {2});
    add(11, "Aula_2",                   {  5.0f, 6.6f, -4.8f}, {3});
    add(12, "Direccion_Informatica",    { 12.0f, 6.6f, -4.8f}, {4});

    // 3er Piso - Ala Sur (Z > 0)
    add(13, "Cubiculos_308",            {-20.0f, 6.6f,  3.2f}, {0});
    add(14, "Laboratorio_A",            {  5.0f, 6.6f,  4.5f}, {33});
    add(15, "Sala_Profesores",          {  9.8f, 6.6f,  4.0f}, {4});
    add(16, "Laboratorio_C",            { 19.0f, 6.6f,  4.5f}, {5});

    // Cadena descendente Escalera Principal (Este: Mampara -> 3er Piso -> Descanso 4.8m -> 2do Piso -> Descanso 1.6m -> 1er Piso)
    add(17, "Descanso_3_2",             { 26.2f, 5.0f, -1.1f}, {7, 18});
    add(18, "Descanso_3_2_Sur",         { 26.2f, 5.0f,  1.1f}, {17, 19});
    add(19, "Hall_Piso2",               { 22.9f, 3.4f,  1.1f}, {18, 20, 24});
    add(20, "Escalera_01_Piso2_Norte",  { 23.1f, 3.4f, -1.1f}, {19, 21});
    add(21, "Descanso_2_1",             { 26.2f, 1.8f, -1.1f}, {20, 22});
    add(22, "Descanso_2_1_Sur",         { 26.2f, 1.8f,  1.1f}, {21, 23});
    add(23, "Escalera_01_Piso1_Sur",    { 22.9f, 0.2f,  1.1f}, {22, 29});

    // 2do Piso (Y = 3.4m): Pasadizo principal conectado al Hall Piso 2 y Escalera Principal
    add(24, "Pasillo_Piso2_Este",       { 18.0f, 3.4f,  0.0f}, {19, 25});
    add(25, "Pasillo_Piso2_Puerta1",    { 10.5f, 3.4f,  0.0f}, {24, 26});
    add(26, "Pasillo_Piso2_Centro",     {  2.5f, 3.4f,  0.0f}, {25, 27});
    add(27, "Pasillo_Piso2_Medio",      { -5.4f, 3.4f,  0.0f}, {26, 28});
    add(28, "Pasillo_Piso2_Oeste",      {-13.5f, 3.4f,  0.0f}, {27});

    // 1er Piso / Planta Baja: Salida oficial al exterior conectada desde la bajada de la Mampara de Vidrio
    add(29, "Salida_Principal_Piso1",   { 21.5f, 0.2f,  4.8f}, {23});

    // Dos puertas ya modeladas en Scene.cpp. Ambas convergen a la salida oficial.
    add(30, "Paso_Interior_LabA_Oeste", {-2.0f, 6.6f,  2.6f}, {32, 33});
    add(31, "Puerta_Este_LabA",         { 5.0f, 6.6f,  1.6f}, {3, 33});
    add(32, "Puerta_Oeste_LabA",        {-2.0f, 6.6f,  1.6f}, {2, 30});
    add(33, "Paso_Interior_LabA_Este",  { 5.0f, 6.6f,  2.6f}, {14, 30, 31});
}

int NavigationGraph::findNearestNode(const glm::vec3& pos) const {
    int best = -1;
    float bestD = 1e9f;
    for (const auto& n : nodes) {
        if (n.blocked) continue;
        float d = glm::distance(pos, n.position);
        if (d < bestD) { bestD = d; best = n.id; }
    }
    if (best >= 0) return best;

    best = 0;
    bestD = 1e9f;
    for (const auto& n : nodes) {
        float d = glm::distance(pos, n.position);
        if (d < bestD) { bestD = d; best = n.id; }
    }
    return best;
}

int NavigationGraph::findNodeByLabel(const std::string& keyword) const {
    std::string kw = keyword;
    std::transform(kw.begin(), kw.end(), kw.begin(), ::tolower);
    for (const auto& n : nodes) {
        std::string lbl = n.label;
        std::transform(lbl.begin(), lbl.end(), lbl.begin(), ::tolower);
        if (lbl.find(kw) != std::string::npos) return n.id;
    }
    return -1;
}

void NavigationGraph::setNodeBlocked(int nodeId, bool blocked) {
    if (nodeId >= 0 && nodeId < (int)nodes.size()) nodes[nodeId].blocked = blocked;
}

void NavigationGraph::setNodeBlockedByLabel(const std::string& label, bool blocked) {
    int id = findNodeByLabel(label);
    if (id >= 0) nodes[id].blocked = blocked;
}

void NavigationGraph::setNodeHazardPenaltyByLabel(const std::string& label, float penalty) {
    int id = findNodeByLabel(label);
    if (id >= 0) nodes[id].hazardPenalty = penalty;
}

void NavigationGraph::clearHazardPenalties() {
    for (auto& n : nodes) n.hazardPenalty = 0.0f;
}

std::vector<int> NavigationGraph::computePathAStar(int startId, int goalId, int skipA, int skipB) const {
    if (startId < 0 || goalId < 0 || startId >= (int)nodes.size() || goalId >= (int)nodes.size()) return {};
    if (nodes[goalId].blocked) return {};

    using PQItem = std::pair<float, int>;
    std::priority_queue<PQItem, std::vector<PQItem>, std::greater<PQItem>> open;
    std::unordered_map<int, int> cameFrom;
    std::unordered_map<int, float> gScore;

    for (const auto& n : nodes) gScore[n.id] = 1e9f;
    gScore[startId] = 0.0f;
    open.push({glm::distance(nodes[startId].position, nodes[goalId].position), startId});

    while (!open.empty()) {
        int cur = open.top().second;
        open.pop();

        if (cur == goalId) {
            std::vector<int> path;
            while (cur != startId) {
                path.push_back(cur);
                cur = cameFrom[cur];
            }
            path.push_back(startId);
            std::reverse(path.begin(), path.end());
            return path;
        }

        for (int nb : nodes[cur].neighbors) {
            if ((cur == skipA && nb == skipB) || (cur == skipB && nb == skipA)) continue;
            if (nodes[nb].blocked && nb != startId) continue;
            float tentativeG = gScore[cur] + glm::distance(nodes[cur].position, nodes[nb].position) + nodes[nb].hazardPenalty;
            if (tentativeG < gScore[nb]) {
                cameFrom[nb] = cur;
                gScore[nb] = tentativeG;
                float f = tentativeG + glm::distance(nodes[nb].position, nodes[goalId].position);
                open.push({f, nb});
            }
        }
    }
    return {};
}

std::vector<int> NavigationGraph::computeAlternativePath(const std::vector<int>& primary) const {
    std::vector<int> best;
    float bestCost = 0.0f;
    for (size_t i = 1; i < primary.size(); ++i) {
        auto candidate = computePathAStar(primary.front(), primary.back(), primary[i - 1], primary[i]);
        if (candidate.empty()) continue;
        float cost = computePathDistance(candidate);
        for (size_t j = 1; j < candidate.size(); ++j) cost += nodes[candidate[j]].hazardPenalty;
        if (best.empty() || cost < bestCost) {
            best = candidate;
            bestCost = cost;
        }
    }
    return best;
}

float NavigationGraph::computePathDistance(const std::vector<int>& path) const {
    float total = 0.0f;
    for (size_t i = 0; i + 1 < path.size(); ++i) {
        total += glm::distance(nodes[path[i]].position, nodes[path[i+1]].position);
    }
    return total;
}

void NavigationGraph::renderGraph(const Shader& lineShader, unsigned int lineVAO, unsigned int lineVBO, const std::vector<int>& highlightPath) const {
    std::vector<glm::vec3> edges;
    for (const auto& n : nodes) {
        for (int nb : n.neighbors) {
            if (n.id < nb) {
                edges.push_back(n.position + glm::vec3(0, 0.15f, 0));
                edges.push_back(nodes[nb].position + glm::vec3(0, 0.15f, 0));
            }
        }
    }
    lineShader.use();
    glBindVertexArray(lineVAO);
    glBindBuffer(GL_ARRAY_BUFFER, lineVBO);

    if (!edges.empty()) {
        lineShader.setVec3("lineColor", glm::vec3(0.45f, 0.55f, 0.65f));
        glBufferData(GL_ARRAY_BUFFER, edges.size() * sizeof(glm::vec3), edges.data(), GL_DYNAMIC_DRAW);
        glDrawArrays(GL_LINES, 0, (GLsizei)edges.size());
    }

    if (highlightPath.size() >= 2) {
        std::vector<glm::vec3> pLines;
        for (size_t i = 0; i + 1 < highlightPath.size(); ++i) {
            pLines.push_back(nodes[highlightPath[i]].position + glm::vec3(0, 0.35f, 0));
            pLines.push_back(nodes[highlightPath[i+1]].position + glm::vec3(0, 0.35f, 0));
        }
        lineShader.setVec3("lineColor", glm::vec3(0.1f, 1.0f, 0.35f));
        glBufferData(GL_ARRAY_BUFFER, pLines.size() * sizeof(glm::vec3), pLines.data(), GL_DYNAMIC_DRAW);
        glDrawArrays(GL_LINES, 0, (GLsizei)pLines.size());
    }
}
