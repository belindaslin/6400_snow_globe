#ifndef GLOO_RENDERER_H_
#define GLOO_RENDERER_H_

#include "components/LightComponent.hpp"
#include "components/RenderingComponent.hpp"
#include "gl_wrapper/Texture.hpp"
#include "gl_wrapper/Framebuffer.hpp"
#include "shaders/PlainTextureShader.hpp"
#include "shaders/ShadowShader.hpp"

#include <unordered_map>


namespace GLOO {
class Scene;
class Application;
class CameraComponent;
class Renderer {
 public:
  Renderer(Application& application);
  void Render(const Scene& scene) const;

 private:
  using RenderingInfo = std::vector<std::pair<RenderingComponent*, glm::mat4>>;
  void RenderScene(const Scene& scene) const;
  void SetRenderingOptions() const;
  void RenderShadow(const RenderingInfo& rendering_info,
                    const glm::mat4& world_to_light) const;

  RenderingInfo RetrieveRenderingInfo(const Scene& scene) const;
  static void RecursiveRetrieve(const SceneNode& node,
                                RenderingInfo& info,
                                const glm::mat4& model_matrix);
  std::unique_ptr<VertexObject> quad_;

  void RenderTexturedQuad(const Texture& texture, bool is_depth) const;
  void DebugShadowMap() const;

  std::unique_ptr<Texture> shadow_depth_tex_;
  std::unique_ptr<PlainTextureShader> plain_texture_shader_;
  std::unique_ptr<Framebuffer> shadow_fb_;
  std::unique_ptr<ShadowShader> shadow_shader_;
  // Offscreen HDR scene (color + depth), supersampled relative to the window. The glass reads it
  // and writes the post target, which the composite pass tonemaps into the window.
  void ResizeSceneTarget(glm::ivec2 window_size) const;
  void RenderPostStage(const RenderingInfo& info, const CameraComponent& camera, int stage,
                       const Texture& color) const;
  mutable glm::ivec2 scene_size_{0}, window_size_{0};
  mutable std::unique_ptr<Texture> scene_color_, scene_depth_, post_color_;
  mutable std::unique_ptr<Framebuffer> scene_fb_, post_fb_;
  mutable glm::mat4 shadow_world_to_light_{1.f};
  mutable bool has_shadow_ = false;
  Application& application_;
};
}  // namespace GLOO

#endif
