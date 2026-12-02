#pragma once
#include <glm/glm.hpp>
#include <vector>
#include "fluid/fluid3d.h"

// Snow flakes advected by the fluid velocity (RK2) plus settling and flutter.
// Positions are stored in fluid space (unit cube).
class Snow {
public:
    Snow(int count, unsigned seed = 1, bool suspended = false);
    void scatter();   // fill the globe with falling flakes
    void update(const Fluid3D& fluid, float dt, float time);
    int count() const { return int(pos.size()); }
    int restingCount() const;
    void worldPositions(std::vector<glm::vec3>& out) const;
    void vorticities(const Fluid3D& fluid, std::vector<float>& out) const;   // |omega| at each flake

    float fallSpeed = 0.04f;      // fluid units / s
    float flutterAmp = 0.025f;
    float releaseSpeed = 0.10f;   // resting flakes lift off when local flow exceeds this
private:
    std::vector<glm::vec3> pos;
    std::vector<glm::vec2> phase;
    std::vector<unsigned char> rest;
    unsigned seed_ = 1;
    glm::vec3 velocity(const Fluid3D& f, const glm::vec3& x, float t, const glm::vec2& ph) const;
    void collide(glm::vec3& x, bool& rest) const;
};
