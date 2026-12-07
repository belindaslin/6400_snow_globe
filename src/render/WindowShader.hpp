#pragma once
#include "gloo/shaders/PhongShader.hpp"

namespace GLOO {
// Phong shading plus a warm emissive glow on the window glass of the Kenney cabin-window models.
// The glass is the part of those models that samples the colormap column at u ~ 0.72 (the same
// swatch is reused for roofs, doors and trees in other models, so only the window models use this
// shader). The glow is added in linear HDR after lighting, so it is not shadowed and it blooms.
class WindowShader : public PhongShader {
 public:
  explicit WindowShader(float glow) : glow_(glow) {}
  void SetTargetNode(const SceneNode& node, const glm::mat4& model_matrix) const override {
    PhongShader::SetTargetNode(node, model_matrix);
    SetUniform("window_glow", glow_);
  }
  float glow_;   // emission strength (HDR); 0 turns the windows dark
};
}  // namespace GLOO
