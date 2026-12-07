#pragma once
#include <functional>
#include <vector>

// Stable Fluids (Stam) on a staggered (MAC) grid inside a sphere.
// Domain is the unit cube [0,1]^3; cell size h = 1/N. Pressure lives at cell
// centers, u/v/w velocity components live on the x/y/z faces.
// Cells outside the sphere are solid; any face touching a solid cell (or the
// domain edge) is closed and its velocity is held at 0 (no-penetration).
class Fluid3D {
public:
    struct Vec3 { float x, y, z; };

    // extraSolid(x,y,z) (fluid coords) marks additional solid cells, e.g. the base and the village.
    // movingSolid(x,y,z) marks which of those cells belong to a body that turns about the vertical
    // axis through the globe's center (the village); see wallSpin.
    explicit Fluid3D(int n, float sphereRadius = 0.48f,
                     std::function<bool(float, float, float)> extraSolid = nullptr,
                     std::function<bool(float, float, float)> movingSolid = nullptr);

    // Re-evaluate the solid mask (sphere + extraSolid) after extraSolid's geometry has moved, e.g. a
    // spinning village. Cells that became solid are cleared; faces that became open start at rest
    // and the next projection pulls them into the flow. Rebuilds the CG preconditioner only if the
    // mask changed. Returns the number of cells that changed.
    int rebuildSolid();

    // Moving boundary: the normal velocity on a face between water and a movingSolid cell is that
    // of the body's rigid rotation, omega x r with omega = wallSpin about +y (rad/s). Other closed
    // faces (glass, base) stay at 0. This is what lets a spinning village drag the water around.
    float wallSpin = 0.f;
    // Drag zone (no-slip with a longer reach): water within dragReach (fluid units) of the turning
    // village has its horizontal velocity relaxed toward the village's rigid rotation at rate
    // dragStrength (1/s), fading out with distance. The wall-normal condition above only displaces
    // water at the cabins; this tangential drag is what spins up a swirl that fills the globe.
    float dragStrength = 6.f;
    float dragReach = 0.3f;

    int n() const { return N; }
    float h() const { return H; }
    bool isSolid(int i, int j, int k) const { return solid[cidx(i, j, k)]; }

    // One full time step: forces -> advect -> project.
    // accel: fictitious force on the water (= -globe acceleration).
    // alpha: angular acceleration of the globe (rad/s^2); adds -alpha x r, which pressure
    // cannot cancel (unlike a uniform push), so twisting the globe is what stirs the water.
    void step(float dt, Vec3 accel, Vec3 alpha = {0, 0, 0});

    // Individual stages (public so they can be tested / timed separately).
    void addAcceleration(float dt, Vec3 a, Vec3 alpha = {0, 0, 0});
    // Implicit viscosity (Stam): solve (I - nu*dt*Laplacian) u_new = u by Gauss-Seidel, per velocity
    // component. Unconditionally stable. Closed faces (glass, base, village) act as u = 0 (no-slip).
    void diffuse(float dt);
    void advect(float dt);
    void project();
    // Fedkiw et al.: f = eps * h * (N x omega), N = grad|omega| / |grad|omega||.
    void addVorticityConfinement(float dt, float eps);
    float meanVorticity();
    bool trackVorticity = false;                 // keep |omega| up to date for visualization
    Vec3 vorticityVecAt(const Vec3& p) const;    // omega of the cell containing p (needs trackVorticity)
    float vorticityAt(const Vec3& p) const;      // |omega| of the cell containing p (needs trackVorticity)   // mean |omega| over fluid cells (diagnostic)

    // Velocity at a world position (trilinear). Used by snow particles.
    Vec3 velocityAt(const Vec3& p) const;

    // Divergence diagnostics over fluid cells.
    struct DivStats { float maxAbs; float meanAbs; };
    DivStats divergence() const;

    // Pressure solver: MIC(0)-preconditioned conjugate gradient (Bridson, "Fluid Simulation for
    // Computer Graphics", ch. 4), or plain Jacobi for comparison.
    bool useCG = true;
    int cgMaxIters = 200;
    float cgTolerance = 1e-4f;   // stop when max|residual| <= tol * max|rhs|
    int lastIters = 0;           // iterations used by the last pressure solve
    int jacobiIters = 40;
    float vorticityEps = 0.f;   // 0 = off
    float vorticityThreshold = 1.f;  // |omega| (1/s) below which confinement fades out, so residual swirl can die
    float viscosity = 0.0002f;   // kinematic viscosity nu (domain units^2/s); 0 = no diffusion step
    int diffuseIters = 20;      // Gauss-Seidel sweeps per step
    float damping = 0.6f;   // per-second velocity decay (viscosity stand-in) so the water settles

private:
    int N;
    float H;
    float R;
    std::function<bool(float, float, float)> extraSolid_, movingSolid_;
    std::vector<unsigned char> moving;   // solid cells that belong to the turning body
    bool computeSolid(int i, int j, int k) const;
    bool computeMoving(int i, int j, int k) const;
    std::vector<float> dragW;            // per cell, 1 at the village fading to 0 at dragReach
    bool dragDirty = true;
    float dragReachBuilt = -1.f;
    void buildDragField();
    void applyVillageDrag(float dt);
    std::vector<unsigned char> solid;
    std::vector<float> u, v, w;          // face velocities
    std::vector<float> u0, v0, w0;       // scratch for advection
    std::vector<float> p, div;           // cell-centered
    std::vector<float> pTmp;
    std::vector<float> cvx, cvy, cvz, ox, oy, oz, om;   // cell velocity, vorticity, |vorticity|
    void computeVorticity();
    // CG: per fluid cell, the -1 couplings to the +x/+y/+z neighbours and the MIC(0) preconditioner.
    std::vector<float> Adiag, Ax, Ay, Az, precon, cgR, cgZ, cgS, cgQ;
    void buildPreconditioner();
    void applyPreconditioner(const std::vector<float>& r, std::vector<float>& z);
    void applyA(const std::vector<float>& s, std::vector<float>& out) const;
    void solvePressureCG();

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
