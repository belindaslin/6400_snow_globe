#pragma once
#include <vector>

// Stable Fluids (Stam) on a staggered (MAC) grid inside a sphere.
// Domain is the unit cube [0,1]^3; cell size h = 1/N. Pressure lives at cell
// centers, u/v/w velocity components live on the x/y/z faces.
// Cells outside the sphere are solid; any face touching a solid cell (or the
// domain edge) is closed and its velocity is held at 0 (no-penetration).
class Fluid3D {
public:
    struct Vec3 { float x, y, z; };

    explicit Fluid3D(int n, float sphereRadius = 0.48f);

    int n() const { return N; }
    float h() const { return H; }
    bool isSolid(int i, int j, int k) const { return solid[cidx(i, j, k)]; }

    // One full time step: forces -> advect -> project.
    void step(float dt, Vec3 accel);

    // Individual stages (public so they can be tested / timed separately).
    void addAcceleration(float dt, Vec3 a);
    void advect(float dt);
    void project();
    void addVorticityConfinement(float dt, float eps);  // TODO

    // Velocity at a world position (trilinear). Used by snow particles.
    Vec3 velocityAt(const Vec3& p) const;

    // Divergence diagnostics over fluid cells.
    struct DivStats { float maxAbs; float meanAbs; };
    DivStats divergence() const;

    int jacobiIters = 40;
    float damping = 1.2f;   // per-second velocity decay (viscosity stand-in) so the water settles

private:
    int N;
    float H;
    float R;
    std::vector<unsigned char> solid;
    std::vector<float> u, v, w;          // face velocities
    std::vector<float> u0, v0, w0;       // scratch for advection
    std::vector<float> p, div;           // cell-centered
    std::vector<float> pTmp;

    int cidx(int i, int j, int k) const { return (k * N + j) * N + i; }
    int uidx(int i, int j, int k) const { return (k * N + j) * (N + 1) + i; }
    int vidx(int i, int j, int k) const { return (k * (N + 1) + j) * N + i; }
    int widx(int i, int j, int k) const { return (k * N + j) * N + i; }

    bool cellSolid(int i, int j, int k) const;   // out-of-range counts as solid
    bool uOpen(int i, int j, int k) const;
    bool vOpen(int i, int j, int k) const;
    bool wOpen(int i, int j, int k) const;

    static float sample(const std::vector<float>& f, int nx, int ny, int nz,
                        float gx, float gy, float gz);
    Vec3 velocityAtRaw(const Vec3& p, const std::vector<float>& U,
                       const std::vector<float>& V, const std::vector<float>& W) const;
    void enforceBoundary();

public:
    // Test hook: fill with random velocity on open faces.
    void randomize(unsigned seed, float amp);
};
