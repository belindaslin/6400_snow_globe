// Headless checks: divergence after projection, and no flow through the glass.
#include "fluid/fluid3d.h"
#include "snow/particles.h"
#include "snow/cover.h"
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
    // Spinning village: the solid mask is rebuilt every step and resting flakes ride the roofs.
    {
        world::setVillageAngle(0.f);
        Fluid3D g2(32, world::kFluidR, world::isObstacle); g2.vorticityEps = 4.f; Snow sn(2000);
        int changed = 0, n3 = 32 * 32 * 32, solidCells0 = 0;
        for (int c = 0; c < n3; ++c) solidCells0 += g2.isSolid(c % 32, (c / 32) % 32, c / (32 * 32));
        float t2 = 0; const float spin = 0.6f;   // fast: 2x the app default, a full turn in ~10 s
        for (int s = 0; s < 60 * 12; ++s, t2 += dt) {
            world::setVillageAngle(world::villageAngle + spin * dt);
            changed += g2.rebuildSolid();
            sn.carryResting(spin * dt);
            glm::vec3 al = s < 60 ? glm::vec3(std::sin(t2 * 13.f), std::sin(t2 * 11.f + 1.f), std::cos(t2 * 9.f)) * 200.f : glm::vec3(0);
            g2.step(dt, {0, 0, 0}, {al.x, al.y, al.z}); sn.update(g2, dt, t2);
        }
        int solidCells1 = 0, buried = 0;
        for (int c = 0; c < n3; ++c) solidCells1 += g2.isSolid(c % 32, (c / 32) % 32, c / (32 * 32));
        std::vector<glm::vec3> wp2; sn.worldPositions(wp2);
        for (auto& p : wp2) { glm::vec3 f = world::toFluid(p); buried += world::isObstacle(f.x, f.y, f.z); }
        auto d = g2.divergence();
        std::printf("spinning village: %d cells changed, solid %d -> %d, mean|div| %.5f, flakes inside walls %d/2000\n",
                    changed, solidCells0, solidCells1, d.meanAbs, buried);
        if (changed < 100 || !std::isfinite(d.meanAbs) || d.meanAbs > 0.05f || buried > 20) { std::puts("  FAIL: spinning village"); ++fails; }
        world::setVillageAngle(0.f);
    }
    // Moving boundary: a spinning village must put angular momentum into the water, in the same
    // sense as its turn (L_y = sum r_z u_x - r_x u_z > 0 for wallSpin > 0), and none when still.
    {
        auto run = [&](float spin, float& L, float& wallErr) {
            world::setVillageAngle(0.f);
            Fluid3D g3(32, world::kFluidR, world::isObstacle, world::isCabin);
            for (int s = 0; s < 60 * 6; ++s) {
                g3.wallSpin = spin;
                world::setVillageAngle(world::villageAngle + spin * dt);
                g3.rebuildSolid();
                g3.step(dt, {0, 0, 0});
            }
            L = 0;
            for (int k = 0; k < 32; ++k) for (int i = 0; i < 32; ++i) for (int j = 0; j < 32; ++j) {
                if (g3.isSolid(i, j, k)) continue;
                float x = (i + .5f) / 32, y = (j + .5f) / 32, z = (k + .5f) / 32;
                auto u = g3.velocityAt({x, y, z});
                L += (z - .5f) * u.x - (x - .5f) * u.z;
            }
            auto dv = g3.divergence(); wallErr = dv.meanAbs;
            world::setVillageAngle(0.f);
        };
        float Lspin, Lrest, e1, e2;
        run(0.6f, Lspin, e1); run(0.f, Lrest, e2);
        std::printf("moving boundary: angular momentum %.4f spinning (mean|div| %.5f) vs %.4f still\n", Lspin, e1, Lrest);
        if (!(Lspin > 0.01f) || std::fabs(Lrest) > 1e-3f || !(e1 < 0.05f)) { std::puts("  FAIL: moving boundary"); ++fails; }
    }
    // Accumulated snow: cover builds where flakes rest, and clears when a shake lifts them.
    {
        world::setVillageAngle(0.f);
        Fluid3D g4(32, world::kFluidR, world::isObstacle, world::isCabin); g4.vorticityEps = 4.f;
        Snow sn4(4000);                                   // starts settled on the ground and roofs
        CoverField cf; std::vector<glm::vec3> rest;
        float t4 = 0; float built = 0, cleared = 1e9f, again = 0;
        for (int s = 0; s < 60 * 40; ++s, t4 += dt) {
            glm::vec3 al = s >= 300 && s < 390 ? glm::vec3(std::sin(t4 * 13.f), std::sin(t4 * 11.f + 1.f), std::cos(t4 * 9.f)) * 200.f : glm::vec3(0);
            g4.step(dt, {0, 0, 0}, {al.x, al.y, al.z}); sn4.update(g4, dt, t4);
            sn4.restingSnowWorld(rest); cf.update(rest, dt);
            if (s == 299) built = cf.mean();
            if (s >= 300 && s < 600) cleared = std::min(cleared, cf.mean());
        }
        again = cf.mean();
        std::printf("snow cover (mean over the ground): settled %.3f -> min after the shake %.3f -> resettled %.3f\n", built, cleared, again);
        if (!(built > 0.3f) || !(cleared < 0.6f * built) || !(again > 0.7f * built)) { std::puts("  FAIL: snow cover"); ++fails; }
    }
    std::puts(fails ? "FAIL" : "PASS");
    return fails;
}
