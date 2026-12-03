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
            f.useCG = false;
            f.jacobiIters = iters;
            f.randomize(1, 1.0f);
            auto before = f.divergence();
            f.project();
            auto after = f.divergence();
            std::printf("  jacobi=%4d  mean|div| %.4f -> %.5f   max %.3f -> %.4f\n",
                        iters, before.meanAbs, after.meanAbs, before.maxAbs, after.maxAbs);
            if (iters == 640 && after.meanAbs > 0.02f * before.meanAbs) ++fails;
        }
        Fluid3D f(n);   // MIC(0)-preconditioned CG: should be divergence-free to ~1e-5 relative
        f.randomize(1, 1.0f);
        auto before = f.divergence();
        f.project();
        auto after = f.divergence();
        std::printf("  PCG %3d iters  mean|div| %.4f -> %.5f   max %.3f -> %.4f\n",
                    f.lastIters, before.meanAbs, after.meanAbs, before.maxAbs, after.maxAbs);
        if (after.meanAbs > 1e-4f * before.meanAbs || f.lastIters >= f.cgMaxIters) ++fails;
    }
    // Shake: constant acceleration should not leak through the sphere and stay finite.
    Fluid3D f(32);
    for (int s = 0; s < 60; ++s) f.step(0.02f, {s < 10 ? 40.f : 0.f, 0.f, 0.f});
    auto d = f.divergence();
    auto vel = f.velocityAt({0.5f, 0.5f, 0.5f});
    std::printf("after shake: mean|div|=%.4f  center vel=(%.3f,%.3f,%.3f)\n",
                d.meanAbs, vel.x, vel.y, vel.z);
    if (!std::isfinite(vel.x) || std::fabs(vel.x) < 1e-4f) ++fails;
    // Vorticity confinement: keeps more swirl alive after a shake, but the water must still calm down.
    float offMid = 0;
    for (float eps : {0.f, 2.f, 4.f, 8.f}) {
        Fluid3D c(32, world::kFluidR); c.vorticityEps = eps;
        float mid = 0, late = 0;
        for (int s = 0; s < 1200; ++s) {
            c.step(1.f / 60, {s < 15 ? 30.f : 0.f, s < 15 ? 8.f : 0.f, s < 15 ? 15.f * ((s / 5) % 2 ? 1 : -1) : 0.f});
            if (s == 299) mid = c.meanVorticity();
            if (s == 1199) late = c.meanVorticity();
        }
        std::printf("vorticity eps=%3.0f: mean|omega| at 5s %.3f, at 20s %.3f\n", eps, mid, late);
        if (eps == 0.f) offMid = mid;
        if (eps == 4.f && !(mid > 2.f * offMid && late < 0.2f)) { std::puts("  FAIL: default eps should keep swirl longer yet still decay"); ++fails; }
        if (!std::isfinite(late)) ++fails;
    }
    // Snow: starts settled; twisting the globe spreads flakes through its volume; then they settle again.
    Fluid3D g(32, world::kFluidR, world::isObstacle); g.vorticityEps = 4.f; Snow snow(2000);
    int start = snow.restingCount(); float t = 0; const float dt = 1.f / 60;
    std::vector<glm::vec3> wp; int aloft = 0;
    for (int s = 0; s < 60 * 40; ++s, t += dt) {
        glm::vec3 al = s < 90 ? glm::vec3(std::sin(t * 13.f), std::sin(t * 11.f + 1.f), std::cos(t * 9.f)) * 200.f : glm::vec3(0);
        g.step(dt, {0, 0, 0}, {al.x, al.y, al.z}); snow.update(g, dt, t);
        if (s == 179) { snow.worldPositions(wp); for (auto& p : wp) aloft += p.y > -0.3f; }
    }
    int settled = snow.restingCount();
    std::printf("snow: resting at start %d; above lower third 3s after twist %d; resting after 40s %d (of 2000)\n", start, aloft, settled);
    if (start < 1990 || aloft < 700 || settled < 1900) ++fails;
    std::puts(fails ? "FAIL" : "PASS");
    return fails;
}
