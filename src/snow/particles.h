#pragma once
#include <glm/glm.hpp>
#include <vector>
#include "fluid/fluid3d.h"

// Inertial particles in the water, in fluid space (unit cube). Each has its own velocity v that
// relaxes to the water's u over a response time tau, is pushed by the globe's shaking in
// proportion to how much denser than water it is (beta = 1 - rho_water / rho_particle), and
// settles at its terminal speed:  dv/dt = (u - v) / tau + beta * f_frame - settle / tau * y.
// Two kinds: light snow follows the water closely; heavy glitter lags, is flung out of eddies,
// sinks faster, and tumbles (its flat face's normal turns with the local swirl).
class Snow {
public:
    // tau from Stokes drag, rho d^2 / (18 mu), for ~0.5 mm plastic snow and ~1 mm PET glitter in
    // glycerin-thickened water: a few hundredths of a second. Much larger values centrifuge the
    // particles out of every eddy and pin them to the glass.
    struct Kind { float tau, settle, beta, flutter, release; };
    Kind kinds[2] = {
        {0.01f, 0.04f, 0.10f, 0.025f, 0.10f},   // snow
        {0.03f, 0.08f, 0.30f, 0.006f, 0.15f},   // glitter
    };
    Snow(int count, unsigned seed = 1, bool suspended = false, int glitter = 0);   // count snow + glitter
    void scatter();   // fill the globe with falling particles
    // frameAccel / alpha: the fictitious acceleration and angular acceleration of the shaken globe.
    void update(const Fluid3D& fluid, float dt, float time, glm::vec3 frameAccel = glm::vec3(0),
                glm::vec3 alpha = glm::vec3(0));
    int count() const { return int(pos.size()); }
    int restingCount() const;
    void restingSnowWorld(std::vector<glm::vec3>& out) const;   // world positions of resting snow flakes (not glitter)
    // The village turned by dTheta (radians, about the vertical axis): flakes resting on roofs and
    // trees ride along, and every resting flake is re-seated on whatever surface is now under it.
    void carryResting(float dTheta);
    void worldPositions(std::vector<glm::vec3>& out) const;
    // Per particle: (|omega| there, kind, random 0..1, 1) and the flat face's normal (world).
    void renderData(const Fluid3D& fluid, std::vector<glm::vec4>& color, std::vector<glm::vec3>& normal) const;

    float fallSpeed = 0.04f;      // legacy knobs, applied to snow: settle speed (fluid units / s),
    float flutterAmp = 0.025f;    // flutter, and the flow speed that lifts a resting flake
    float releaseSpeed = 0.10f;
private:
    std::vector<glm::vec3> pos, vel, normal;
    std::vector<unsigned char> kind;
    std::vector<glm::vec2> phase;
    std::vector<unsigned char> rest;
    unsigned seed_ = 1;
    void collide(glm::vec3& x, bool& rest) const;
};
