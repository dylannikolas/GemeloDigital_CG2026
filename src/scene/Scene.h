#pragma once
#include <GL/glew.h>
#include <glm/glm.hpp>
#include <string>
#include <vector>
#include "../renderer/Shader.h"
#include "../animation/ScanRig.h"

struct AABB {
    glm::vec3 minB;
    glm::vec3 maxB;
    bool intersects(const AABB& other) const {
        return (minB.x <= other.maxB.x && maxB.x >= other.minB.x) &&
               (minB.y <= other.maxB.y && maxB.y >= other.minB.y) &&
               (minB.z <= other.maxB.z && maxB.z >= other.minB.z);
    }
    bool containsPoint(const glm::vec3& p) const {
        return (p.x >= minB.x && p.x <= maxB.x &&
                p.y >= minB.y && p.y <= maxB.y &&
                p.z >= minB.z && p.z <= maxB.z);
    }
};

struct SceneObject {
    int id = 0;
    std::string name;
    std::string roomTag;
    glm::vec3 position{0.0f};
    glm::vec3 rotationDeg{0.0f};
    glm::vec3 scale{1.0f};
    glm::vec3 color{0.7f};
    float alpha = 1.0f;
    unsigned int textureID = 0;
    glm::vec2 uvScale{1.0f, 1.0f};
    int materialType = 0; // 0=concreto/pared, 1=piso ceramico, 2=madera, 3=vidrio/metal, 4=avatar, 5=luminaria emisiva
    bool isCollider = true;
    bool isDynamicObstacle = false;
    bool active = true;

    glm::mat4 getModelMatrix() const;
    AABB getWorldAABB() const;
};

struct LoadedOBJMesh {
    unsigned int VAO = 0, VBO = 0, textureID = 0;
    int vertexCount = 0;
    bool loaded = false;
    bool visible = true;
    bool facesX = false; // true si el rostro apunta a +X (hombros en Z), false si apunta a +Z (hombros en X)
    float walkPhase = 0.0f;
    float walkAmp = 0.0f;
    bool useRig = false;
    int viseme = 0;
    float visemeWeight = 0.0f;
    std::array<glm::mat4, ScanRig::count> bones{};
    std::string sourcePath;
    glm::vec3 position{0.0f, 0.0f, 0.0f};
    glm::vec3 scale{1.0f};
    glm::vec3 rotationDeg{0.0f};
    std::vector<glm::vec3> rawVertices;
};

class Scene {
public:
    std::vector<SceneObject> objects;
    LoadedOBJMesh customOBJ;
    LoadedOBJMesh customOBJ2;

    unsigned int cubeVAO = 0, cubeVBO = 0;
    unsigned int texParedIzqPiso2 = 0, texParedDerPiso2 = 0;
    unsigned int texPisoPiso2 = 0, texTechoPiso2 = 0;
    unsigned int texPuertaPiso2 = 0, texCartel2Piso = 0;
    unsigned int texHallEscaleraPiso2 = 0, texMuroMaderaHallPiso2 = 0;
    unsigned int texPanelInfoPiso2 = 0, texExtintorSenalPiso2 = 0;
    unsigned int texPisoPiso3 = 0, texPizarraHorariosPiso3 = 0;
    unsigned int texLetreroDptoInfo = 0, texPuertaPiso3 = 0;
    unsigned int texCartelAforoPiso3 = 0;
    unsigned int texPlacaPromo[4] = {0, 0, 0, 0};
    std::vector<glm::vec3> unitCubeVertices;
    std::vector<glm::vec3> unitCubeNormals;
    std::vector<glm::vec2> unitCubeUVs;

    void init();
    unsigned int loadTexture2D(const std::string& path);
    void buildRealEnvironment();
    bool loadOBJIntoMesh(LoadedOBJMesh& target,
                         const std::string& objPath,
                         const std::string& texPath,
                         bool usePrimaryAvatarFallbacks = false);
    bool loadCustomOBJ(const std::string& objPath = "assets/models/avatar_tpose.obj",
                       const std::string& texPath = "assets/models/avatar_tpose.jpg");
    bool loadCustomOBJ2(const std::string& objPath = "assets/models/avatar2.obj",
                        const std::string& texPath = "assets/models/avatar2.jpg");
    void render(const Shader& shader, int selectedId = -1) const;
    void renderDepth(const Shader& depthShader) const;
    void renderDebugNormals(const Shader& lineShader, unsigned int lineVAO, unsigned int lineVBO) const;
    void renderDebugTangents(const Shader& lineShader, unsigned int lineVAO, unsigned int lineVBO, int selectedId) const;

    bool checkCollision(const AABB& box, int ignoreId = -1) const;
    float sampleFloorHeight(float x, float z, float refY) const;
    int addDynamicObstacle(const std::string& name, const glm::vec3& pos, const glm::vec3& scale);
    void setObstacleActive(const std::string& name, bool state);
};
