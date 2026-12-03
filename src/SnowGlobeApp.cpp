#include "SnowGlobeApp.hpp"

#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>

#include "GlobeNode.hpp"

#include "gloo/cameras/ArcBallCameraNode.hpp"
#include "gloo/components/CameraComponent.hpp"
#include "gloo/components/LightComponent.hpp"
#include "gloo/components/MaterialComponent.hpp"
#include "gloo/components/RenderingComponent.hpp"
#include "gloo/components/ShadingComponent.hpp"
#include "gloo/lights/AmbientLight.hpp"
#include "gloo/lights/DirectionalLight.hpp"
#include "gloo/shaders/PhongShader.hpp"
#include "render/GlobeShader.hpp"
#include "render/mesh.h"
#include "world.h"

namespace GLOO {
void SnowGlobeApp::SetupScene() {
  SceneNode& root = scene_->GetRootNode();

  // Camera: right-drag orbits, scroll zooms (left-drag is reserved for shaking).
  auto camera = make_unique<ArcBallCameraNode>(40.f, 4.f / 3.f, 4.2f);
  camera->GetTransform().SetPosition({0.f, 0.1f, 0.f});   // look at y = -0.1
  camera->GetTransform().SetRotation(glm::angleAxis(0.25f, glm::vec3(1, 0, 0)) *
                                     glm::angleAxis(-0.6f, glm::vec3(0, 1, 0)));
  camera->Calibrate();
  for (size_t i = 0; i < camera->GetChildrenCount(); ++i) camera->GetChild(i).SetActive(false);  // hide axes
  scene_->ActivateCamera(camera->GetComponentPtr<CameraComponent>());
  const CameraComponent* camera_ptr = camera->GetComponentPtr<CameraComponent>();
  root.AddChild(std::move(camera));

  // Lights: soft ambient plus a shadow-casting sun from the upper front-right.
  auto ambient = std::make_shared<AmbientLight>();
  ambient->SetAmbientColor(glm::vec3(0.3f));
  root.CreateComponent<LightComponent>(ambient);
  auto sun = std::make_shared<DirectionalLight>();
  glm::vec3 dir = -glm::normalize(glm::vec3(0.5f, 1.f, 0.6f));
  sun->SetDirection(dir);
  sun->SetDiffuseColor(glm::vec3(0.8f));
  sun->SetSpecularColor(glm::vec3(0.3f));
  auto sun_node = make_unique<SceneNode>();
  sun_node->GetTransform().SetMatrix4x4(glm::inverse(glm::lookAt(-4.f * dir, glm::vec3(0), {0, 0, 1})));
  sun_node->CreateComponent<LightComponent>(sun);
  root.AddChild(std::move(sun_node));

  auto phong = std::make_shared<PhongShader>();
  auto add = [&](std::shared_ptr<VertexObject> mesh, const glm::mat4& M, glm::vec3 color) {
    auto node = make_unique<SceneNode>();
    node->GetTransform().SetMatrix4x4(M);
    node->CreateComponent<ShadingComponent>(phong);
    node->CreateComponent<RenderingComponent>(mesh);
    node->CreateComponent<MaterialComponent>(std::make_shared<Material>(color, color, glm::vec3(0.25f), 32.f));
    root.AddChild(std::move(node));
  };

  // Wooden base, snowy ground disk, houses with pyramid roofs, two-tier trees.
  const float y0 = world::kGroundY;
  const glm::mat4 I(1.f);
  add(ToVertexObject(geom::cylinder(0.95f, -1.25f, y0, 64)), I, {0.35f, 0.22f, 0.12f});
  add(ToVertexObject(geom::cylinder(world::kGroundRadius, y0, world::kGroundTop, 64)), I, {0.92f, 0.94f, 0.98f});
  auto box = ToVertexObject(geom::box(0.5f, 0.5f, 0.5f)), roof = ToVertexObject(geom::cone(0.7071f, 1.f, 4));
  for (auto& h : world::houses()) {
    add(box, glm::scale(glm::translate(I, {h.x, y0 + h.h * 0.5f, h.z}), {h.w, h.h, h.d}), h.wall);
    glm::mat4 R = glm::rotate(glm::translate(I, {h.x, y0 + h.h, h.z}), glm::radians(45.f), {0, 1, 0});
    add(roof, glm::scale(R, {h.w * 1.25f, h.roofH, h.d * 1.25f}), h.roof);
  }
  auto trunk = ToVertexObject(geom::cylinder(0.5f, 0.f, 1.f, 10)), cone = ToVertexObject(geom::cone(0.5f, 1.f, 16));
  for (auto& t : world::trees()) {
    add(trunk, glm::scale(glm::translate(I, {t.x, y0, t.z}), glm::vec3(0.03f, 0.08f, 0.03f) * t.s), {0.35f, 0.2f, 0.1f});
    for (int k = 0; k < 2; ++k) {
      float r = 0.16f * t.s * (1 - 0.3f * k);
      add(cone, glm::scale(glm::translate(I, {t.x, y0 + (0.06f + 0.09f * k) * t.s, t.z}), {r, 0.17f * t.s, r}),
          {0.12f, 0.38f, 0.2f});
    }
  }

  // Snow and glass go last: the renderer draws transparent nodes in scene order.
  auto globe = make_unique<GlobeNode>(grid_n_, flakes_);
  globe->camera = camera_ptr;
  globe_ = globe.get();
  root.AddChild(std::move(globe));
  auto glass = make_unique<SceneNode>();
  glass->CreateComponent<ShadingComponent>(std::make_shared<GlobeShader>("glass"));
  glass->CreateComponent<RenderingComponent>(ToVertexObject(geom::sphere(1.f, 48, 96)));
  root.AddChild(std::move(glass));
}

void SnowGlobeApp::DrawGUI() {
  ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
  ImGui::Begin("Snow Globe");
  ImGui::Text("%.0f fps | sim %.2f ms | N=%d", ImGui::GetIO().Framerate, globe_->sim_ms, grid_n_);
  ImGui::Text("resting flakes %d / %d", globe_->snow.restingCount(), globe_->snow.count());
  ImGui::TextDisabled("left-drag: shake   right-drag: orbit   scroll: zoom   space: kick");
  bool vort_on = globe_->fluid.vorticityEps > 0.f;
  if (ImGui::Checkbox("vorticity confinement", &vort_on)) globe_->fluid.vorticityEps = vort_on ? 4.f : 0.f;
  if (vort_on) ImGui::SliderFloat("strength", &globe_->fluid.vorticityEps, 0.5f, 5.f);   // >5 goes unstable
  bool swirl = globe_->snow_shader->show_vorticity > 0.f;
  if (ImGui::Checkbox("color snow by swirl", &swirl)) globe_->snow_shader->show_vorticity = swirl ? 1.f : 0.f;
  if (ImGui::Button("re-scatter snow")) globe_->snow.scatter();
  ImGui::End();
}
}  // namespace GLOO
