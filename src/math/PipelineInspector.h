#pragma once
#include <glm/glm.hpp>
#include <cstdint>
#include <string>
#include <vector>
#include "../scene/Scene.h"

struct VertexPipelineTrace {
    glm::vec4 pLocal{0.5f, 0.5f, 0.5f, 1.0f};
    glm::vec4 pWorld{0.0f};
    glm::vec4 pView{0.0f};
    glm::vec4 pClip{0.0f};
    glm::vec3 pNDC{0.0f};
    glm::vec3 pWindow{0.0f};
    bool isClipped = false;
    bool hasPerspectiveDivision = false;

    glm::mat4 M{1.0f};
    glm::mat4 V{1.0f};
    glm::mat4 P{1.0f};
};

struct RayHitResult {
    bool hit = false;
    int objectId = -1;
    std::string objectName;
    int triangleIndex = -1;
    float distance = 0.0f;
    glm::vec3 hitPoint{0.0f};
    glm::vec3 rayOrigin{0.0f};
    glm::vec3 rayDir{0.0f};
    int bvhNodesVisited = 0;
    int objectsTested = 0;
    int trianglesTested = 0;
    int totalSceneTriangles = 0;
};

struct PickingBVHNode {
    AABB bounds{};
    int left = -1;
    int right = -1;
    int firstPrim = 0;
    int primCount = 0;
};

struct PickingBVHPrimitive {
    int sceneObjectIndex = -1;
    AABB bounds{};
    glm::vec3 centroid{0.0f};
};

enum class GizmoMode { TRANSLATE = 0, ROTATE = 1, SCALE = 2 };

class PipelineInspector {
public:
    VertexPipelineTrace lastTrace;
    RayHitResult lastRay;
    GizmoMode gizmoMode = GizmoMode::TRANSLATE;

    void rebuildPickingBVH(const Scene& scene);

    VertexPipelineTrace evaluateVertex(
        const glm::vec3& localVertex,
        const glm::mat4& M,
        const glm::mat4& V,
        const glm::mat4& P,
        int vpWidth,
        int vpHeight
    );

    RayHitResult pickFromWindowClick(
        float mouseX, float mouseY,
        int vpWidth, int vpHeight,
        const glm::mat4& V, const glm::mat4& P,
        const Scene& scene
    );

    void renderGizmoAndRay(
        const Shader& lineShader,
        unsigned int lineVAO, unsigned int lineVBO,
        const Scene& scene,
        int selectedObjId
    ) const;

private:
    std::vector<PickingBVHNode> bvhNodes;
    std::vector<PickingBVHPrimitive> bvhPrimitives;
    uint64_t cachedSceneSignature = 0;

    int buildBVHRecursive(int start, int count);
};
