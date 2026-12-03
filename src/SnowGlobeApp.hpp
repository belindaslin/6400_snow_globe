#pragma once
#include "gloo/Application.hpp"

namespace GLOO {
// Snow globe scene on the gloo framework: camera, lights, base, village and glass.
class SnowGlobeApp : public Application {
 public:
  SnowGlobeApp(const std::string& name, glm::ivec2 window_size, int grid_n, int flakes)
      : Application(name, window_size), grid_n_(grid_n), flakes_(flakes) {}
  void SetupScene() override;

 private:
  int grid_n_, flakes_;
};
}  // namespace GLOO
