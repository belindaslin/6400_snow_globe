#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>
#include <vector>
// Shared scene layout. World space: globe is a unit sphere at the origin.
// Fluid space: unit cube, sphere radius kFluidR centered at (.5,.5,.5).
namespace world {
constexpr float kFluidR = 0.48f;
constexpr float kBaseTop = -0.6f;     // top of the wooden base, where the glass meets it (world)
constexpr float kGroundRadius = 0.8f; // sqrt(1 - 0.6^2): the glass's radius at the base top
constexpr float kGroundY = -0.5f;     // the village platform: a snow layer raised above the base rim
constexpr float kGroundTop = kGroundY + 0.012f;   // top face of the snowy ground disk

// The village (cabins, trees) can spin about the globe's vertical axis. villageAngle is its current
// turn in radians (same sense as glm::rotate about +y); cabins() / trees() positions are in the
// village's own frame, so every world-space query below first maps into that frame.
inline float villageAngle = 0.f, villageCos = 1.f, villageSin = 0.f;
inline void setVillageAngle(float a) {
    a = std::fmod(a, 6.28318531f);
    villageAngle = a; villageCos = std::cos(a); villageSin = std::sin(a);
}
// World (x, z) -> village frame (rotation by -villageAngle).
inline glm::vec2 toVillage(float x, float z) {
    return {x * villageCos - z * villageSin, x * villageSin + z * villageCos};
}

inline glm::vec3 toWorld(const glm::vec3& f) { return (f - 0.5f) / kFluidR; }
inline glm::vec3 toFluid(const glm::vec3& w) { return w * kFluidR + 0.5f; }

// Log cabins built from Kenney Holiday Kit modules: one module = one unit cell, walls 1 tall,
// gable roof ridge along local z. A cabin is `cells` modules deep, rotated by rotY (degrees)
// about its center, scaled by kCabinScale. The door faces local +z.
constexpr float kCabinScale = 0.17f;
struct Cabin { float x, z, rotY; int cells; };
inline const std::vector<Cabin>& cabins() {
    static const std::vector<Cabin> cs = {
        { 0.00f,  0.00f,   0.f, 2},
        {-0.36f, -0.08f,  25.f, 1},
        { 0.36f, -0.14f, -20.f, 1},
    };
    return cs;
}
// (x, z) in a cabin's local module units, relative to its center.
inline glm::vec2 cabinLocal(const Cabin& c, float x, float z) {
    float a = glm::radians(c.rotY), dx = (x - c.x) / kCabinScale, dz = (z - c.z) / kCabinScale;
    return {dx * std::cos(a) - dz * std::sin(a), dx * std::sin(a) + dz * std::cos(a)};
}
// Top of the gable roof (cabin-roof-point on the walls) in module units: eaves 0.12 above the
// walls at |x| = 0.74, ridge 1.44 above; it overhangs the gable ends by 0.2.
inline float roofTop(float lx) { return 2.44f - 1.78f * std::abs(lx); }

// Pine trees (Kenney "tree"): roughly a cone of radius 0.59 from y = 0.4 up to its tip at 1.92.
struct Tree { float x, z, s, rotY; };
constexpr float kTreeScale = 0.17f;
inline const std::vector<Tree>& trees() {
    static const std::vector<Tree> ts = {
        {-0.20f, 0.30f, 1.0f, 0.f}, {-0.42f, 0.18f, 0.8f, 40.f}, {0.42f, 0.15f, 0.9f, 75.f},
        {-0.10f, -0.38f, 1.1f, 20.f}, {0.22f, -0.38f, 0.8f, 60.f}, {-0.42f, -0.36f, 0.7f, 10.f},
    };
    return ts;
}

// True where the fluid cannot go besides the glass: the base below the ground
// plane and the cabins (walls and the gable under the roof). Fluid coordinates.
// True inside a cabin: the part of the obstacles that turns with the village.
inline bool isCabin(float fx, float fy, float fz) {
    glm::vec3 w = toWorld({fx, fy, fz});
    if (w.y < kGroundY || w.y > kGroundY + kCabinScale * 2.44f) return false;   // below the floor / above the ridge
    glm::vec2 v = toVillage(w.x, w.z);
    for (auto& c : cabins()) {
        glm::vec2 l = cabinLocal(c, v.x, v.y);
        if (std::abs(l.x) < 0.5f && std::abs(l.y) < 0.5f * c.cells && w.y < kGroundY + kCabinScale * roofTop(l.x))
            return true;
    }
    return false;
}
// Everything solid besides the glass: the base (static) and the cabins (they turn).
inline bool isObstacle(float fx, float fy, float fz) {
    return toWorld({fx, fy, fz}).y < kGroundY || isCabin(fx, fy, fz);
}

// Height where a settled flake sits at (x, z): on a cabin roof, on a tree, or on the ground
// disk, just above the visible surface.
inline float restHeight(float wx, float wz) {
    float y = kGroundTop;
    glm::vec2 v = toVillage(wx, wz);
    float x = v.x, z = v.y;
    for (auto& c : cabins()) {
        glm::vec2 l = cabinLocal(c, x, z);
        if (std::abs(l.x) < 0.74f && std::abs(l.y) < 0.5f * c.cells + 0.2f)
            y = std::max(y, kGroundY + kCabinScale * roofTop(l.x));
    }
    for (auto& t : trees()) {
        float d = std::hypot(x - t.x, z - t.z) / (kTreeScale * t.s);
        if (d < 0.59f) y = std::max(y, kGroundY + kTreeScale * t.s * (1.92f - 2.58f * d));
    }
    return y + 0.004f;
}
}  // namespace world
