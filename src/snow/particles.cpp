#include "snow/particles.h"
#include "world.h"
#include <cmath>
#include <random>

using glm::vec3;

Snow::Snow(int n, unsigned seed, bool suspended) : pos(n), phase(n), rest(n, 1), seed_(seed) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> U(0.f, 1.f);
    for (int i = 0; i < n; ++i) {
        phase[i] = {U(rng) * 6.28f, U(rng) * 6.28f};
        // Start settled on the ground, outside the house footprints.
        for (;;) {
            float r = world::kGroundRadius * 0.97f * std::sqrt(U(rng)), a = U(rng) * 6.2832f;
            vec3 w{r * std::cos(a), world::kGroundY, r * std::sin(a)};
            bool inside = false;
            for (auto& h : world::houses())
                if (std::fabs(w.x - h.x) < h.w * 0.5f && std::fabs(w.z - h.z) < h.d * 0.5f) inside = true;
            if (!inside) { pos[i] = world::toFluid(w); break; }
        }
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
            pos[i] = f; rest[i] = 0; break;
        }
    }
}

int Snow::restingCount() const {
    int c = 0; for (auto r : rest) c += r; return c;
}

vec3 Snow::velocity(const Fluid3D& f, const vec3& x, float t, const glm::vec2& ph) const {
    auto u = f.velocityAt({x.x, x.y, x.z});
    return vec3(u.x, u.y, u.z) + vec3(0.f, -fallSpeed, 0.f) +
           flutterAmp * vec3(std::sin(2.1f * t + ph.x), 0.f, std::cos(1.7f * t + ph.y));
}

// Land on the ground / house roofs and stay inside the glass.
void Snow::collide(vec3& x, bool& rest) const {
    vec3 w = world::toWorld(x);
    for (auto& h : world::houses()) {
        float top = world::kGroundY + h.h;
        if (std::fabs(w.x - h.x) < h.w * 0.5f && std::fabs(w.z - h.z) < h.d * 0.5f &&
            w.y < top && w.y > world::kGroundY) { w.y = top; rest = true; }
    }
    if (w.y <= world::kGroundY) { w.y = world::kGroundY; rest = true; }
    float len = glm::length(w);
    if (len > 0.97f) w *= 0.97f / len;
    x = world::toFluid(w);
}

void Snow::update(const Fluid3D& fluid, float dt, float time) {
    for (size_t i = 0; i < pos.size(); ++i) {
        vec3 x = pos[i];
        if (rest[i]) {
            auto u = fluid.velocityAt({x.x, x.y, x.z});
            if (std::sqrt(u.x * u.x + u.y * u.y + u.z * u.z) > releaseSpeed) {
                rest[i] = 0; x.y += 0.004f;   // lift off
            } else continue;
        }
        vec3 k1 = velocity(fluid, x, time, phase[i]);
        vec3 k2 = velocity(fluid, x + 0.5f * dt * k1, time + 0.5f * dt, phase[i]);
        x += dt * k2;
        bool r = false;
        collide(x, r);
        rest[i] = r;
        pos[i] = x;
    }
}

void Snow::worldPositions(std::vector<glm::vec3>& out) const {
    out.resize(pos.size());
    for (size_t i = 0; i < pos.size(); ++i) out[i] = world::toWorld(pos[i]);
}

void Snow::vorticities(const Fluid3D& fluid, std::vector<float>& out) const {
    out.resize(pos.size());
    for (size_t i = 0; i < pos.size(); ++i) out[i] = fluid.vorticityAt({pos[i].x, pos[i].y, pos[i].z});
}
