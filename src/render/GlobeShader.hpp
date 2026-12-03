#pragma once
#include <memory>
#include <string>

#include "gloo/shaders/ShaderProgram.hpp"

namespace GLOO {
// Unlit shader for the snow points, the environment background and the glass (GLSL in
// src/render/glsl). All are drawn after the lit scene; the glass is a post-process.
class GlobeShader : public ShaderProgram {
 public:
  GlobeShader(const std::string& name, bool post_process = false);
  bool IsTransparent() const override { return true; }
  bool IsPostProcess() const override { return post_process_; }
  void SetTargetNode(const SceneNode& node, const glm::mat4& model) const override;
  void SetCamera(const CameraComponent& camera) const override;
  void SetSceneTextures(const Texture& color, const Texture& depth) const override;
  float show_vorticity = 0.f;        // particle colors: 0 natural, 1 swirl heat-map
  int glass_mode = 2;                 // 0 no glass, 1 refraction, 2 refraction + Fresnel reflection
  std::shared_ptr<Texture> env_map;   // equirectangular environment
  float env_turn = 0.17f;             // its yaw (turns): faces the street with string lights

 private:
  bool post_process_;
};
}  // namespace GLOO
