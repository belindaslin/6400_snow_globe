#pragma once
#include <memory>

#include "gloo/Application.hpp"

namespace GLOO {
class GlobeNode;
class GlobeShader;
struct GlobeLighting;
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
  std::shared_ptr<GlobeLighting> lighting_;
};
}  // namespace GLOO
