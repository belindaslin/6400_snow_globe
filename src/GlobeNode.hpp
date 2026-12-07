#pragma once
#include <functional>
#include <memory>

#include "fluid/fluid3d.h"
#include "gloo/SceneNode.hpp"
#include "gloo/VertexObject.hpp"
#include "render/GlobeShader.hpp"
#include "render/SnowCover.hpp"
#include "snow/particles.h"

namespace GLOO {
// Owns the fluid + snow simulation; turns mouse drags into globe shaking and
// streams flake positions to its point-cloud child every frame.
class GlobeNode : public SceneNode {
 public:
  GlobeNode(int grid_n, int flakes, int glitter);
  void Update(double delta_time) override;

  Fluid3D fluid;
  Snow snow;
  std::shared_ptr<GlobeShader> snow_shader;
  const CameraComponent* camera = nullptr;   // maps screen-space drags into the world
  double sim_ms = 0;   // last frame's simulation time
  // The village turns about the vertical axis at village_spin rad/s. Each step the solid mask is
  // rebuilt, resting flakes are carried along, and village_changed() lets the scene follow.
  float village_spin = 0.3f;
  std::function<void()> village_changed;
  SnowCover* cover = nullptr;   // accumulated snow; rebuilt from the resting flakes every frame

 private:
  void UploadFlakes();
  std::shared_ptr<VertexObject> flakes_vo_;
  glm::vec2 mouse_vel_{0}, prev_g_{0}, last_cursor_{0};
  double acc_ = 0, time_ = 0;
};
}  // namespace GLOO
