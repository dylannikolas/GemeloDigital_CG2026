#include "PipelineInspector.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace {
AABB computeTransformedObjectAABB(const SceneObject& obj) {
    glm::mat4 M = obj.getModelMatrix();
    glm::vec3 minB(std::numeric_limits<float>::max());
    glm::vec3 maxB(std::numeric_limits<float>::lowest());
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sy = -1; sy <= 1; sy += 2) {
            for (int sz = -1; sz <= 1; sz += 2) {
                glm::vec3 corner = glm::vec3(M * glm::vec4(0.5f * sx, 0.5f * sy, 0.5f * sz, 1.0f));
                minB = glm::min(minB, corner);
                maxB = glm::max(maxB, corner);
            }
        }
    }
    return {minB, maxB};
}

AABB mergeAABB(const AABB& a, const AABB& b) {
    return {glm::min(a.minB, b.minB), glm::max(a.maxB, b.maxB)};
}

uint64_t hashFloatBits(float v) {
    uint32_t bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    return (uint64_t)bits;
}

uint64_t computeSceneBVHSignature(const Scene& scene) {
    uint64_t h = 14695981039346656037ULL;
    auto mix = [&](uint64_t v) {
        h ^= v;
        h *= 1099511628211ULL;
    };
    mix((uint64_t)scene.objects.size());
    for (const auto& o : scene.objects) {
        mix((uint64_t)o.id);
        mix(o.active ? 1ULL : 0ULL);
        mix(hashFloatBits(o.position.x));
        mix(hashFloatBits(o.position.y));
        mix(hashFloatBits(o.position.z));
        mix(hashFloatBits(o.rotationDeg.x));
        mix(hashFloatBits(o.rotationDeg.y));
        mix(hashFloatBits(o.rotationDeg.z));
        mix(hashFloatBits(o.scale.x));
        mix(hashFloatBits(o.scale.y));
        mix(hashFloatBits(o.scale.z));
    }
    return h;
}

bool rayAABBIntersect(
    const glm::vec3& orig,
    const glm::vec3& invDir,
    const AABB& box,
    float maxT,
    float& tEntryOut)
{
    float tmin = 0.0f;
    float tmax = maxT;
    for (int axis = 0; axis < 3; ++axis) {
        float t0 = (box.minB[axis] - orig[axis]) * invDir[axis];
        float t1 = (box.maxB[axis] - orig[axis]) * invDir[axis];
        if (invDir[axis] < 0.0f) std::swap(t0, t1);
        tmin = std::max(tmin, t0);
        tmax = std::min(tmax, t1);
        if (tmax < tmin) return false;
    }
    tEntryOut = tmin;
    return true;
}

bool rayTriangleIntersect(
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
} // namespace

int PipelineInspector::buildBVHRecursive(int start, int count) {
    int nodeIdx = (int)bvhNodes.size();
    bvhNodes.push_back(PickingBVHNode{});

    AABB bounds = bvhPrimitives[start].bounds;
    AABB centroidBounds{bvhPrimitives[start].centroid, bvhPrimitives[start].centroid};
    for (int i = 1; i < count; ++i) {
        const auto& p = bvhPrimitives[start + i];
        bounds = mergeAABB(bounds, p.bounds);
        centroidBounds.minB = glm::min(centroidBounds.minB, p.centroid);
        centroidBounds.maxB = glm::max(centroidBounds.maxB, p.centroid);
    }
    bvhNodes[nodeIdx].bounds = bounds;

    constexpr int MAX_LEAF_OBJECTS = 2;
    if (count <= MAX_LEAF_OBJECTS) {
        bvhNodes[nodeIdx].firstPrim = start;
        bvhNodes[nodeIdx].primCount = count;
        return nodeIdx;
    }

    glm::vec3 extent = centroidBounds.maxB - centroidBounds.minB;
    int axis = 0;
    if (extent.y > extent.x && extent.y >= extent.z) axis = 1;
    else if (extent.z > extent.x && extent.z > extent.y) axis = 2;

    if (extent[axis] < 1e-5f) {
        bvhNodes[nodeIdx].firstPrim = start;
        bvhNodes[nodeIdx].primCount = count;
        return nodeIdx;
    }

    int mid = start + count / 2;
    std::nth_element(
        bvhPrimitives.begin() + start,
        bvhPrimitives.begin() + mid,
        bvhPrimitives.begin() + start + count,
        [axis](const PickingBVHPrimitive& a, const PickingBVHPrimitive& b) {
            return a.centroid[axis] < b.centroid[axis];
        }
    );

    int leftChild = buildBVHRecursive(start, mid - start);
    int rightChild = buildBVHRecursive(mid, start + count - mid);
    bvhNodes[nodeIdx].left = leftChild;
    bvhNodes[nodeIdx].right = rightChild;
    return nodeIdx;
}

void PipelineInspector::rebuildPickingBVH(const Scene& scene) {
    bvhNodes.clear();
    bvhPrimitives.clear();
    bvhPrimitives.reserve(scene.objects.size());

    for (int i = 0; i < (int)scene.objects.size(); ++i) {
        if (!scene.objects[i].active) continue;
        AABB b = computeTransformedObjectAABB(scene.objects[i]);
        bvhPrimitives.push_back({i, b, 0.5f * (b.minB + b.maxB)});
    }

    if (!bvhPrimitives.empty()) {
        bvhNodes.reserve(bvhPrimitives.size() * 2);
        buildBVHRecursive(0, (int)bvhPrimitives.size());
    }
    cachedSceneSignature = computeSceneBVHSignature(scene);
}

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

    const float w = t.pClip.w;
    t.hasPerspectiveDivision = std::abs(w) > 1e-6f;
    t.isClipped = w <= 1e-6f || std::abs(t.pClip.x) > w ||
                  std::abs(t.pClip.y) > w || std::abs(t.pClip.z) > w;
    if (t.hasPerspectiveDivision) {
        t.pNDC = glm::vec3(t.pClip) / w;
        t.pWindow.x = (t.pNDC.x + 1.0f) * 0.5f * (float)vpWidth;
        t.pWindow.y = (1.0f - t.pNDC.y) * 0.5f * (float)vpHeight;
        t.pWindow.z = (t.pNDC.z + 1.0f) * 0.5f;
    }

    lastTrace = t;
    return t;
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
    glm::vec3 invDir(
        std::abs(rayDir.x) > 1e-8f ? (1.0f / rayDir.x) : std::copysign(1e30f, rayDir.x),
        std::abs(rayDir.y) > 1e-8f ? (1.0f / rayDir.y) : std::copysign(1e30f, rayDir.y),
        std::abs(rayDir.z) > 1e-8f ? (1.0f / rayDir.z) : std::copysign(1e30f, rayDir.z)
    );

    uint64_t sig = computeSceneBVHSignature(scene);
    if (bvhNodes.empty() || sig != cachedSceneSignature) {
        rebuildPickingBVH(scene);
    }

    const int trisPerObject = (int)(scene.unitCubeVertices.size() / 3);
    RayHitResult best;
    best.rayOrigin = rayOrig;
    best.rayDir = rayDir;
    best.totalSceneTriangles = (int)bvhPrimitives.size() * trisPerObject;
    float bestT = std::numeric_limits<float>::max();

    if (!bvhNodes.empty()) {
        int stack[64];
        int stackTop = 0;
        float rootEntry = 0.0f;
        if (rayAABBIntersect(rayOrig, invDir, bvhNodes[0].bounds, bestT, rootEntry)) {
            stack[stackTop++] = 0;
        }

        while (stackTop > 0) {
            int nodeIdx = stack[--stackTop];
            const auto& node = bvhNodes[nodeIdx];
            best.bvhNodesVisited++;

            if (node.primCount > 0) {
                for (int p = 0; p < node.primCount; ++p) {
                    const auto& prim = bvhPrimitives[node.firstPrim + p];
                    float objEntry = 0.0f;
                    if (!rayAABBIntersect(rayOrig, invDir, prim.bounds, bestT, objEntry)) {
                        continue;
                    }
                    const auto& obj = scene.objects[prim.sceneObjectIndex];
                    best.objectsTested++;
                    glm::mat4 M = obj.getModelMatrix();
                    for (size_t i = 0; i + 2 < scene.unitCubeVertices.size(); i += 3) {
                        best.trianglesTested++;
                        glm::vec3 v0 = glm::vec3(M * glm::vec4(scene.unitCubeVertices[i], 1.0f));
                        glm::vec3 v1 = glm::vec3(M * glm::vec4(scene.unitCubeVertices[i + 1], 1.0f));
                        glm::vec3 v2 = glm::vec3(M * glm::vec4(scene.unitCubeVertices[i + 2], 1.0f));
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
            } else {
                float tLeft = 0.0f, tRight = 0.0f;
                bool hitLeft = (node.left >= 0) &&
                               rayAABBIntersect(rayOrig, invDir, bvhNodes[node.left].bounds, bestT, tLeft);
                bool hitRight = (node.right >= 0) &&
                                rayAABBIntersect(rayOrig, invDir, bvhNodes[node.right].bounds, bestT, tRight);

                if (hitLeft && hitRight) {
                    // Recorrido frente-a-fondo para podar antes con bestT
                    if (tLeft < tRight) {
                        if (stackTop < 64) stack[stackTop++] = node.right;
                        if (stackTop < 64) stack[stackTop++] = node.left;
                    } else {
                        if (stackTop < 64) stack[stackTop++] = node.left;
                        if (stackTop < 64) stack[stackTop++] = node.right;
                    }
                } else if (hitLeft) {
                    if (stackTop < 64) stack[stackTop++] = node.left;
                } else if (hitRight) {
                    if (stackTop < 64) stack[stackTop++] = node.right;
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

        const glm::vec3 axis[3] = {{1,0,0}, {0,1,0}, {0,0,1}};
        const glm::vec3 colors[3] = {{1,0.1f,0.1f}, {0.1f,1,0.1f}, {0.1f,0.4f,1}};
        for (int i = 0; i < 3; ++i) {
            std::vector<glm::vec3> points;
            const auto a = axis[i], b = axis[(i + 1) % 3], d = axis[(i + 2) % 3];
            if (gizmoMode == GizmoMode::ROTATE) {
                for (int k = 0; k < 32; ++k) {
                    float t = float(k) * 6.2831853f / 32, next = float(k + 1) * 6.2831853f / 32;
                    points.push_back(c + (b * std::cos(t) + d * std::sin(t)) * len);
                    points.push_back(c + (b * std::cos(next) + d * std::sin(next)) * len);
                }
            } else {
                const glm::vec3 end = c + a * len;
                points = {c, end};
                if (gizmoMode == GizmoMode::SCALE) {
                    const glm::vec3 q[4] = {end + (b+d)*0.15f, end + (b-d)*0.15f,
                                            end - (b+d)*0.15f, end + (d-b)*0.15f};
                    for (int k = 0; k < 4; ++k) {
                        points.push_back(q[k]); points.push_back(q[(k+1)%4]);
                    }
                } else {
                    points.insert(points.end(), {end, end-a*0.27f+b*0.14f, end, end-a*0.27f-b*0.14f});
                }
            }
            lineShader.setVec3("lineColor", colors[i]);
            glBufferData(GL_ARRAY_BUFFER, points.size() * sizeof(glm::vec3), points.data(), GL_DYNAMIC_DRAW);
            glDrawArrays(GL_LINES, 0, (GLsizei)points.size());
        }
        break;
    }
}
