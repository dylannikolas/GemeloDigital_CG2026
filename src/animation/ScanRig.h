#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <array>
#include <algorithm>
#include <cmath>
#include <vector>

// Rig procedural para OBJ normalizados a 1.72 m. No sustituye el ajuste de artista.
namespace ScanRig {
inline constexpr int count = 23;
inline constexpr std::array<int, count> parents = {
    -1,0,1,2,3,4,5,5,5,3,9,10,11,3,13,14,15,0,17,18,0,20,21
};
inline std::array<glm::vec3, count> bind(bool facesX) {
    std::array<glm::vec3, count> p = {{
        {0,0.87f,0},{0,1.04f,0},{0,1.17f,0},{0,1.32f,0},{0,1.47f,0},
        {0,1.57f,0},{0,1.53f,0.08f},{-0.034f,1.62f,0.09f},{0.034f,1.62f,0.09f},
        {-0.16f,1.39f,0},{-0.22f,1.37f,0},{-0.32f,1.25f,0},{-0.46f,1.14f,0},
        {0.16f,1.39f,0},{0.22f,1.37f,0},{0.32f,1.25f,0},{0.46f,1.14f,0},
        {-0.09f,0.85f,0},{-0.10f,0.46f,0},{-0.11f,0.08f,0.02f},
        {0.09f,0.85f,0},{0.10f,0.46f,0},{0.11f,0.08f,0.02f}
    }};
    if (facesX) for (auto& v : p) v = {v.z, v.y, -v.x};
    return p;
}
struct Binding {
    std::array<float, 4> joints{};
    std::array<float, 4> weights{};
};
inline Binding weights(glm::vec3 v, bool facesX, const std::array<glm::vec3, count>& joint) {
    const float side = facesX ? -v.z : v.x;
    const float forward = facesX ? v.x : v.z;
    std::array<int, count> ids{};
    int n = 0;
    const auto add = [&](int i) { ids[n++] = i; };
    if (v.y >= 1.48f && std::abs(side) < 0.14f) {
        add(5); add(4);
        if (v.y < 1.59f && forward > 0.01f) add(6);
        if (v.y > 1.57f && forward > 0.02f) add(side < 0 ? 7 : 8);
    } else if (std::abs(side) >= 0.175f && v.y >= 0.94f) {
        for (int i = side < 0 ? 9 : 13; i <= (side < 0 ? 12 : 16); ++i) add(i);
        if (std::abs(side) < 0.24f) add(3);
    } else if (v.y < 0.95f) {
        for (int i = side < 0 ? 17 : 20; i <= (side < 0 ? 19 : 22); ++i) add(i);
        if (v.y > 0.75f) add(0);
    } else {
        for (int i = 0; i <= 5; ++i) add(i);
    }
    auto dist = [&](int i) { const glm::vec3 d = v - joint[i]; return glm::dot(d, d); };
    std::sort(ids.begin(), ids.begin() + n, [&](int a, int b) { return dist(a) < dist(b); });
    Binding b;
    float sum = 0.0f;
    for (int i = 0; i < std::min(4,n); ++i) {
        b.joints[i] = float(ids[i]);
        b.weights[i] = 1.0f / std::pow(0.0025f + dist(ids[i]), 1.5f);
        sum += b.weights[i];
    }
    for (auto& w : b.weights) w /= sum;
    return b;
}
inline std::array<glm::mat4, count> palette(bool facesX, const std::vector<glm::vec3>& angles) {
    std::array<glm::mat4, count> output, global;
    const auto rest = bind(facesX);
    const glm::mat4 id(1.0f);
    for (int i = 0; i < count; ++i) {
        const int parent = parents[i];
        const glm::vec3 offset = parent < 0 ? rest[i] : rest[i] - rest[parent];
        const glm::vec3 e = i < int(angles.size()) ? angles[i] : glm::vec3(0.0f);
        glm::mat4 local = glm::translate(id, offset);
        local = glm::rotate(local, glm::radians(e.y), glm::vec3(0,1,0));
        local = glm::rotate(local, glm::radians(e.x), facesX ? glm::vec3(0,0,-1) : glm::vec3(1,0,0));
        local = glm::rotate(local, glm::radians(e.z), facesX ? glm::vec3(1,0,0) : glm::vec3(0,0,1));
        global[i] = parent < 0 ? local : global[parent] * local;
        output[i] = global[i] * glm::translate(id, -rest[i]);
    }
    return output;
}
} // namespace ScanRig
