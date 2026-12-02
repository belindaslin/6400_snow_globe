#pragma once
#include <glm/glm.hpp>
#include <vector>
// Shared scene layout. World space: globe is a unit sphere at the origin.
// Fluid space: unit cube, sphere radius kFluidR centered at (.5,.5,.5).
namespace world {
constexpr float kFluidR = 0.48f;
constexpr float kGroundY = -0.6f;     // top of the base / village platform (world)
constexpr float kGroundRadius = 0.8f; // sqrt(1 - 0.6^2)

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
struct Tree { float x, z, s; };
inline const std::vector<Tree>& trees() {
    static const std::vector<Tree> ts = {
        {-0.25f, 0.35f, 1.0f}, {-0.55f, 0.20f, 0.8f}, {0.58f, 0.18f, 0.9f},
        {-0.15f, -0.50f, 1.1f}, {0.30f, -0.50f, 0.8f}, {-0.50f, -0.42f, 0.7f},
    };
    return ts;
}
}  // namespace world
