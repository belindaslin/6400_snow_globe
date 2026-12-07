
#include <algorithm>
#include <cassert>
#include <iostream>
#include <glad/glad.h>
#include <glm/gtx/string_cast.hpp>

#include "Application.hpp"
#include "Scene.hpp"
#include "utils.hpp"
#include "gl_wrapper/BindGuard.hpp"
#include "shaders/ShaderProgram.hpp"
#include "components/ShadingComponent.hpp"
#include "components/CameraComponent.hpp"
#include "debug/PrimitiveFactory.hpp"

namespace {
const size_t kShadowWidth = 4096;
const size_t kShadowHeight = 4096;
const glm::mat4 kLightProjection =
    glm::ortho(-1.6f, 1.6f, -1.6f, 1.6f, 0.5f, 8.0f);  // fits the globe
// The scene renders at this multiple of the window size. The glass magnifies the interior, so
// extra samples keep snow and glitter crisp after refraction (capped for large windows).
const float kSuperSample = 1.5f;
const int kMaxSceneWidth = 3072;
}  // namespace

namespace GLOO {
Renderer::Renderer(Application& application) : application_(application) {
  UNUSED(application_);
  // TODO: you may want to initialize your framebuffer and texture(s) here.
  shadow_depth_tex_ = make_unique<Texture>();
  shadow_depth_tex_->Reserve(GL_DEPTH_COMPONENT, kShadowWidth, kShadowHeight,
                             GL_DEPTH_COMPONENT, GL_FLOAT);
  shadow_fb_ = make_unique<Framebuffer>();
  shadow_fb_->AssociateTexture(*shadow_depth_tex_, GL_DEPTH_ATTACHMENT);
  shadow_shader_ = make_unique<ShadowShader>();
  plain_texture_shader_ = make_unique<PlainTextureShader>();

  // To render a quad on in the lower-left of the screen, you can assign texture
  // to quad_ created below and then call quad_->GetVertexArray().Render().
  quad_ = PrimitiveFactory::CreateQuad();
}

void Renderer::SetRenderingOptions() const {
  // Black: the light passes add onto the cleared color, so anything else tints every object.
  // The environment background fills the empty pixels afterwards.
  GL_CHECK(glClearColor(0.0f, 0.0f, 0.0f, 1.0f));

  // Enable depth test.
  GL_CHECK(glEnable(GL_DEPTH_TEST));
  GL_CHECK(glDepthFunc(GL_LEQUAL));

  // Enable blending for multi-pass forward rendering.
  GL_CHECK(glEnable(GL_BLEND));
  GL_CHECK(glBlendFunc(GL_ONE, GL_ONE));
  GL_CHECK(glEnable(GL_PROGRAM_POINT_SIZE));
}

void Renderer::ResizeSceneTarget(glm::ivec2 window_size) const {
  if (window_size == window_size_) return;
  window_size_ = window_size;
  float ss = std::max(1.f, std::min(kSuperSample, float(kMaxSceneWidth) / std::max(window_size.x, 1)));
  glm::ivec2 size = glm::ivec2(glm::vec2(window_size) * ss);
  scene_size_ = size;
  TextureConfig clamp{{GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE}, {GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE}};
  scene_color_ = make_unique<Texture>(clamp);
  scene_color_->Reserve(GL_RGBA16F, size.x, size.y, GL_RGBA, GL_FLOAT);
  scene_depth_ = make_unique<Texture>(clamp);
  scene_depth_->Reserve(GL_DEPTH_COMPONENT24, size.x, size.y, GL_DEPTH_COMPONENT, GL_FLOAT);
  scene_fb_ = make_unique<Framebuffer>();
  scene_fb_->AssociateTexture(*scene_color_, GL_COLOR_ATTACHMENT0);
  scene_fb_->AssociateTexture(*scene_depth_, GL_DEPTH_ATTACHMENT);
  // The post target is mipmapped: the composite reads its coarse levels as bloom.
  TextureConfig mip = clamp;
  mip[GL_TEXTURE_MIN_FILTER] = GL_LINEAR_MIPMAP_LINEAR;
  post_color_ = make_unique<Texture>(mip);
  post_color_->Reserve(GL_RGBA16F, size.x, size.y, GL_RGBA, GL_FLOAT);
  GL_CHECK(glGenerateMipmap(GL_TEXTURE_2D));
  post_fb_ = make_unique<Framebuffer>();
  post_fb_->AssociateTexture(*post_color_, GL_COLOR_ATTACHMENT0);
}

void Renderer::Render(const Scene& scene) const {
  SetRenderingOptions();
  ResizeSceneTarget(application_.GetWindowSize());
  scene_fb_->Bind();   // RenderScene draws offscreen, then composites to the window
  GL_CHECK(glViewport(0, 0, scene_size_.x, scene_size_.y));
  RenderScene(scene);
}

void Renderer::RenderShadow(const RenderingInfo& rendering_info,
                            const glm::mat4& world_to_light) const {
  BindGuard fb_bg(shadow_fb_.get());
  GL_CHECK(glViewport(0, 0, kShadowWidth, kShadowHeight));
  GL_CHECK(glDepthMask(GL_TRUE));
  GL_CHECK(glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE));
  GL_CHECK(glClear(GL_DEPTH_BUFFER_BIT));

  BindGuard shader_bg(shadow_shader_.get());
  shadow_shader_->SetLightMatrix(world_to_light);
  for (const auto& pr : rendering_info) {
    auto shading = pr.first->GetNodePtr()->GetComponentPtr<ShadingComponent>();
    if (shading != nullptr && shading->GetShaderPtr()->IsTransparent()) continue;
    shadow_shader_->SetTargetNode(*pr.first->GetNodePtr(), pr.second);
    pr.first->Render();
  }

  GL_CHECK(glViewport(0, 0, scene_size_.x, scene_size_.y));
}

void Renderer::RecursiveRetrieve(const SceneNode& node,
                                 RenderingInfo& info,
                                 const glm::mat4& model_matrix) {
  // model_matrix is parent to world transformation.
  if (!node.IsActive()) return;   // hidden subtrees (e.g. the camera's debug axes)
  glm::mat4 new_matrix =
      model_matrix * node.GetTransform().GetLocalToParentMatrix();
  auto robj_ptr = node.GetComponentPtr<RenderingComponent>();
  if (robj_ptr != nullptr)
    info.emplace_back(robj_ptr, new_matrix);

  size_t child_count = node.GetChildrenCount();
  for (size_t i = 0; i < child_count; i++) {
    RecursiveRetrieve(node.GetChild(i), info, new_matrix);
  }
}

Renderer::RenderingInfo Renderer::RetrieveRenderingInfo(
    const Scene& scene) const {
  RenderingInfo info;
  const SceneNode& root = scene.GetRootNode();
  // Efficient implementation without redundant matrix multiplications.
  RecursiveRetrieve(root, info, glm::mat4(1.0f));
  return info;
}

void Renderer::RenderScene(const Scene& scene) const {
  GL_CHECK(glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT));

  const SceneNode& root = scene.GetRootNode();
  auto rendering_info = RetrieveRenderingInfo(scene);
  auto light_ptrs = root.GetComponentPtrsInChildren<LightComponent>();
  if (light_ptrs.size() == 0) {
    // Make sure there are at least 2 passes of we don't forget to set color
    // mask back.
    return;
  }

  CameraComponent* camera = scene.GetActiveCameraPtr();
  has_shadow_ = false;

  {
    // Here we first do a depth pass (note that this has nothing to do with the
    // shadow map). The goal of this depth pass is to exclude pixels that are
    // not really visible from the camera, in later rendering passes. You can
    // safely leave this pass here without understanding/modifying it, for
    // assignment 5. If you are interested in learning more, see
    // https://www.khronos.org/opengl/wiki/Early_Fragment_Test#Optimization

    GL_CHECK(glDepthMask(GL_TRUE));
    bool color_mask = GL_FALSE;
    GL_CHECK(glColorMask(color_mask, color_mask, color_mask, color_mask));

    for (const auto& pr : rendering_info) {
      auto robj_ptr = pr.first;
      SceneNode& node = *robj_ptr->GetNodePtr();
      auto shading_ptr = node.GetComponentPtr<ShadingComponent>();
      if (shading_ptr == nullptr) {
        std::cerr << "Some mesh is not attached with a shader during rendering!"
                  << std::endl;
        continue;
      }
      ShaderProgram* shader = shading_ptr->GetShaderPtr();
      if (shader->IsTransparent()) continue;

      BindGuard shader_bg(shader);

      // Set various uniform variables in the shaders.
      shader->SetTargetNode(node, pr.second);
      shader->SetCamera(*camera);

      robj_ptr->Render();
    }
  }

  // The real shadow map/Phong shading passes.
  for (size_t light_id = 0; light_id < light_ptrs.size(); light_id++) {
    // TODO: render the shadow map viewed from the light.
    // This should be rendered to the shadow framebuffer instead of the default
    // one. You should only render shadow if the light can cast shadow (e.g.
    // directional light).
    LightComponent& light = *light_ptrs.at(light_id);
    glm::mat4 world_to_light =
        kLightProjection *
        glm::inverse(light.GetNodePtr()->GetTransform().GetLocalToWorldMatrix());
    if (light.CanCastShadow()) {
      RenderShadow(rendering_info, world_to_light);
      shadow_world_to_light_ = world_to_light;
      has_shadow_ = true;
      scene_fb_->Bind();   // the shadow pass unbound our offscreen target
    }

    GL_CHECK(glDepthMask(GL_FALSE));
    bool color_mask = GL_TRUE;
    GL_CHECK(glColorMask(color_mask, color_mask, color_mask, color_mask));

    for (const auto& pr : rendering_info) {
      auto robj_ptr = pr.first;
      SceneNode& node = *robj_ptr->GetNodePtr();
      auto shading_ptr = node.GetComponentPtr<ShadingComponent>();
      if (shading_ptr == nullptr) {
        std::cerr << "Some mesh is not attached with a shader during rendering!"
                  << std::endl;
        continue;
      }
      ShaderProgram* shader = shading_ptr->GetShaderPtr();
      if (shader->IsTransparent()) continue;

      BindGuard shader_bg(shader);

      // Set various uniform variables in the shaders.
      shader->SetTargetNode(node, pr.second);
      shader->SetCamera(*camera);

      shader->SetLightSource(light);
      // TODO: pass in the shadow texture to the shader via SetShadowMapping if
      // the light can cast shadow.
      if (light.CanCastShadow()) {
        shader->SetShadowMapping(*shadow_depth_tex_, world_to_light);
      }

      robj_ptr->Render();
    }
  }

  // Transparent pass (background, particles, glow sprites): once, in scene order, over the lit
  // scene, with premultiplied alpha so sparkles can add light without covering anything.
  GL_CHECK(glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA));
  for (const auto& pr : rendering_info) {
    auto shading_ptr = pr.first->GetNodePtr()->GetComponentPtr<ShadingComponent>();
    if (shading_ptr == nullptr || !shading_ptr->GetShaderPtr()->IsTransparent()) continue;
    ShaderProgram* shader = shading_ptr->GetShaderPtr();
    if (shader->PostStage() != 0) continue;
    BindGuard shader_bg(shader);
    shader->SetTargetNode(*pr.first->GetNodePtr(), pr.second);
    shader->SetCamera(*camera);
    if (has_shadow_) shader->SetShadowMapping(*shadow_depth_tex_, shadow_world_to_light_);
    pr.first->Render();
  }

  // Copy the scene into the post target and draw the glass over it. The glass samples the scene
  // textures and does its own depth test against the scene depth.
  GL_CHECK(glBindFramebuffer(GL_DRAW_FRAMEBUFFER, post_fb_->GetHandle()));
  GL_CHECK(glBlitFramebuffer(0, 0, scene_size_.x, scene_size_.y, 0, 0, scene_size_.x, scene_size_.y,
                             GL_COLOR_BUFFER_BIT, GL_NEAREST));
  post_fb_->Bind();
  GL_CHECK(glDisable(GL_DEPTH_TEST));
  GL_CHECK(glDisable(GL_BLEND));
  RenderPostStage(rendering_info, *camera, 1, *scene_color_);

  // Composite: bloom from the post target's mip chain, tonemap, and downsample into the window.
  GL_CHECK(glBindFramebuffer(GL_FRAMEBUFFER, 0));
  GL_CHECK(glViewport(0, 0, window_size_.x, window_size_.y));
  post_color_->BindToUnit(4);
  GL_CHECK(glGenerateMipmap(GL_TEXTURE_2D));
  RenderPostStage(rendering_info, *camera, 2, *post_color_);
  GL_CHECK(glEnable(GL_DEPTH_TEST));

  // Re-enable writing to depth buffer.
  GL_CHECK(glDepthMask(GL_TRUE));
}

void Renderer::RenderPostStage(const RenderingInfo& info, const CameraComponent& camera, int stage,
                               const Texture& color) const {
  for (const auto& pr : info) {
    auto shading_ptr = pr.first->GetNodePtr()->GetComponentPtr<ShadingComponent>();
    if (shading_ptr == nullptr || shading_ptr->GetShaderPtr()->PostStage() != stage) continue;
    ShaderProgram* shader = shading_ptr->GetShaderPtr();
    BindGuard shader_bg(shader);
    shader->SetTargetNode(*pr.first->GetNodePtr(), pr.second);
    shader->SetCamera(camera);
    shader->SetSceneTextures(color, *scene_depth_);
    pr.first->Render();
  }
}

void Renderer::RenderTexturedQuad(const Texture& texture, bool is_depth) const {
  BindGuard shader_bg(plain_texture_shader_.get());
  plain_texture_shader_->SetVertexObject(*quad_);
  plain_texture_shader_->SetTexture(texture, is_depth);
  quad_->GetVertexArray().Render();
}

void Renderer::DebugShadowMap() const {
  GL_CHECK(glDisable(GL_DEPTH_TEST));
  GL_CHECK(glDisable(GL_BLEND));

  glm::ivec2 window_size = application_.GetWindowSize();
  glViewport(0, 0, window_size.x / 4, window_size.y / 4);
  RenderTexturedQuad(*shadow_depth_tex_, true);

  glViewport(0, 0, window_size.x, window_size.y);
}
}  // namespace GLOO
