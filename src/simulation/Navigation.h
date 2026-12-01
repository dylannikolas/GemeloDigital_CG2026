#pragma once
#include <glm/glm.hpp>
#include <string>
#include <vector>
#include "../renderer/Shader.h"

struct NavNode {
    int id;
    std::string label;
    glm::vec3 position;
    bool blocked = false;
    std::vector<int> neighbors;
    float hazardPenalty = 0.0f;
};

class NavigationGraph {
public:
    std::vector<NavNode> nodes;

    void initDefaultGraph();
    int findNearestNode(const glm::vec3& pos) const;
    int findNodeByLabel(const std::string& keyword) const;
    void setNodeBlocked(int nodeId, bool blocked);
    void setNodeBlockedByLabel(const std::string& label, bool blocked);
    void setNodeHazardPenaltyByLabel(const std::string& label, float penalty);
    void clearHazardPenalties();

    std::vector<int> computePathAStar(int startId, int goalId, int skipA = -1, int skipB = -1) const;
    std::vector<int> computeAlternativePath(const std::vector<int>& primary) const;
    float computePathDistance(const std::vector<int>& path) const;

    void renderGraph(const Shader& lineShader, unsigned int lineVAO, unsigned int lineVBO, const std::vector<int>& highlightPath) const;
};
