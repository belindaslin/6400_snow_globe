#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>
#include <vector>
// Shared scene layout. World space: globe is a unit sphere at the origin.
// Fluid space: unit cube, sphere radius kFluidR centered at (.5,.5,.5).
namespace world {
constexpr float kFluidR = 0.48f;
constexpr float kGroundY = -0.6f;     // top of the base / village platform (world)
constexpr float kGroundRadius = 0.8f; // sqrt(1 - 0.6^2)
constexpr float kGroundTop = kGroundY + 0.012f;   // top face of the snowy ground disk

inline glm::vec3 toWorld(const glm::vec3& f) { return (f - 0.5f) / kFluidR; }
inline glm::vec3 toFluid(const glm::vec3& w) { return w * kFluidR + 0.5f; }

struct House { float x, z, w, d, h, roofH; glm::vec3 wall, roof; };
inline const std::vector<House>& houses() {
    static const std::vector<House> hs = {
        { 0.00f,  0.05f, 0.34f, 0.28f, 0.22f, 0.16f, {0.85f, 0.75f, 0.60f}, {0.65f, 0.20f, 0.15f}},
        {-0.42f, -0.12f, 0.24f, 0.22f, 0.17f, 0.13f, {0.75f, 0.80f, 0.85f}, {0.30f, 0.30f, 0.55f}},
        { 0.40f, -0.20f, 0.22f, 0.24f, 0.18f, 0.12f, {0.90f, 0.70f, 0.55f}, {0.45f, 0.25f, 0.15f}},
        { 0.15f,  0.42f, 0.20f, 0.20f, 0.15f, 0.11f, {0.80f, 0.85f, 0.70f}, {0.55f, 0.20f, 0.20f}},
    };
    return hs;
}
// True where the fluid cannot go besides the glass: the base below the ground
// plane and the houses (walls plus the lower part of the roof). Fluid coordinates.
inline bool isObstacle(float fx, float fy, float fz) {
    glm::vec3 w = toWorld({fx, fy, fz});
    if (w.y < kGroundY) return true;
    for (auto& h : houses())
        if (std::abs(w.x - h.x) < h.w * 0.5f && std::abs(w.z - h.z) < h.d * 0.5f && w.y < kGroundY + h.h + 0.4f * h.roofH)
            return true;
    return false;
}

// Height where a settled flake sits at (x, z): on a pyramid roof (square, 1.25x the walls,
// apex roofH above the wall top) or on the ground disk, just above the visible surface.
inline float restHeight(float x, float z) {
    float y = kGroundTop;
    for (auto& h : houses()) {
        float u = std::abs(x - h.x) / (0.625f * h.w), v = std::abs(z - h.z) / (0.625f * h.d);
        if (u < 1.f && v < 1.f) y = std::max(y, kGroundY + h.h + h.roofH * (1.f - std::max(u, v)));
    }
    return y + 0.004f;
}

struct Tree { float x, z, s; };
inline const std::vector<Tree>& trees() {
    static const std::vector<Tree> ts = {
        {-0.25f, 0.35f, 1.0f}, {-0.55f, 0.20f, 0.8f}, {0.58f, 0.18f, 0.9f},
        {-0.15f, -0.50f, 1.1f}, {0.30f, -0.50f, 0.8f}, {-0.50f, -0.42f, 0.7f},
    };
    return ts;
}
}  // namespace world
