#include "render/GlobeShader.hpp"

#include "gloo/SceneNode.hpp"
#include "gloo/components/CameraComponent.hpp"
#include "gloo/components/RenderingComponent.hpp"

namespace GLOO {
GlobeShader::GlobeShader(const std::string& name)
    : ShaderProgram({{GL_VERTEX_SHADER, "../../../src/render/glsl/" + name + ".vert"},
                     {GL_FRAGMENT_SHADER, "../../../src/render/glsl/" + name + ".frag"}}) {}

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
  SetUniform("camera_position", camera.GetNodePtr()->GetTransform().GetWorldPosition());
  SetUniform("point_scale", 0.011f * vp[3]);   // 0.022-unit flakes
  SetUniform("show_vorticity", show_vorticity);
}
}  // namespace GLOO
