#include "snow/particles.h"
#include "world.h"
#include <cmath>
#include <random>

using glm::vec3;

Snow::Snow(int count, unsigned seed, bool suspended, int glitter)
    : pos(count + glitter), vel(count + glitter, vec3(0)), normal(count + glitter), kind(count + glitter, 0),
      phase(count + glitter), rest(count + glitter, 1), seed_(seed) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> U(0.f, 1.f);
    for (int i = 0; i < count + glitter; ++i) {
        kind[i] = i >= count;
        phase[i] = {U(rng) * 6.28f, U(rng) * 6.28f};
        normal[i] = glm::normalize(vec3(U(rng) - 0.5f, U(rng) - 0.5f, U(rng) - 0.5f) + vec3(0, 1e-3f, 0));
        // Start settled on the ground and roofs.
        float r = world::kGroundRadius * 0.97f * std::sqrt(U(rng)), a = U(rng) * 6.2832f;
        vec3 w{r * std::cos(a), 0.f, r * std::sin(a)};
        w.y = world::restHeight(w.x, w.z);
        pos[i] = world::toFluid(w);
    }
    if (suspended) scatter();
}

void Snow::scatter() {
    std::mt19937 rng(++seed_);
    std::uniform_real_distribution<float> U(-1.f, 1.f);
    for (size_t i = 0; i < pos.size(); ++i) {
        for (;;) {
            vec3 w{U(rng), U(rng), U(rng)};
            if (glm::length(w) > 0.95f || w.y < world::kGroundY + 0.02f) continue;
            vec3 f = world::toFluid(w);
            if (world::isObstacle(f.x, f.y, f.z)) continue;
            pos[i] = f; vel[i] = vec3(0); rest[i] = 0; break;
        }
    }
}

void Snow::restingSnowWorld(std::vector<glm::vec3>& out) const {
    out.clear();
    for (size_t i = 0; i < pos.size(); ++i)
        if (rest[i] && kind[i] == 0) out.push_back(world::toWorld(pos[i]));
}

int Snow::restingCount() const {
    int c = 0; for (auto r : rest) c += r; return c;
}

void Snow::carryResting(float dTheta) {
    const float c = std::cos(dTheta), s = std::sin(dTheta);
    for (size_t i = 0; i < pos.size(); ++i) {
        if (!rest[i]) continue;
        // The whole platform turns (ground, roofs, trees), so every resting flake rides along
        // (glm::rotate about +y) and keeps its spot in the village frame.
        vec3 w = world::toWorld(pos[i]);
        float x = w.x * c + w.z * s, z = -w.x * s + w.z * c;
        w.x = x; w.z = z;
        w.y = world::restHeight(w.x, w.z);
        pos[i] = world::toFluid(w);
    }
}

// Land on the roofs / ground (on their visible surfaces) and stay inside the glass.
void Snow::collide(vec3& x, bool& rest) const {
    vec3 w = world::toWorld(x);
    float y = world::restHeight(w.x, w.z);
    if (w.y <= y) { w.y = y; rest = true; }
    float len = glm::length(w);
    if (len > 0.97f) w *= 0.97f / len;
    // The raised snow disk is narrower than the glass at its height: keep low flakes over it.
    float r = std::hypot(w.x, w.z), rmax = 0.97f * world::kGroundRadius;
    if (w.y < world::kGroundTop + 0.05f && r > rmax) { w.x *= rmax / r; w.z *= rmax / r; }
    x = world::toFluid(w);
}

void Snow::update(const Fluid3D& fluid, float dt, float time, vec3 frameAccel, vec3 alpha) {
    kinds[0].settle = fallSpeed; kinds[0].flutter = flutterAmp; kinds[0].release = releaseSpeed;
    for (size_t i = 0; i < pos.size(); ++i) {
        const Kind& K = kinds[kind[i]];
        vec3 x = pos[i];
        auto uf = fluid.velocityAt({x.x, x.y, x.z});
        vec3 u(uf.x, uf.y, uf.z);
        if (rest[i]) {
            // A resting flake turns with the platform, so it feels the water's speed relative to it.
            vec3 platform = fluid.wallSpin * vec3(x.z - 0.5f, 0.f, -(x.x - 0.5f));
            if (glm::length(u - platform) <= K.release) continue;
            rest[i] = 0; vel[i] = u; x.y += 0.004f;   // lift off
        }
        // Semi-implicit drag (stable for any tau), then the relative push from shaking and settling.
        vec3 f = K.beta * (frameAccel - glm::cross(alpha, x - vec3(0.5f))) - vec3(0.f, K.settle / K.tau, 0.f);
        vel[i] = (vel[i] + dt * (u / K.tau + f)) / (1.f + dt / K.tau);
        x += dt * (vel[i] + K.flutter * vec3(std::sin(2.1f * time + phase[i].x), 0.f, std::cos(1.7f * time + phase[i].y)));
        // Tumbling: the face turns with half the local vorticity plus a slow spin of its own.
        auto w = fluid.vorticityVecAt({x.x, x.y, x.z});
        vec3 spin = 0.5f * vec3(w.x, w.y, w.z) + 2.f * vec3(std::sin(phase[i].x), std::cos(phase[i].y), std::sin(phase[i].x + phase[i].y));
        normal[i] = glm::normalize(normal[i] + dt * glm::cross(spin, normal[i]));
        bool r = false;
        collide(x, r);
        rest[i] = r;
        if (r) {
            vel[i] = vec3(0);
            if (kind[i] == 0)   // snow lies flat where it lands (glitter keeps its random tilt, for the sparkle)
                normal[i] = glm::normalize(vec3(0.3f * normal[i].x, 1.f, 0.3f * normal[i].z));
        }
        pos[i] = x;
    }
}

void Snow::worldPositions(std::vector<glm::vec3>& out) const {
    out.resize(pos.size());
    for (size_t i = 0; i < pos.size(); ++i) out[i] = world::toWorld(pos[i]);
}

void Snow::renderData(const Fluid3D& fluid, std::vector<glm::vec4>& color, std::vector<vec3>& nrm) const {
    color.resize(pos.size());
    nrm = normal;
    for (size_t i = 0; i < pos.size(); ++i)
        color[i] = {fluid.vorticityAt({pos[i].x, pos[i].y, pos[i].z}), float(kind[i]), phase[i].x / 6.28f, 1.f};
}
