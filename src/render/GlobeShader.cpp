#include "render/GlobeShader.hpp"

#include <string>

#include "gloo/SceneNode.hpp"
#include "gloo/components/CameraComponent.hpp"
#include "gloo/components/RenderingComponent.hpp"

namespace GLOO {
GlobeShader::GlobeShader(const std::string& name, int post_stage)
    : ShaderProgram({{GL_VERTEX_SHADER, "../../../src/render/glsl/" + name + ".vert"},
                     {GL_FRAGMENT_SHADER, "../../../src/render/glsl/" + name + ".frag"}}),
      post_stage_(post_stage) {}

void GlobeShader::SetTargetNode(const SceneNode& node, const glm::mat4& model) const {
  auto& va = node.GetComponentPtr<RenderingComponent>()->GetVertexObjectPtr()->GetVertexArray();
  va.LinkPositionBuffer(GetAttributeLocation("vertex_position"));
  GLint n = GetAttributeLocation("vertex_normal"), c = GetAttributeLocation("vertex_color");
  if (n >= 0 && va.HasNormalBuffer()) va.LinkNormalBuffer(n);
  if (c >= 0 && va.HasColorBuffer()) va.LinkColorBuffer(c);
  SetUniform("model_matrix", model);
}

void GlobeShader::SetCamera(const CameraComponent& camera) const {
  GLint vp[4];
  glGetIntegerv(GL_VIEWPORT, vp);
  SetUniform("view_matrix", camera.GetViewMatrix());
  SetUniform("projection_matrix", camera.GetProjectionMatrix());
  // The eye is the view matrix's origin (the arcball node's own position is only its pan).
  SetUniform("camera_position", glm::vec3(glm::inverse(camera.GetViewMatrix())[3]));
  SetUniform("point_scale", 0.011f * vp[3]);   // 0.022-unit flakes
  SetUniform("show_vorticity", show_vorticity);
  SetUniform("glass_mode", glass_mode);
  SetUniform("env_turn", env_turn);
  if (env_map != nullptr) {
    env_map->BindToUnit(2);
    SetUniform("env_map", 2);
  }
  if (cover_map != nullptr) {
    cover_map->BindToUnit(7);
    SetUniform("cover_map", 7);
    SetUniform("cover_thick", cover_thick);
  }
  const GlobeLighting& L = *lighting;
  SetUniform("key_dir", glm::normalize(L.key_dir));
  SetUniform("key_color", L.key_color);
  SetUniform("ambient_color", L.ambient);
  SetUniform("num_points", L.num_points);
  for (int i = 0; i < L.num_points; ++i) {
    SetUniform("point_pos[" + std::to_string(i) + "]", L.point_pos[i]);
    SetUniform("point_color[" + std::to_string(i) + "]", L.point_color[i]);
  }
  SetUniform("point_atten", L.point_atten);
  SetUniform("exposure", L.exposure);
  SetUniform("bloom", L.bloom);
  SetUniform("flow", L.flow);
  SetUniform("time", L.time);
  SetUniform("water", int(L.water));
}

// Units 4-5: the Phong shader's samplers use 0-3, and must never see the offscreen target's own
// textures while rendering into it (the driver flags that as a feedback loop).
void GlobeShader::SetSceneTextures(const Texture& color, const Texture& depth) const {
  color.BindToUnit(4);
  SetUniform("scene_color", 4);
  depth.BindToUnit(5);
  SetUniform("scene_depth", 5);
}

// Unit 6, so the particles can be shadowed by the village.
void GlobeShader::SetShadowMapping(const Texture& shadow, const glm::mat4& world_to_light) const {
  shadow.BindToUnit(6);
  SetUniform("shadow_tex", 6);
  SetUniform("world_to_light_ndc_matrix", world_to_light);
}
}  // namespace GLOO
