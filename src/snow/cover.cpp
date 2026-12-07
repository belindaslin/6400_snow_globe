#include "snow/cover.h"
#include "world.h"
#include <algorithm>
#include <cmath>

void CoverField::update(const std::vector<glm::vec3>& restWorld, float dt) {
    constexpr int kRad = 3;
    constexpr float kSigma = 1.6f;   // cells (~0.02 world units: about a flake)
    static float kernel[2 * kRad + 1][2 * kRad + 1];
    static bool init = false;
    if (!init) {
        for (int j = -kRad; j <= kRad; ++j) for (int i = -kRad; i <= kRad; ++i)
            kernel[j + kRad][i + kRad] = std::exp(-(i * i + j * j) / (2.f * kSigma * kSigma));
        init = true;
    }
    std::fill(density_.begin(), density_.end(), 0.f);
    for (const glm::vec3& w : restWorld) {
        glm::vec2 l = world::toVillage(w.x, w.z);   // into the village's frame
        int cx = int(std::floor((l.x + kHalf) / (2.f * kHalf) * R)), cz = int(std::floor((l.y + kHalf) / (2.f * kHalf) * R));
        for (int j = -kRad; j <= kRad; ++j) for (int i = -kRad; i <= kRad; ++i) {
            int x = cx + i, z = cz + j;
            if (x < 0 || z < 0 || x >= R || z >= R) continue;
            density_[z * R + x] += kernel[j + kRad][i + kRad];
        }
    }
    const float k = 0.15f * strength;
    const float up = 1.f - std::exp(-dt / std::max(growTime, 1e-3f)), down = 1.f - std::exp(-dt / std::max(clearTime, 1e-3f));
    for (int c = 0; c < R * R; ++c) {
        float target = 1.f - std::exp(-k * density_[c]);
        v[c] += (target - v[c]) * (target > v[c] ? up : down);
    }
}

float CoverField::mean() const {
    double s = 0; int n = 0;
    for (int z = 0; z < R; ++z) for (int x = 0; x < R; ++x) {
        float wx = (x + 0.5f) / R * 2.f * kHalf - kHalf, wz = (z + 0.5f) / R * 2.f * kHalf - kHalf;
        if (std::hypot(wx, wz) < world::kGroundRadius * 0.9f) { s += v[z * R + x]; ++n; }
    }
    return n ? float(s / n) : 0.f;
}
