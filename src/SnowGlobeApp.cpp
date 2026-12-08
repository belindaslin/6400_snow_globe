#include "SnowGlobeApp.hpp"

#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>
#include <map>

#include "GlobeNode.hpp"

#include "gloo/cameras/ArcBallCameraNode.hpp"
#include "gloo/components/CameraComponent.hpp"
#include "gloo/components/LightComponent.hpp"
#include "gloo/components/MaterialComponent.hpp"
#include "gloo/components/RenderingComponent.hpp"
#include "gloo/components/ShadingComponent.hpp"
#include "gloo/lights/AmbientLight.hpp"
#include "gloo/lights/DirectionalLight.hpp"
#include "gloo/lights/PointLight.hpp"
#include "gloo/MeshLoader.hpp"
#include "gloo/debug/PrimitiveFactory.hpp"
#include "gloo/shaders/PhongShader.hpp"
#include "render/GlobeShader.hpp"
#include "render/SnowCover.hpp"
#include "render/WindowShader.hpp"
#include "render/mesh.h"
#include "world.h"

namespace GLOO {
void SnowGlobeApp::SetupScene() {
  SceneNode& root = scene_->GetRootNode();
  world::setVillageAngle(0.f);

  // Everything that turns with the village (cabins, trees, lantern, snowman, their lamps) lives
  // under one node that is rotated about the vertical axis. The ground disk turns too (resting snow
  // rides on it), but it is a plain cylinder, so it is drawn static. The wooden base stays put.
  auto village = make_unique<SceneNode>();
  village_ = village.get();
  root.AddChild(std::move(village));

  // Camera: right-drag orbits, scroll zooms (left-drag is reserved for shaking).
  auto camera = make_unique<ArcBallCameraNode>(40.f, 4.f / 3.f, 4.2f);
  camera->GetTransform().SetPosition({0.f, 0.1f, 0.f});   // look at y = -0.1
  camera->GetTransform().SetRotation(glm::angleAxis(0.08f, glm::vec3(1, 0, 0)) *
                                     glm::angleAxis(-0.6f, glm::vec3(0, 1, 0)));
  camera->Calibrate();
  for (size_t i = 0; i < camera->GetChildrenCount(); ++i) camera->GetChild(i).SetActive(false);  // hide axes
  scene_->ActivateCamera(camera->GetComponentPtr<CameraComponent>());
  const CameraComponent* camera_ptr = camera->GetComponentPtr<CameraComponent>();
  root.AddChild(std::move(camera));

  // Lights for a winter night: a cool blue ambient fill, a warm shadow-casting key light from the
  // upper back-right (side-lit from the default view, so its shadows fall toward the camera), and warm point lights at the lantern and over the cabin doors. The same
  // values light the particles and the water (GlobeLighting).
  lighting_ = std::make_shared<GlobeLighting>();
  GlobeLighting& L = *lighting_;
  L.ambient = {0.09f, 0.12f, 0.22f};
  L.key_dir = -glm::normalize(glm::vec3(0.75f, 1.f, -0.7f));
  L.key_color = glm::vec3(1.f, 0.72f, 0.40f) * 1.15f;
  L.point_atten = {1.f, 0.f, 30.f};
  auto ambient = std::make_shared<AmbientLight>();
  ambient->SetAmbientColor(L.ambient);
  root.CreateComponent<LightComponent>(ambient);
  auto sun = std::make_shared<DirectionalLight>();
  sun->SetDirection(L.key_dir);
  sun->SetDiffuseColor(L.key_color);
  sun->SetSpecularColor(L.key_color * 0.4f);
  auto sun_node = make_unique<SceneNode>();
  sun_node->GetTransform().SetMatrix4x4(glm::inverse(glm::lookAt(-4.f * L.key_dir, glm::vec3(0), {0, 0, 1})));
  sun_node->CreateComponent<LightComponent>(sun);
  root.AddChild(std::move(sun_node));

  const float y0 = world::kGroundY;
  auto glow_pos = make_unique<PositionArray>();
  auto glow_col = make_unique<ColorArray>();
  auto glow_par = make_unique<NormalArray>();   // (size, brightness, twinkle depth)
  auto glow = [&](glm::vec3 p, glm::vec3 c, float size, float bright, float twinkle, float phase) {
    glow_pos->push_back(p);
    glow_col->push_back(glm::vec4(c, phase));
    glow_par->push_back({size, bright, twinkle});
  };
  auto warm_light = [&](glm::vec3 p, float power) {
    const glm::vec3 warm(1.f, 0.6f, 0.26f);
    auto light = std::make_shared<PointLight>();
    light->SetDiffuseColor(warm * power);
    light->SetSpecularColor(warm * power * 0.5f);
    light->SetAttenuation(L.point_atten);
    auto node = make_unique<SceneNode>();
    node->GetTransform().SetPosition(p);
    node->CreateComponent<LightComponent>(light);
    warm_nodes_.push_back(node.get());
    village_->AddChild(std::move(node));
    point_local_.push_back(p);
    L.point_pos[L.num_points] = p;
    L.point_color[L.num_points++] = warm * power;
    glow(p, glm::vec3(1.f, 0.72f, 0.4f), 2.2f, 8.f, 0.08f, 0.1f * L.num_points);
  };
  warm_light({0.f, y0 + 0.2f, 0.3f}, 1.6f);   // the lantern's lamp
  // A porch lamp over each cabin's door (local +z, scaled module units).
  for (auto& c : world::cabins()) {
    if (L.num_points == GlobeLighting::kMaxPoints) break;
    float a = glm::radians(c.rotY), z = (0.5f * c.cells + 0.12f) * world::kCabinScale;
    warm_light({c.x + z * std::sin(a), y0 + 0.85f * world::kCabinScale, c.z + z * std::cos(a)}, 0.7f);
  }
  num_warm_points_ = L.num_points;
  // Fairy lights spiralling up each tree: mostly warm white, with some red, green and blue.
  unsigned rng = 7;
  auto rnd = [&]() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) / 16777216.f; };
  for (auto& t : world::trees()) {
    float s = world::kTreeScale * t.s;
    for (int k = 0; k < 9; ++k) {
      float h = 0.45f + 1.3f * (k + 0.5f) / 9.f, r = 1.05f * 0.59f * (1.92f - h) / 1.52f, ang = 2.4f * k + t.rotY;
      float pick = rnd();
      glm::vec3 col = pick < 0.7f ? glm::vec3(1.f, 0.75f, 0.38f)
                    : pick < 0.8f ? glm::vec3(1.f, 0.12f, 0.08f)
                    : pick < 0.9f ? glm::vec3(0.15f, 1.f, 0.25f) : glm::vec3(0.25f, 0.4f, 1.f);
      glow({t.x + s * r * std::cos(ang), y0 + s * h, t.z + s * r * std::sin(ang)}, col, 0.6f, 5.f, 0.7f, rnd());
    }
  }

  // Accumulated snow draped over the ground, roofs and trees (built while the village is at angle 0).
  cover_ = std::make_shared<SnowCover>();
  cover_->shader->lighting = lighting_;
  {
    auto cover_node = make_unique<SceneNode>();
    cover_node->CreateComponent<ShadingComponent>(cover_->shader);
    cover_node->CreateComponent<RenderingComponent>(cover_->mesh);
    village_->AddChild(std::move(cover_node));
  }

  auto phong = std::make_shared<PhongShader>();
  window_shader_ = std::make_shared<WindowShader>(2.5f);   // cabin windows: Phong + warm emissive glass
  auto add = [&](std::shared_ptr<VertexObject> mesh, const glm::mat4& M, glm::vec3 color) {
    auto node = make_unique<SceneNode>();
    node->GetTransform().SetMatrix4x4(M);
    node->CreateComponent<ShadingComponent>(phong);
    node->CreateComponent<RenderingComponent>(mesh);
    node->CreateComponent<MaterialComponent>(std::make_shared<Material>(color, color, glm::vec3(0.25f), 32.f));
    root.AddChild(std::move(node));
  };

  // Kenney Holiday Kit models (assets/holiday, CC0): each OBJ group becomes a node sharing the
  // model's vertex object. Its MTL has no ambient color, so ambient reuses the diffuse texture.
  std::map<std::string, std::pair<std::shared_ptr<VertexObject>, std::vector<MeshGroup>>> models;
  auto place = [&](const std::string& name, const glm::mat4& M) {
    auto it = models.find(name);
    if (it == models.end()) {
      MeshData md = MeshLoader::Import("holiday/" + name + ".obj");
      for (auto& g : md.groups) {
        g.material->SetAmbientColor(g.material->GetDiffuseColor());
        g.material->SetAmbientTexture(g.material->GetDiffuseTexture());
      }
      it = models.emplace(name, std::make_pair(std::move(md.vertex_obj), std::move(md.groups))).first;
    }
    for (auto& g : it->second.second) {
      auto node = make_unique<SceneNode>();
      node->GetTransform().SetMatrix4x4(M);
      bool is_window = name.rfind("cabin-window", 0) == 0;
      if (is_window) node->CreateComponent<ShadingComponent>(window_shader_);
      else node->CreateComponent<ShadingComponent>(phong);
      node->CreateComponent<RenderingComponent>(it->second.first).SetDrawRange(g.start_face_index, g.num_indices);
      node->CreateComponent<MaterialComponent>(g.material);
      village_->AddChild(std::move(node));
    }
  };

  // Wooden base and snowy ground disk.
  const glm::mat4 I(1.f);
  add(ToVertexObject(geom::cylinder(0.95f, -1.25f, world::kBaseTop, 64)), I, {0.3f, 0.19f, 0.12f});
  add(ToVertexObject(geom::cylinder(world::kGroundRadius, world::kBaseTop, world::kGroundTop, 64)), I, {0.92f, 0.94f, 0.98f});

  // Cabins: a doorway in front, window walls on the sides, a plain back wall, corner posts, and a
  // bare gable roof per module (so settling snow shows) (each further module's roof slightly higher so overlaps don't z-fight).
  for (auto& c : world::cabins()) {
    glm::mat4 T = glm::scale(glm::rotate(glm::translate(I, {c.x, y0, c.z}), glm::radians(c.rotY), {0, 1, 0}),
                             glm::vec3(world::kCabinScale));
    for (int k = 0; k < c.cells; ++k) {
      glm::mat4 C = glm::translate(T, {0.f, 0.f, 0.5f * (c.cells - 1) - k});
      auto piece = [&](const char* name, float y, float deg) {
        place(name, glm::rotate(glm::translate(C, {0.f, y, 0.f}), glm::radians(deg), {0, 1, 0}));
      };
      piece(k % 2 ? "cabin-window-b" : "cabin-window-a", 0.f, 90.f);
      piece(k % 2 ? "cabin-window-a" : "cabin-wall", 0.f, -90.f);
      piece("cabin-roof-point", 1.f + 0.01f * k, 0.f);
      if (k == 0) { piece("cabin-doorway", 0.f, 0.f); piece("cabin-wall-roof-center", 1.f, 0.f); }
      if (k == 0) { piece("cabin-corner", 0.f, 0.f); piece("cabin-corner", 0.f, 90.f); }
      if (k == c.cells - 1) { piece("cabin-wall", 0.f, 180.f); piece("cabin-wall-roof-center", 1.f, 180.f); }
      if (k == c.cells - 1) { piece("cabin-corner", 0.f, 180.f); piece("cabin-corner", 0.f, 270.f); }
    }
  }
  for (auto& t : world::trees())
    place("tree", glm::scale(glm::rotate(glm::translate(I, {t.x, y0, t.z}), glm::radians(t.rotY), {0, 1, 0}),
                             glm::vec3(world::kTreeScale * t.s)));
  place("snowman", glm::scale(glm::rotate(glm::translate(I, {0.15f, y0, 0.33f}), 0.4f, {0, 1, 0}), glm::vec3(0.12f)));
  place("lantern", glm::scale(glm::translate(I, {0.0f, y0, 0.3f}), glm::vec3(0.13f)));

  // Environment (Poly Haven "Blaubeuren Church Square", CC0: a snowy old-town square at night): drawn as the background and
  // reflected/refracted by the glass.
  // Loaded as linear floats, so the street lights stay bright enough to bloom and to glint in glitter.
  auto env = std::make_shared<Texture>();
  env->LoadHDR(GetAssetDir() + "env/blaubeuren_church_square_2k.hdr");
  auto sky_shader = std::make_shared<GlobeShader>("sky");
  sky_shader->env_map = env;
  auto sky = make_unique<SceneNode>();
  sky->CreateComponent<ShadingComponent>(sky_shader);
  sky->CreateComponent<RenderingComponent>(std::shared_ptr<VertexObject>(PrimitiveFactory::CreateQuad()));
  root.AddChild(std::move(sky));

  // Snow and glitter, the glowing lamps, then the glass, which refracts the rendered interior in a
  // post-process, and the final composite (bloom and tonemapping).
  auto globe = make_unique<GlobeNode>(grid_n_, flakes_, glitter_);
  globe->camera = camera_ptr;
  globe->snow_shader->lighting = lighting_;
  globe->snow_shader->env_map = env;
  globe_ = globe.get();
  globe_->cover = cover_.get();
  // Follow the village's turn: rotate its node and the lamp positions the particle/water shaders use.
  globe_->village_changed = [this]() {
    glm::quat q = glm::angleAxis(world::villageAngle, glm::vec3(0, 1, 0));
    village_->GetTransform().SetRotation(q);
    for (size_t i = 0; i < point_local_.size() && i < size_t(GlobeLighting::kMaxPoints); ++i)
      lighting_->point_pos[i] = q * point_local_[i];
  };
  root.AddChild(std::move(globe));
  auto glow_vo = std::make_shared<VertexObject>();
  glow_vo->UpdatePositions(std::move(glow_pos));
  glow_vo->UpdateColors(std::move(glow_col));
  glow_vo->UpdateNormals(std::move(glow_par));
  auto glow_shader = std::make_shared<GlobeShader>("glow");
  glow_shader->lighting = lighting_;
  auto glow_node = make_unique<SceneNode>();
  glow_node->CreateComponent<ShadingComponent>(glow_shader);
  glow_node->CreateComponent<RenderingComponent>(glow_vo).SetDrawMode(DrawMode::Points);
  warm_nodes_.push_back(glow_node.get());
  village_->AddChild(std::move(glow_node));
  auto glass = make_unique<SceneNode>();
  glass_ = std::make_shared<GlobeShader>("glass", 1);
  glass_->env_map = env;
  glass_->lighting = lighting_;
  glass->CreateComponent<ShadingComponent>(glass_);
  glass->CreateComponent<RenderingComponent>(ToVertexObject(geom::sphere(1.f, 48, 96)));
  root.AddChild(std::move(glass));
  auto composite_shader = std::make_shared<GlobeShader>("composite", 2);
  composite_shader->lighting = lighting_;
  auto composite = make_unique<SceneNode>();
  composite->CreateComponent<ShadingComponent>(composite_shader);
  composite->CreateComponent<RenderingComponent>(std::shared_ptr<VertexObject>(PrimitiveFactory::CreateQuad()));
  root.AddChild(std::move(composite));
}

void SnowGlobeApp::DrawGUI() {
  ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
  ImGui::Begin("Snow Globe");
  ImGui::Text("%.0f fps | sim %.2f ms | N=%d", ImGui::GetIO().Framerate, globe_->sim_ms, grid_n_);
  ImGui::Text("resting %d / %d (snow %d, glitter %d)", globe_->snow.restingCount(), globe_->snow.count(),
              flakes_, glitter_);
  ImGui::Checkbox("PCG pressure solve (else Jacobi)", &globe_->fluid.useCG);
  ImGui::SameLine();
  ImGui::Text("%d iters, mean|div| %.4f", globe_->fluid.lastIters, globe_->fluid.divergence().meanAbs);
  ImGui::TextDisabled("left-drag: shake   right-drag: orbit   scroll: zoom   space: kick");
  bool vort_on = globe_->fluid.vorticityEps > 0.f;
  if (ImGui::Checkbox("vorticity confinement", &vort_on)) globe_->fluid.vorticityEps = vort_on ? 4.f : 0.f;
  if (vort_on) ImGui::SliderFloat("strength", &globe_->fluid.vorticityEps, 0.5f, 5.f);   // >5 goes unstable
  int swirl = globe_->snow_shader->show_vorticity > 0.f;
  ImGui::Text("particles:");
  ImGui::SameLine();
  ImGui::RadioButton("natural", &swirl, 0);
  ImGui::SameLine();
  ImGui::RadioButton("swirl colors", &swirl, 1);
  globe_->snow_shader->show_vorticity = float(swirl);
  if (ImGui::Button("re-scatter snow")) globe_->snow.scatter();
  ImGui::SliderFloat("village spin (rad/s)", &globe_->village_spin, -1.f, 1.f);
  ImGui::SliderFloat("village drag (1/s)", &globe_->fluid.dragStrength, 0.f, 10.f);
  ImGui::SliderFloat("drag reach", &globe_->fluid.dragReach, 0.02f, 0.5f);
  ImGui::Text("glass:");
  ImGui::SameLine();
  ImGui::RadioButton("none", &glass_->glass_mode, 0);
  ImGui::SameLine();
  ImGui::RadioButton("refraction", &glass_->glass_mode, 1);
  ImGui::SameLine();
  ImGui::RadioButton("+ Fresnel", &glass_->glass_mode, 2);
  ImGui::Checkbox("water (tint, haze, dispersion)", &lighting_->water);
  bool warm = warm_nodes_[0]->IsActive();
  if (ImGui::Checkbox("warm lamps", &warm)) {
    for (auto* n : warm_nodes_) n->SetActive(warm);
    lighting_->num_points = warm ? num_warm_points_ : 0;
  }
  ImGui::SliderFloat("snow layer", &cover_->field.strength, 0.f, 3.f);
  ImGui::SliderFloat("window glow", &window_shader_->glow_, 0.f, 6.f);
  ImGui::SliderFloat("exposure", &lighting_->exposure, 0.3f, 3.f);
  ImGui::SliderFloat("bloom", &lighting_->bloom, 0.f, 2.f);
  ImGui::End();
}
}  // namespace GLOO
