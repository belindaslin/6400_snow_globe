#include "fluid/fluid3d.h"
#include <algorithm>
#include <cmath>
#include <random>

using Vec3 = Fluid3D::Vec3;

Fluid3D::Fluid3D(int n, float sphereRadius, std::function<bool(float, float, float)> extraSolid,
                 std::function<bool(float, float, float)> movingSolid)
    : N(n), H(1.0f / n), R(sphereRadius), extraSolid_(std::move(extraSolid)), movingSolid_(std::move(movingSolid)),
      solid(n * n * n, 0), moving(n * n * n, 0),
      u((n + 1) * n * n, 0.f), v(n * (n + 1) * n, 0.f), w(n * n * (n + 1), 0.f),
      u0(u.size()), v0(v.size()), w0(w.size()),
      p(n * n * n, 0.f), div(n * n * n, 0.f), pTmp(n * n * n, 0.f),
      cvx(n * n * n), cvy(n * n * n), cvz(n * n * n), ox(n * n * n), oy(n * n * n), oz(n * n * n), om(n * n * n) {
    for (int k = 0; k < N; ++k)
        for (int j = 0; j < N; ++j)
            for (int i = 0; i < N; ++i) {
                solid[cidx(i, j, k)] = computeSolid(i, j, k);
                moving[cidx(i, j, k)] = computeMoving(i, j, k);
            }
    buildPreconditioner();
}

bool Fluid3D::computeMoving(int i, int j, int k) const {
    if (!movingSolid_) return false;
    float x = (i + 0.5f) * H - 0.5f, y = (j + 0.5f) * H - 0.5f, z = (k + 0.5f) * H - 0.5f;
    return x * x + y * y + z * z <= R * R && movingSolid_(x + 0.5f, y + 0.5f, z + 0.5f);
}

bool Fluid3D::computeSolid(int i, int j, int k) const {
    float x = (i + 0.5f) * H - 0.5f, y = (j + 0.5f) * H - 0.5f, z = (k + 0.5f) * H - 0.5f;
    if (x * x + y * y + z * z > R * R) return true;
    return extraSolid_ && extraSolid_(x + 0.5f, y + 0.5f, z + 0.5f);
}

int Fluid3D::rebuildSolid() {
    int changed = 0;
    for (int k = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i) {
        int c = cidx(i, j, k);
        bool s = computeSolid(i, j, k);
        moving[c] = computeMoving(i, j, k);
        if (s == bool(solid[c])) continue;
        solid[c] = s; p[c] = 0.f; ++changed;
    }
    if (changed) {
        dragDirty = true;
        enforceBoundary();      // zero the faces that just closed
        buildPreconditioner();  // the pressure matrix's stencil changed
    }
    return changed;
}

// Distance (in cells, 6-neighbour chamfer sweeps through fluid cells) from the nearest village
// cell, turned into a smooth weight: 1 at the village, 0 at dragReach.
void Fluid3D::buildDragField() {
    const int n3 = N * N * N;
    const float far = 1e9f, reachCells = std::max(dragReach / H, 1e-3f);
    std::vector<float> d(n3, far);
    for (int c = 0; c < n3; ++c) if (moving[c]) d[c] = 0.f;
    auto relax = [&](int i, int j, int k, int ni, int nj, int nk) {
        if (ni < 0 || nj < 0 || nk < 0 || ni >= N || nj >= N || nk >= N) return;
        int c = cidx(i, j, k);
        if (solid[c] && !moving[c]) return;   // the glass and base don't conduct the village's influence
        d[c] = std::min(d[c], d[cidx(ni, nj, nk)] + 1.f);
    };
    for (int k = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i) {
        relax(i, j, k, i - 1, j, k); relax(i, j, k, i, j - 1, k); relax(i, j, k, i, j, k - 1);
    }
    for (int k = N - 1; k >= 0; --k) for (int j = N - 1; j >= 0; --j) for (int i = N - 1; i >= 0; --i) {
        relax(i, j, k, i + 1, j, k); relax(i, j, k, i, j + 1, k); relax(i, j, k, i, j, k + 1);
    }
    dragW.assign(n3, 0.f);
    for (int c = 0; c < n3; ++c) {
        if (solid[c]) continue;
        float t = 1.f - std::clamp(d[c] / reachCells, 0.f, 1.f);
        dragW[c] = t * t * (3.f - 2.f * t);
    }
    dragDirty = false; dragReachBuilt = dragReach;
}

void Fluid3D::applyVillageDrag(float dt) {
    if (dragStrength <= 0.f || wallSpin == 0.f) return;
    if (dragDirty || dragReachBuilt != dragReach) buildDragField();
    auto wgt = [&](int i, int j, int k) { return (i < 0 || j < 0 || k < 0 || i >= N || j >= N || k >= N) ? 0.f : dragW[cidx(i, j, k)]; };
    // u faces relax toward wallSpin*r_z, w faces toward -wallSpin*r_x (omega x r about the globe's axis).
    for (int k = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i <= N; ++i) {
        if (!uOpen(i, j, k)) continue;
        float wg = 0.5f * (wgt(i - 1, j, k) + wgt(i, j, k));
        if (wg <= 0.f) continue;
        float target = wallSpin * ((k + 0.5f) * H - 0.5f), a = 1.f - std::exp(-dragStrength * wg * dt);
        u[uidx(i, j, k)] += (target - u[uidx(i, j, k)]) * a;
    }
    for (int k = 0; k <= N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i) {
        if (!wOpen(i, j, k)) continue;
        float wg = 0.5f * (wgt(i, j, k - 1) + wgt(i, j, k));
        if (wg <= 0.f) continue;
        float target = -wallSpin * ((i + 0.5f) * H - 0.5f), a = 1.f - std::exp(-dragStrength * wg * dt);
        w[widx(i, j, k)] += (target - w[widx(i, j, k)]) * a;
    }
}

// Matrix of  sum_open_nb (p_c - p_nb) = -h^2 div : diagonal = #open faces, -1 per open face.
void Fluid3D::buildPreconditioner() {
    int n3 = N * N * N;
    Adiag.assign(n3, 0.f); Ax.assign(n3, 0.f); Ay.assign(n3, 0.f); Az.assign(n3, 0.f);
    precon.assign(n3, 0.f); cgR.assign(n3, 0.f); cgZ.assign(n3, 0.f); cgS.assign(n3, 0.f); cgQ.assign(n3, 0.f);
    for (int k = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i) {
        int c = cidx(i, j, k);
        if (solid[c]) continue;
        Adiag[c] = float(uOpen(i, j, k) + uOpen(i + 1, j, k) + vOpen(i, j, k) + vOpen(i, j + 1, k) + wOpen(i, j, k) + wOpen(i, j, k + 1));
        Ax[c] = uOpen(i + 1, j, k) ? -1.f : 0.f;
        Ay[c] = vOpen(i, j + 1, k) ? -1.f : 0.f;
        Az[c] = wOpen(i, j, k + 1) ? -1.f : 0.f;
    }
    const float tau = 0.97f, sigma = 0.25f;   // modified-IC tuning and safety threshold
    auto P = [&](int i, int j, int k) { return (i < 0 || j < 0 || k < 0) ? 0.f : precon[cidx(i, j, k)]; };
    auto A = [&](const std::vector<float>& a, int i, int j, int k) { return (i < 0 || j < 0 || k < 0) ? 0.f : a[cidx(i, j, k)]; };
    for (int k = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i) {
        int c = cidx(i, j, k);
        if (solid[c] || Adiag[c] == 0.f) continue;
        float xi = A(Ax, i - 1, j, k) * P(i - 1, j, k), yj = A(Ay, i, j - 1, k) * P(i, j - 1, k), zk = A(Az, i, j, k - 1) * P(i, j, k - 1);
        float e = Adiag[c] - xi * xi - yj * yj - zk * zk
                  - tau * (A(Ax, i - 1, j, k) * (A(Ay, i - 1, j, k) + A(Az, i - 1, j, k)) * P(i - 1, j, k) * P(i - 1, j, k) +
                           A(Ay, i, j - 1, k) * (A(Ax, i, j - 1, k) + A(Az, i, j - 1, k)) * P(i, j - 1, k) * P(i, j - 1, k) +
                           A(Az, i, j, k - 1) * (A(Ax, i, j, k - 1) + A(Ay, i, j, k - 1)) * P(i, j, k - 1) * P(i, j, k - 1));
        if (e < sigma * Adiag[c]) e = Adiag[c];
        precon[c] = 1.f / std::sqrt(e);
    }
}

// z = (L L^T)^-1 r with the incomplete-Cholesky factor: forward then backward substitution.
// Index strides: +x = 1, +y = N, +z = N*N; couplings across the domain edge are 0.
void Fluid3D::applyPreconditioner(const std::vector<float>& r, std::vector<float>& z) {
    const int sy = N, sz = N * N;
    std::vector<float>& q = cgQ;
    for (int k = 0, c = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i, ++c) {
        if (solid[c]) continue;
        float t = r[c];
        if (i > 0) t -= Ax[c - 1] * precon[c - 1] * q[c - 1];
        if (j > 0) t -= Ay[c - sy] * precon[c - sy] * q[c - sy];
        if (k > 0) t -= Az[c - sz] * precon[c - sz] * q[c - sz];
        q[c] = t * precon[c];
    }
    for (int k = N - 1, c = N * N * N - 1; k >= 0; --k) for (int j = N - 1; j >= 0; --j) for (int i = N - 1; i >= 0; --i, --c) {
        if (solid[c]) continue;
        float t = q[c];
        if (i + 1 < N) t -= Ax[c] * precon[c] * z[c + 1];
        if (j + 1 < N) t -= Ay[c] * precon[c] * z[c + sy];
        if (k + 1 < N) t -= Az[c] * precon[c] * z[c + sz];
        z[c] = t * precon[c];
    }
}

void Fluid3D::applyA(const std::vector<float>& s, std::vector<float>& out) const {
    const int sy = N, sz = N * N;
    for (int k = 0, c = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i, ++c) {
        if (solid[c]) continue;
        float v = Adiag[c] * s[c];
        if (i + 1 < N) v += Ax[c] * s[c + 1];
        if (j + 1 < N) v += Ay[c] * s[c + sy];
        if (k + 1 < N) v += Az[c] * s[c + sz];
        if (i > 0) v += Ax[c - 1] * s[c - 1];
        if (j > 0) v += Ay[c - sy] * s[c - sy];
        if (k > 0) v += Az[c - sz] * s[c - sz];
        out[c] = v;
    }
}

// Solve A p = -h^2 div by PCG, warm-started from last frame's pressure. The closed container
// makes A singular (constant pressures are free), so the right-hand side's mean is removed.
void Fluid3D::solvePressureCG() {
    int n3 = N * N * N, fluidCells = 0;
    double mean = 0;
    for (int c = 0; c < n3; ++c) if (!solid[c]) { mean += -H * H * div[c]; ++fluidCells; }
    mean /= std::max(fluidCells, 1);
    std::vector<float>& r = cgR; std::vector<float>& z = cgZ; std::vector<float>& s = cgS;
    // Constants are in A's null space, so the warm start's mean can drift unchecked (and then swamps the
    // tiny residual of a nearly still fluid). Pin it to zero.
    double pm = 0;
    for (int c = 0; c < n3; ++c) if (!solid[c]) pm += p[c];
    pm /= std::max(fluidCells, 1);
    for (int c = 0; c < n3; ++c) if (!solid[c]) p[c] -= float(pm);
    applyA(p, z);
    float bmax = 0.f, rmax = 0.f, pmax = 0.f;
    for (int c = 0; c < n3; ++c) pmax = std::max(pmax, std::fabs(p[c]));
    for (int c = 0; c < n3; ++c) {
        float b = solid[c] ? 0.f : float(-H * H * div[c] - mean);
        r[c] = solid[c] ? 0.f : b - z[c];
        bmax = std::max(bmax, std::fabs(b)); rmax = std::max(rmax, std::fabs(r[c]));
    }
    lastIters = 0;
    // Floors: 1e-12 avoids 0/0 when the water is still; ~6*eps*max|p| is the float round-off in A*p, below which
    // the residual cannot shrink (without it a warm-started p much larger than b makes CG chase noise and blow up).
    const float stop = std::max({cgTolerance * bmax, 1e-12f, 8e-7f * pmax});
    if (rmax <= stop) return;
    applyPreconditioner(r, z);
    s = z;
    double rho = 0; for (int c = 0; c < n3; ++c) rho += double(z[c]) * r[c];
    for (lastIters = 1; lastIters <= cgMaxIters; ++lastIters) {
        applyA(s, z);
        double sz = 0; for (int c = 0; c < n3; ++c) sz += double(s[c]) * z[c];
        if (sz == 0) break;
        float alpha = float(rho / sz);
        rmax = 0.f;
        for (int c = 0; c < n3; ++c) { p[c] += alpha * s[c]; r[c] -= alpha * z[c]; rmax = std::max(rmax, std::fabs(r[c])); }
        if (rmax <= stop) break;
        applyPreconditioner(r, z);
        double rhoNew = 0; for (int c = 0; c < n3; ++c) rhoNew += double(z[c]) * r[c];
        if (rho == 0) break;
        float beta = float(rhoNew / rho);
        rho = rhoNew;
        for (int c = 0; c < n3; ++c) s[c] = z[c] + beta * s[c];
    }
}

bool Fluid3D::cellSolid(int i, int j, int k) const {
    if (i < 0 || j < 0 || k < 0 || i >= N || j >= N || k >= N) return true;
    return solid[cidx(i, j, k)];
}
// A face is open only if both cells it separates are fluid.
bool Fluid3D::uOpen(int i, int j, int k) const { return !cellSolid(i - 1, j, k) && !cellSolid(i, j, k); }
bool Fluid3D::vOpen(int i, int j, int k) const { return !cellSolid(i, j - 1, k) && !cellSolid(i, j, k); }
bool Fluid3D::wOpen(int i, int j, int k) const { return !cellSolid(i, j, k - 1) && !cellSolid(i, j, k); }

// Closed faces hold the wall's normal velocity: 0 for the glass and base, omega x r where water
// touches the turning village. With omega = wallSpin * y_hat and r from the globe's axis,
// omega x r = wallSpin * (r_z, 0, -r_x), so only u and w faces can move.
void Fluid3D::enforceBoundary() {
    // True if the face between cells a and b is a moving wall: one side village, the other water.
    auto wall = [&](int ai, int aj, int ak, int bi, int bj, int bk) {
        if (wallSpin == 0.f) return false;
        bool ina = ai >= 0 && aj >= 0 && ak >= 0 && ai < N && aj < N && ak < N;
        bool inb = bi >= 0 && bj >= 0 && bk >= 0 && bi < N && bj < N && bk < N;
        if (!ina || !inb) return false;
        int a = cidx(ai, aj, ak), b = cidx(bi, bj, bk);
        return (moving[a] && !solid[b]) || (moving[b] && !solid[a]);
    };
    for (int k = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i <= N; ++i)
        if (!uOpen(i, j, k))
            u[uidx(i, j, k)] = wall(i - 1, j, k, i, j, k) ? wallSpin * ((k + 0.5f) * H - 0.5f) : 0.f;
    for (int k = 0; k < N; ++k) for (int j = 0; j <= N; ++j) for (int i = 0; i < N; ++i)
        if (!vOpen(i, j, k)) v[vidx(i, j, k)] = 0.f;
    for (int k = 0; k <= N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i)
        if (!wOpen(i, j, k))
            w[widx(i, j, k)] = wall(i, j, k - 1, i, j, k) ? -wallSpin * ((i + 0.5f) * H - 0.5f) : 0.f;
}

// Trilinear sample of a face-centered field, grid coords (gx,gy,gz), clamped.
float Fluid3D::sample(const std::vector<float>& f, int nx, int ny, int nz,
                      float gx, float gy, float gz) {
    gx = std::clamp(gx, 0.f, float(nx - 1)); gy = std::clamp(gy, 0.f, float(ny - 1));
    gz = std::clamp(gz, 0.f, float(nz - 1));
    int i = std::min(int(gx), nx - 2 < 0 ? 0 : nx - 2), j = std::min(int(gy), ny - 2 < 0 ? 0 : ny - 2);
    int k = std::min(int(gz), nz - 2 < 0 ? 0 : nz - 2);
    float fx = gx - i, fy = gy - j, fz = gz - k;
    auto at = [&](int a, int b, int c) { return f[(c * ny + b) * nx + a]; };
    float c00 = at(i, j, k) * (1 - fx) + at(i + 1, j, k) * fx;
    float c10 = at(i, j + 1, k) * (1 - fx) + at(i + 1, j + 1, k) * fx;
    float c01 = at(i, j, k + 1) * (1 - fx) + at(i + 1, j, k + 1) * fx;
    float c11 = at(i, j + 1, k + 1) * (1 - fx) + at(i + 1, j + 1, k + 1) * fx;
    return (c00 * (1 - fy) + c10 * fy) * (1 - fz) + (c01 * (1 - fy) + c11 * fy) * fz;
}

Vec3 Fluid3D::velocityAtRaw(const Vec3& q, const std::vector<float>& U,
                            const std::vector<float>& V, const std::vector<float>& W) const {
    float ix = q.x / H, iy = q.y / H, iz = q.z / H;
    return {sample(U, N + 1, N, N, ix, iy - 0.5f, iz - 0.5f),
            sample(V, N, N + 1, N, ix - 0.5f, iy, iz - 0.5f),
            sample(W, N, N, N + 1, ix - 0.5f, iy - 0.5f, iz)};
}
Vec3 Fluid3D::velocityAt(const Vec3& q) const { return velocityAtRaw(q, u, v, w); }

void Fluid3D::addAcceleration(float dt, Vec3 a, Vec3 al) {
    // force at position (x,y,z): a - alpha x (p - center)
    auto fx = [&](float x, float y, float z) { return a.x - (al.y * (z - .5f) - al.z * (y - .5f)); };
    auto fy = [&](float x, float y, float z) { return a.y - (al.z * (x - .5f) - al.x * (z - .5f)); };
    auto fz = [&](float x, float y, float z) { return a.z - (al.x * (y - .5f) - al.y * (x - .5f)); };
    for (int k = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i <= N; ++i)
        if (uOpen(i, j, k)) u[uidx(i, j, k)] += dt * fx(i * H, (j + .5f) * H, (k + .5f) * H);
    for (int k = 0; k < N; ++k) for (int j = 0; j <= N; ++j) for (int i = 0; i < N; ++i)
        if (vOpen(i, j, k)) v[vidx(i, j, k)] += dt * fy((i + .5f) * H, j * H, (k + .5f) * H);
    for (int k = 0; k <= N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i)
        if (wOpen(i, j, k)) w[widx(i, j, k)] += dt * fz((i + .5f) * H, (j + .5f) * H, k * H);
}

// Implicit diffusion, one velocity component at a time. For each open face:
//   (1 + 6a) f = f0 + a * sum(neighbour faces),  a = nu*dt/h^2,
// where neighbours that are closed faces contribute 0 (no-slip). Gauss-Seidel sweeps.
void Fluid3D::diffuse(float dt) {
    if (viscosity <= 0.f || diffuseIters <= 0) return;
    const float a = viscosity * dt / (H * H);
    auto run = [&](std::vector<float>& f, int nx, int ny, int nz, auto open) {
        std::vector<float> f0 = f;
        auto idx = [&](int i, int j, int k) { return (k * ny + j) * nx + i; };
        auto nb = [&](int i, int j, int k) {
            if (i < 0 || j < 0 || k < 0 || i >= nx || j >= ny || k >= nz) return 0.f;
            return f[idx(i, j, k)];   // closed faces hold the wall velocity (0 at the glass)
        };
        for (int it = 0; it < diffuseIters; ++it)
            for (int k = 0; k < nz; ++k) for (int j = 0; j < ny; ++j) for (int i = 0; i < nx; ++i) {
                if (!open(i, j, k)) continue;
                float s = nb(i - 1, j, k) + nb(i + 1, j, k) + nb(i, j - 1, k) + nb(i, j + 1, k) +
                          nb(i, j, k - 1) + nb(i, j, k + 1);
                f[idx(i, j, k)] = (f0[idx(i, j, k)] + a * s) / (1.f + 6.f * a);
            }
    };
    run(u, N + 1, N, N, [&](int i, int j, int k) { return uOpen(i, j, k); });
    run(v, N, N + 1, N, [&](int i, int j, int k) { return vOpen(i, j, k); });
    run(w, N, N, N + 1, [&](int i, int j, int k) { return wOpen(i, j, k); });
}

// Semi-Lagrangian advection with an RK2 (midpoint) backtrace.
void Fluid3D::advect(float dt) {
    u0 = u; v0 = v; w0 = w;
    auto back = [&](Vec3 x) {
        Vec3 k1 = velocityAtRaw(x, u0, v0, w0);
        Vec3 mid{x.x - 0.5f * dt * k1.x, x.y - 0.5f * dt * k1.y, x.z - 0.5f * dt * k1.z};
        Vec3 k2 = velocityAtRaw(mid, u0, v0, w0);
        return Vec3{x.x - dt * k2.x, x.y - dt * k2.y, x.z - dt * k2.z};
    };
    for (int k = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i <= N; ++i) {
        if (!uOpen(i, j, k)) continue;
        Vec3 q = back({i * H, (j + 0.5f) * H, (k + 0.5f) * H});
        u[uidx(i, j, k)] = velocityAtRaw(q, u0, v0, w0).x;
    }
    for (int k = 0; k < N; ++k) for (int j = 0; j <= N; ++j) for (int i = 0; i < N; ++i) {
        if (!vOpen(i, j, k)) continue;
        Vec3 q = back({(i + 0.5f) * H, j * H, (k + 0.5f) * H});
        v[vidx(i, j, k)] = velocityAtRaw(q, u0, v0, w0).y;
    }
    for (int k = 0; k <= N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i) {
        if (!wOpen(i, j, k)) continue;
        Vec3 q = back({(i + 0.5f) * H, (j + 0.5f) * H, k * H});
        w[widx(i, j, k)] = velocityAtRaw(q, u0, v0, w0).z;
    }
}

// Pressure projection. Solves  sum_nb (q_nb - q_c) = h^2 * div  over open faces
// (Neumann at the glass) with Jacobi, then subtracts grad q from open faces.
void Fluid3D::project() {
    enforceBoundary();
    for (int k = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i) {
        if (solid[cidx(i, j, k)]) { div[cidx(i, j, k)] = 0.f; continue; }
        div[cidx(i, j, k)] = (u[uidx(i + 1, j, k)] - u[uidx(i, j, k)] +
                              v[vidx(i, j + 1, k)] - v[vidx(i, j, k)] +
                              w[widx(i, j, k + 1)] - w[widx(i, j, k)]) / H;
    }
    // p carries over from the previous frame as a warm start.
    const float h2 = H * H;
    if (useCG) solvePressureCG();
    else lastIters = jacobiIters;
    for (int it = 0; it < (useCG ? 0 : jacobiIters); ++it) {
        for (int k = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i) {
            int c = cidx(i, j, k);
            if (solid[c]) { pTmp[c] = 0.f; continue; }
            float sum = 0.f; int cnt = 0;
            if (uOpen(i, j, k))     { sum += p[cidx(i - 1, j, k)]; ++cnt; }
            if (uOpen(i + 1, j, k)) { sum += p[cidx(i + 1, j, k)]; ++cnt; }
            if (vOpen(i, j, k))     { sum += p[cidx(i, j - 1, k)]; ++cnt; }
            if (vOpen(i, j + 1, k)) { sum += p[cidx(i, j + 1, k)]; ++cnt; }
            if (wOpen(i, j, k))     { sum += p[cidx(i, j, k - 1)]; ++cnt; }
            if (wOpen(i, j, k + 1)) { sum += p[cidx(i, j, k + 1)]; ++cnt; }
            pTmp[c] = cnt ? (sum - h2 * div[c]) / cnt : 0.f;
        }
        p.swap(pTmp);
    }
    for (int k = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i <= N; ++i)
        if (uOpen(i, j, k)) u[uidx(i, j, k)] -= (p[cidx(i, j, k)] - p[cidx(i - 1, j, k)]) / H;
    for (int k = 0; k < N; ++k) for (int j = 0; j <= N; ++j) for (int i = 0; i < N; ++i)
        if (vOpen(i, j, k)) v[vidx(i, j, k)] -= (p[cidx(i, j, k)] - p[cidx(i, j - 1, k)]) / H;
    for (int k = 0; k <= N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i)
        if (wOpen(i, j, k)) w[widx(i, j, k)] -= (p[cidx(i, j, k)] - p[cidx(i, j, k - 1)]) / H;
}

// Cell-centered velocity (average of the two faces), then curl by central
// differences. Out-of-range / solid neighbours contribute zero velocity.
void Fluid3D::computeVorticity() {
    for (int k = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i) {
        int c = cidx(i, j, k);
        cvx[c] = 0.5f * (u[uidx(i, j, k)] + u[uidx(i + 1, j, k)]);
        cvy[c] = 0.5f * (v[vidx(i, j, k)] + v[vidx(i, j + 1, k)]);
        cvz[c] = 0.5f * (w[widx(i, j, k)] + w[widx(i, j, k + 1)]);
    }
    auto at = [&](const std::vector<float>& f, int i, int j, int k) {
        return (i < 0 || j < 0 || k < 0 || i >= N || j >= N || k >= N) ? 0.f : f[cidx(i, j, k)];
    };
    const float inv2h = 0.5f / H;
    for (int k = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i) {
        int c = cidx(i, j, k);
        if (solid[c]) { ox[c] = oy[c] = oz[c] = om[c] = 0.f; continue; }
        ox[c] = (at(cvz, i, j + 1, k) - at(cvz, i, j - 1, k) - at(cvy, i, j, k + 1) + at(cvy, i, j, k - 1)) * inv2h;
        oy[c] = (at(cvx, i, j, k + 1) - at(cvx, i, j, k - 1) - at(cvz, i + 1, j, k) + at(cvz, i - 1, j, k)) * inv2h;
        oz[c] = (at(cvy, i + 1, j, k) - at(cvy, i - 1, j, k) - at(cvx, i, j + 1, k) + at(cvx, i, j - 1, k)) * inv2h;
        om[c] = std::sqrt(ox[c] * ox[c] + oy[c] * oy[c] + oz[c] * oz[c]);
    }
}

Vec3 Fluid3D::vorticityVecAt(const Vec3& q) const {
    int i = std::clamp(int(q.x / H), 0, N - 1), j = std::clamp(int(q.y / H), 0, N - 1), k = std::clamp(int(q.z / H), 0, N - 1);
    int c = cidx(i, j, k);
    return {ox[c], oy[c], oz[c]};
}

float Fluid3D::vorticityAt(const Vec3& q) const {
    int i = std::clamp(int(q.x / H), 0, N - 1), j = std::clamp(int(q.y / H), 0, N - 1), k = std::clamp(int(q.z / H), 0, N - 1);
    return om[cidx(i, j, k)];
}

float Fluid3D::meanVorticity() {
    computeVorticity();
    double s = 0; long n = 0;
    for (int c = 0; c < N * N * N; ++c) if (!solid[c]) { s += om[c]; ++n; }
    return n ? float(s / n) : 0.f;
}

void Fluid3D::addVorticityConfinement(float dt, float eps) {
    if (eps <= 0.f) return;
    computeVorticity();
    // Per-cell confinement force; then averaged onto the open faces.
    std::vector<float>& fx = cvx; std::vector<float>& fy = cvy; std::vector<float>& fz = cvz;  // reuse (velocity no longer needed)
    auto m = [&](int i, int j, int k) { return (i < 0 || j < 0 || k < 0 || i >= N || j >= N || k >= N) ? 0.f : om[cidx(i, j, k)]; };
    const float inv2h = 0.5f / H;
    for (int k = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i) {
        int c = cidx(i, j, k);
        fx[c] = fy[c] = fz[c] = 0.f;
        if (solid[c]) continue;
        float gx = (m(i + 1, j, k) - m(i - 1, j, k)) * inv2h;
        float gy = (m(i, j + 1, k) - m(i, j - 1, k)) * inv2h;
        float gz = (m(i, j, k + 1) - m(i, j, k - 1)) * inv2h;
        float len = std::sqrt(gx * gx + gy * gy + gz * gz) + 1e-6f;
        gx /= len; gy /= len; gz /= len;
        // Fade in between thr and 2*thr so weak swirl isn't amplified into a perpetual motion machine.
        float t = std::clamp((om[c] - vorticityThreshold) / std::max(vorticityThreshold, 1e-6f), 0.f, 1.f);
        float wgt = eps * H * t * t * (3.f - 2.f * t);
        fx[c] = wgt * (gy * oz[c] - gz * oy[c]);
        fy[c] = wgt * (gz * ox[c] - gx * oz[c]);
        fz[c] = wgt * (gx * oy[c] - gy * ox[c]);
    }
    for (int k = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i <= N; ++i)
        if (uOpen(i, j, k)) u[uidx(i, j, k)] += dt * 0.5f * (fx[cidx(i - 1, j, k)] + fx[cidx(i, j, k)]);
    for (int k = 0; k < N; ++k) for (int j = 0; j <= N; ++j) for (int i = 0; i < N; ++i)
        if (vOpen(i, j, k)) v[vidx(i, j, k)] += dt * 0.5f * (fy[cidx(i, j - 1, k)] + fy[cidx(i, j, k)]);
    for (int k = 0; k <= N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i)
        if (wOpen(i, j, k)) w[widx(i, j, k)] += dt * 0.5f * (fz[cidx(i, j, k - 1)] + fz[cidx(i, j, k)]);
}

void Fluid3D::step(float dt, Vec3 accel, Vec3 alpha) {
    addAcceleration(dt, accel, alpha);
    addVorticityConfinement(dt, vorticityEps);
    applyVillageDrag(dt);
    diffuse(dt);
    advect(dt);
    project();
    if (trackVorticity) computeVorticity();
    float k = std::exp(-damping * dt);
    for (auto& x : u) x *= k;
    for (auto& x : v) x *= k;
    for (auto& x : w) x *= k;
    if (wallSpin != 0.f) enforceBoundary();   // damping must not slow the moving walls
}

Fluid3D::DivStats Fluid3D::divergence() const {
    double sum = 0; float mx = 0; long cnt = 0;
    for (int k = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i) {
        if (solid[cidx(i, j, k)]) continue;
        float d = std::fabs((u[uidx(i + 1, j, k)] - u[uidx(i, j, k)] +
                             v[vidx(i, j + 1, k)] - v[vidx(i, j, k)] +
                             w[widx(i, j, k + 1)] - w[widx(i, j, k)]) / H);
        sum += d; mx = std::max(mx, d); ++cnt;
    }
    return {mx, cnt ? float(sum / cnt) : 0.f};
}

void Fluid3D::randomize(unsigned seed, float amp) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> d(-amp, amp);
    for (auto& x : u) x = d(rng);
    for (auto& x : v) x = d(rng);
    for (auto& x : w) x = d(rng);
    enforceBoundary();
}
