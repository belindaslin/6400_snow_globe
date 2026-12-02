// Headless checks: divergence after projection, and no flow through the glass.
#include "fluid/fluid3d.h"
#include "snow/particles.h"
#include "world.h"
#include <cstdio>
#include <cmath>

int main() {
    int fails = 0;
    for (int n : {32, 48}) {
        std::printf("N=%d\n", n);
        for (int iters : {10, 40, 160, 640}) {
            Fluid3D f(n);
            f.jacobiIters = iters;
            f.randomize(1, 1.0f);
            auto before = f.divergence();
            f.project();
            auto after = f.divergence();
            std::printf("  jacobi=%4d  mean|div| %.4f -> %.5f   max %.3f -> %.4f\n",
                        iters, before.meanAbs, after.meanAbs, before.maxAbs, after.maxAbs);
            if (iters == 640 && after.meanAbs > 0.02f * before.meanAbs) ++fails;
        }
    }
    // Shake: constant acceleration should not leak through the sphere and stay finite.
    Fluid3D f(32);
    for (int s = 0; s < 60; ++s) f.step(0.02f, {s < 10 ? 40.f : 0.f, 0.f, 0.f});
    auto d = f.divergence();
    auto vel = f.velocityAt({0.5f, 0.5f, 0.5f});
    std::printf("after shake: mean|div|=%.4f  center vel=(%.3f,%.3f,%.3f)\n",
                d.meanAbs, vel.x, vel.y, vel.z);
    if (!std::isfinite(vel.x) || std::fabs(vel.x) < 1e-4f) ++fails;
    // Snow: starts settled, a shake lifts it, and it settles again afterwards.
    Fluid3D g(32, world::kFluidR); Snow snow(2000);
    int start = snow.restingCount(); float t = 0; const float dt = 1.f / 60;
    for (int s = 0; s < 30; ++s, t += dt) { g.step(dt, {s < 20 ? 15.f : 0.f, 3.f, s < 20 ? 8.f : 0.f}); snow.update(g, dt, t); }
    int afterShake = snow.restingCount();
    for (int s = 0; s < 60 * 40; ++s, t += dt) { g.step(dt, {0, 0, 0}); snow.update(g, dt, t); }
    int settled = snow.restingCount();
    std::printf("snow resting: start %d, after shake %d, after 40s %d (of 2000)\n", start, afterShake, settled);
    if (start < 1990 || afterShake > start * 3 / 4 || settled < 1700) ++fails;
    std::puts(fails ? "FAIL" : "PASS");
    return fails;
}
