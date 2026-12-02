#include "fluid/fluid3d.h"
#include <algorithm>
#include <cmath>
#include <random>

using Vec3 = Fluid3D::Vec3;

Fluid3D::Fluid3D(int n, float sphereRadius)
    : N(n), H(1.0f / n), R(sphereRadius),
      solid(n * n * n, 0),
      u((n + 1) * n * n, 0.f), v(n * (n + 1) * n, 0.f), w(n * n * (n + 1), 0.f),
      u0(u.size()), v0(v.size()), w0(w.size()),
      p(n * n * n, 0.f), div(n * n * n, 0.f), pTmp(n * n * n, 0.f) {
    for (int k = 0; k < N; ++k)
        for (int j = 0; j < N; ++j)
            for (int i = 0; i < N; ++i) {
                float x = (i + 0.5f) * H - 0.5f, y = (j + 0.5f) * H - 0.5f, z = (k + 0.5f) * H - 0.5f;
                solid[cidx(i, j, k)] = (x * x + y * y + z * z > R * R);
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

void Fluid3D::enforceBoundary() {
    for (int k = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i <= N; ++i)
        if (!uOpen(i, j, k)) u[uidx(i, j, k)] = 0.f;
    for (int k = 0; k < N; ++k) for (int j = 0; j <= N; ++j) for (int i = 0; i < N; ++i)
        if (!vOpen(i, j, k)) v[vidx(i, j, k)] = 0.f;
    for (int k = 0; k <= N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i)
        if (!wOpen(i, j, k)) w[widx(i, j, k)] = 0.f;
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

void Fluid3D::addAcceleration(float dt, Vec3 a) {
    for (int k = 0; k < N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i <= N; ++i)
        if (uOpen(i, j, k)) u[uidx(i, j, k)] += dt * a.x;
    for (int k = 0; k < N; ++k) for (int j = 0; j <= N; ++j) for (int i = 0; i < N; ++i)
        if (vOpen(i, j, k)) v[vidx(i, j, k)] += dt * a.y;
    for (int k = 0; k <= N; ++k) for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i)
        if (wOpen(i, j, k)) w[widx(i, j, k)] += dt * a.z;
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
    for (int it = 0; it < jacobiIters; ++it) {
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

void Fluid3D::addVorticityConfinement(float, float) { /* TODO: next milestone */ }

void Fluid3D::step(float dt, Vec3 accel) {
    addAcceleration(dt, accel);
    advect(dt);
    project();
    float k = std::exp(-damping * dt);
    for (auto& x : u) x *= k;
    for (auto& x : v) x *= k;
    for (auto& x : w) x *= k;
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
