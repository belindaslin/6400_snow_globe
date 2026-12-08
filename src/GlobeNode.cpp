#include "GlobeNode.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <imgui.h>

#include "gloo/InputManager.hpp"
#include "gloo/components/CameraComponent.hpp"
#include "gloo/components/RenderingComponent.hpp"
#include "gloo/components/ShadingComponent.hpp"
#include "world.h"

namespace GLOO {
GlobeNode::GlobeNode(int grid_n, int flakes, int glitter)
    // Moving solid = every obstacle: the cabins and the ground both turn, so both drag the water.
    : fluid(grid_n, world::kFluidR, world::isObstacle, world::isObstacle), snow(flakes, 1, true, glitter) {
  fluid.vorticityEps = 4.f;
  fluid.trackVorticity = true;
  snow_shader = std::make_shared<GlobeShader>("snow");
  flakes_vo_ = std::make_shared<VertexObject>();
  UploadFlakes();
  auto snow_node = make_unique<SceneNode>();
  snow_node->CreateComponent<ShadingComponent>(snow_shader);
  snow_node->CreateComponent<RenderingComponent>(flakes_vo_).SetDrawMode(DrawMode::Points);
  AddChild(std::move(snow_node));
}

void GlobeNode::UploadFlakes() {
  auto pos = make_unique<PositionArray>();
  snow.worldPositions(*pos);
  auto col = make_unique<ColorArray>();
  auto nrm = make_unique<NormalArray>();
  snow.renderData(fluid, *col, *nrm);
  flakes_vo_->UpdatePositions(std::move(pos));
  flakes_vo_->UpdateColors(std::move(col));
  flakes_vo_->UpdateNormals(std::move(nrm));
}

void GlobeNode::Update(double dt) {
  if (camera == nullptr) return;
  auto t0 = std::chrono::steady_clock::now();
  auto& in = InputManager::GetInstance();
  glm::vec2 cur(in.GetCursorPosition());   // window coordinates (points, not pixels)
  bool shaking = in.IsLeftMousePressed() && !ImGui::GetIO().WantCaptureMouse;
  bool kick = in.IsKeyPressed(GLFW_KEY_SPACE);
  if (shaking && dt > 0) mouse_vel_ = glm::mix(mouse_vel_, (cur - last_cursor_) / float(dt), 0.5f);
  last_cursor_ = cur;

  // Camera basis and the globe's on-screen center/radius, for mapping drags into the world.
  glm::mat4 V = camera->GetViewMatrix(), VP = camera->GetProjectionMatrix() * V;
  glm::vec3 right(V[0][0], V[1][0], V[2][0]), up(V[0][1], V[1][1], V[2][1]), fwd(-V[0][2], -V[1][2], -V[2][2]);
  int ww, wh;
  glfwGetWindowSize(glfwGetCurrentContext(), &ww, &wh);
  auto to_screen = [&](glm::vec3 p) {
    glm::vec4 c = VP * glm::vec4(p, 1);
    return glm::vec2((c.x / c.w * 0.5f + 0.5f) * ww, (0.5f - c.y / c.w * 0.5f) * wh);
  };
  glm::vec2 center = to_screen(glm::vec3(0));
  float radius_px = std::max(glm::length(to_screen(right) - center), 1.f);

  // Fixed 60 Hz simulation steps (at most 2 per frame).
  const float h = 1.f / 60.f;
  acc_ += dt;
  int steps = std::min(int(acc_ / h), 2);
  acc_ = steps == 2 ? 0 : acc_ - steps * h;
  for (int s = 0; s < steps; ++s, time_ += h) {
    // Globe velocity from the mouse; the water feels the opposite acceleration in the globe frame.
    glm::vec2 g = mouse_vel_ * 0.002f, a = (g - prev_g_) / h;
    prev_g_ = g;
    glm::vec3 aw = right * a.x - up * a.y;
    float t = float(time_);
    if (kick) aw += glm::vec3(std::sin(t * 40.f), 0.2f, std::cos(t * 33.f)) * 60.f;
    glm::vec3 af = -aw * world::kFluidR;
    if (glm::length(af) > 80.f) af *= 80.f / glm::length(af);
    // Dragging off-center also twists the globe: torque = r x a about the view axis. In a full
    // container a uniform push is cancelled by pressure, so this twist is what lifts the snow.
    glm::vec2 rr = (cur - center) / radius_px;
    rr.y = -rr.y;
    if (glm::length(rr) > 1.3f) rr *= 1.3f / glm::length(rr);
    glm::vec3 alpha = shaking ? -fwd * (rr.x * -a.y - rr.y * a.x) * 25.f : glm::vec3(0);
    if (kick) alpha += glm::vec3(std::sin(t * 13.f), std::sin(t * 11.f + 1.f), std::cos(t * 9.f)) * 200.f;
    if (glm::length(alpha) > 300.f) alpha *= 300.f / glm::length(alpha);
    mouse_vel_ *= 0.8f;
    if (!std::isfinite(af.x + af.y + af.z + alpha.x + alpha.y + alpha.z)) af = alpha = glm::vec3(0);  // never poison the fluid
    fluid.wallSpin = village_spin;   // the cabins and the ground drag the water (moving boundary)
    if (village_spin != 0.f) {
      float d = village_spin * h;
      world::setVillageAngle(world::villageAngle + d);
      fluid.rebuildSolid();
      snow.carryResting(d);
    }
    fluid.step(h, {af.x, af.y, af.z}, {alpha.x, alpha.y, alpha.z});
    snow.update(fluid, h, t, af, alpha);   // particles denser than water feel the shaking too
  }
  if (steps > 0 && village_spin != 0.f && village_changed) village_changed();
  if (cover) cover->Update(snow, float(dt));
  UploadFlakes();
  // Mean water speed (world units / s) at a few fixed points, smoothed: drives the shimmer.
  float speed = 0.f;
  int count = 0;
  for (int i = 1; i < 4; ++i)
    for (int j = 1; j < 4; ++j)
      for (int k = 1; k < 4; ++k) {
        auto u = fluid.velocityAt({0.25f * i, 0.25f * j, 0.25f * k});
        speed += std::sqrt(u.x * u.x + u.y * u.y + u.z * u.z) / world::kFluidR;
        ++count;
      }
  GlobeLighting& L = *snow_shader->lighting;
  L.flow = glm::mix(L.flow, std::min(speed / count, 1.f), 0.1f);
  L.time = float(time_);
  sim_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}
}  // namespace GLOO
