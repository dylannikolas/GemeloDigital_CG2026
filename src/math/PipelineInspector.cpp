#include "PipelineInspector.h"
#include <cmath>
#include <limits>

VertexPipelineTrace PipelineInspector::evaluateVertex(
    const glm::vec3& localVertex,
    const glm::mat4& M,
    const glm::mat4& V,
    const glm::mat4& P,
    int vpWidth,
    int vpHeight)
{
    VertexPipelineTrace t;
    t.M = M; t.V = V; t.P = P;
    t.pLocal = glm::vec4(localVertex, 1.0f);
    t.pWorld = M * t.pLocal;
    t.pView  = V * t.pWorld;
    t.pClip  = P * t.pView;

    if (std::abs(t.pClip.w) > 1e-6f) {
        t.pNDC = glm::vec3(t.pClip) / t.pClip.w;
    }

    t.isClipped = (std::abs(t.pClip.x) > std::abs(t.pClip.w)) ||
                  (std::abs(t.pClip.y) > std::abs(t.pClip.w)) ||
                  (std::abs(t.pClip.z) > std::abs(t.pClip.w));

    t.pWindow.x = (t.pNDC.x + 1.0f) * 0.5f * (float)vpWidth;
    t.pWindow.y = (1.0f - t.pNDC.y) * 0.5f * (float)vpHeight;
    t.pWindow.z = (t.pNDC.z + 1.0f) * 0.5f;

    lastTrace = t;
    return t;
}

static bool rayTriangleIntersect(
    const glm::vec3& orig, const glm::vec3& dir,
    const glm::vec3& v0, const glm::vec3& v1, const glm::vec3& v2,
    float& tOut)
{
    const float EPS = 1e-6f;
    glm::vec3 e1 = v1 - v0;
    glm::vec3 e2 = v2 - v0;
    glm::vec3 h = glm::cross(dir, e2);
    float a = glm::dot(e1, h);
    if (std::abs(a) < EPS) return false;
    float f = 1.0f / a;
    glm::vec3 s = orig - v0;
    float u = f * glm::dot(s, h);
    if (u < 0.0f || u > 1.0f) return false;
    glm::vec3 q = glm::cross(s, e1);
    float v = f * glm::dot(dir, q);
    if (v < 0.0f || u + v > 1.0f) return false;
    float t = f * glm::dot(e2, q);
    if (t > EPS) {
        tOut = t;
        return true;
    }
    return false;
}

RayHitResult PipelineInspector::pickFromWindowClick(
    float mouseX, float mouseY,
    int vpWidth, int vpHeight,
    const glm::mat4& V, const glm::mat4& P,
    const Scene& scene)
{
    float x = (2.0f * mouseX) / (float)vpWidth - 1.0f;
    float y = 1.0f - (2.0f * mouseY) / (float)vpHeight;

    glm::mat4 invVP = glm::inverse(P * V);
    glm::vec4 nearW = invVP * glm::vec4(x, y, -1.0f, 1.0f);
    glm::vec4 farW  = invVP * glm::vec4(x, y,  1.0f, 1.0f);
    nearW /= nearW.w;
    farW  /= farW.w;

    glm::vec3 rayOrig = glm::vec3(nearW);
    glm::vec3 rayDir  = glm::normalize(glm::vec3(farW - nearW));

    RayHitResult best;
    best.rayOrigin = rayOrig;
    best.rayDir = rayDir;
    float bestT = std::numeric_limits<float>::max();

    for (const auto& obj : scene.objects) {
        if (!obj.active) continue;
        glm::mat4 M = obj.getModelMatrix();
        for (size_t i = 0; i + 2 < scene.unitCubeVertices.size(); i += 3) {
            glm::vec3 v0 = glm::vec3(M * glm::vec4(scene.unitCubeVertices[i], 1.0f));
            glm::vec3 v1 = glm::vec3(M * glm::vec4(scene.unitCubeVertices[i+1], 1.0f));
            glm::vec3 v2 = glm::vec3(M * glm::vec4(scene.unitCubeVertices[i+2], 1.0f));
            float t = 0.0f;
            if (rayTriangleIntersect(rayOrig, rayDir, v0, v1, v2, t)) {
                if (t < bestT) {
                    bestT = t;
                    best.hit = true;
                    best.objectId = obj.id;
                    best.objectName = obj.name;
                    best.triangleIndex = (int)(i / 3);
                    best.distance = t;
                    best.hitPoint = rayOrig + rayDir * t;
                }
            }
        }
    }

    lastRay = best;
    return best;
}

void PipelineInspector::renderGizmoAndRay(
    const Shader& lineShader,
    unsigned int lineVAO, unsigned int lineVBO,
    const Scene& scene,
    int selectedObjId) const
{
    lineShader.use();
    glBindVertexArray(lineVAO);
    glBindBuffer(GL_ARRAY_BUFFER, lineVBO);

    if (lastRay.hit) {
        glm::vec3 rayLine[2] = { lastRay.rayOrigin, lastRay.hitPoint };
        lineShader.setVec3("lineColor", glm::vec3(1.0f, 0.2f, 0.9f));
        glBufferData(GL_ARRAY_BUFFER, sizeof(rayLine), rayLine, GL_DYNAMIC_DRAW);
        glDrawArrays(GL_LINES, 0, 2);
    }

    for (const auto& obj : scene.objects) {
        if (obj.id != selectedObjId) continue;
        glm::vec3 c = obj.position;
        float len = 1.6f;

        glm::vec3 xAxis[2] = { c, c + glm::vec3(len, 0, 0) };
        lineShader.setVec3("lineColor", glm::vec3(1.0f, 0.1f, 0.1f));
        glBufferData(GL_ARRAY_BUFFER, sizeof(xAxis), xAxis, GL_DYNAMIC_DRAW);
        glDrawArrays(GL_LINES, 0, 2);

        glm::vec3 yAxis[2] = { c, c + glm::vec3(0, len, 0) };
        lineShader.setVec3("lineColor", glm::vec3(0.1f, 1.0f, 0.1f));
        glBufferData(GL_ARRAY_BUFFER, sizeof(yAxis), yAxis, GL_DYNAMIC_DRAW);
        glDrawArrays(GL_LINES, 0, 2);

        glm::vec3 zAxis[2] = { c, c + glm::vec3(0, 0, len) };
        lineShader.setVec3("lineColor", glm::vec3(0.1f, 0.4f, 1.0f));
        glBufferData(GL_ARRAY_BUFFER, sizeof(zAxis), zAxis, GL_DYNAMIC_DRAW);
        glDrawArrays(GL_LINES, 0, 2);
        break;
    }
}
