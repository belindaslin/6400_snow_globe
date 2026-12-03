#pragma once
#include <string>

#include "gloo/shaders/ShaderProgram.hpp"

namespace GLOO {
// Unlit, alpha-blended shader for the snow points and the glass shell (GLSL in src/render/glsl).
class GlobeShader : public ShaderProgram {
 public:
  GlobeShader(const std::string& name);
  bool IsTransparent() const override { return true; }
  void SetTargetNode(const SceneNode& node, const glm::mat4& model) const override;
  void SetCamera(const CameraComponent& camera) const override;
  float show_vorticity = 1.f;
};
}  // namespace GLOO
