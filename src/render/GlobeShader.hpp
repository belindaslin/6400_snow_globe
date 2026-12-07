#pragma once
#include <memory>
#include <string>

#include "gloo/shaders/ShaderProgram.hpp"

namespace GLOO {
// Lighting and look shared by the snow, glass and composite shaders. The Phong lights in the scene
// graph match these values, so particles and water are lit like the village.
struct GlobeLighting {
  static constexpr int kMaxPoints = 4;
  glm::vec3 key_dir{0.f, -1.f, 0.f};     // direction the warm key light travels
  glm::vec3 key_color{1.f};
  glm::vec3 ambient{0.1f};
  int num_points = 0;
  glm::vec3 point_pos[kMaxPoints], point_color[kMaxPoints];
  glm::vec3 point_atten{1.f, 0.f, 0.f};  // (constant, linear, quadratic), as in gloo's PointLight
  float exposure = 1.f, bloom = 0.6f;
  float flow = 0.f;                      // mean water speed, for the refraction shimmer
  float time = 0.f;
  bool water = true;                     // tint, haze and dispersion inside the glass
};

// Unlit-pipeline shaders (GLSL in src/render/glsl) for the particles, the environment background,
// the glass (post stage 1) and the final composite (post stage 2). All are drawn after the lit scene.
class GlobeShader : public ShaderProgram {
 public:
  GlobeShader(const std::string& name, int post_stage = 0);
  bool IsTransparent() const override { return true; }
  int PostStage() const override { return post_stage_; }
  void SetTargetNode(const SceneNode& node, const glm::mat4& model) const override;
  void SetCamera(const CameraComponent& camera) const override;
  void SetSceneTextures(const Texture& color, const Texture& depth) const override;
  void SetShadowMapping(const Texture& shadow, const glm::mat4& world_to_light) const override;
  float show_vorticity = 0.f;        // particle colors: 0 natural, 1 swirl heat-map
  int glass_mode = 2;                 // 0 no glass, 1 refraction, 2 refraction + Fresnel reflection
  std::shared_ptr<Texture> env_map;   // equirectangular environment
  std::shared_ptr<Texture> cover_map; // accumulated-snow cover (cover shader)
  float cover_thick = 0.012f;         // height full snow cover lifts the layer (world units)
  float env_turn = 0.17f;             // its yaw (turns): faces the street with string lights
  std::shared_ptr<GlobeLighting> lighting = std::make_shared<GlobeLighting>();

 private:
  int post_stage_;
};
}  // namespace GLOO
