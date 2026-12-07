#pragma once
#include <memory>
#include <vector>

#include "gloo/Application.hpp"

namespace GLOO {
class GlobeNode;
class GlobeShader;
class WindowShader;
class SnowCover;
struct GlobeLighting;
class SceneNode;
// Snow globe scene on the gloo framework: camera, lights, base, village, and the simulated globe.
class SnowGlobeApp : public Application {
 public:
  SnowGlobeApp(const std::string& name, glm::ivec2 window_size, int grid_n, int flakes, int glitter)
      : Application(name, window_size), grid_n_(grid_n), flakes_(flakes), glitter_(glitter) {}
  void SetupScene() override;

 protected:
  void DrawGUI() override;

 private:
  int grid_n_, flakes_, glitter_;
  GlobeNode* globe_ = nullptr;
  std::shared_ptr<GlobeShader> glass_;
  std::shared_ptr<WindowShader> window_shader_;
  std::shared_ptr<GlobeLighting> lighting_;
  std::shared_ptr<SnowCover> cover_;      // accumulated snow layer
  SceneNode* village_ = nullptr;         // parent of everything that turns with the village
  std::vector<glm::vec3> point_local_;   // lamp positions in the village's frame
  std::vector<SceneNode*> warm_nodes_;   // the lamps' point lights and glow sprites
  int num_warm_points_ = 0;
};
}  // namespace GLOO
