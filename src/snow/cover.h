#pragma once
#include <glm/glm.hpp>
#include <vector>

// How much resting snow lies on each spot of the ground, roofs and trees, as a soft 2D map over
// the village's (x, z) footprint (in the village's own frame, so it turns with the village).
// Resting flakes are splatted into a density map; cover = 1 - exp(-k * density) grows slowly
// while flakes pile up and clears quickly when they are shaken loose.
class CoverField {
public:
    static constexpr int R = 128;            // map resolution
    static constexpr float kHalf = 0.85f;    // the map spans [-kHalf, kHalf] in x and z (world units)
    float strength = 1.f;                    // scales density -> cover
    float growTime = 1.5f, clearTime = 0.25f;   // seconds to build up / to clear (time constants)

    CoverField() : v(R * R, 0.f), density_(R * R, 0.f) {}
    // restWorld: world positions of the resting flakes.
    void update(const std::vector<glm::vec3>& restWorld, float dt);
    float mean() const;                      // mean cover over the map cells inside the ground disk

    std::vector<float> v;                    // cover in [0, 1], row-major: v[z * R + x]
private:
    std::vector<float> density_;
};
