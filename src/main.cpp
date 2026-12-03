#include <chrono>
#include <cstdlib>
#include <cstring>

#include "SnowGlobeApp.hpp"

using namespace GLOO;

int main(int argc, char** argv) {
  int n = 32, flakes = 4000, glitter = 1500;
  for (int i = 1; i + 1 < argc; ++i) {
    if (!std::strcmp(argv[i], "--n")) n = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--flakes")) flakes = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--glitter")) glitter = std::atoi(argv[++i]);
  }
  auto app = make_unique<SnowGlobeApp>("Snow Globe", glm::ivec2(1024, 768), n, flakes, glitter);
  app->SetupScene();

  using Clock = std::chrono::steady_clock;
  auto last = Clock::now(), start = last;
  while (!app->IsFinished()) {
    auto now = Clock::now();
    app->Tick(std::chrono::duration<double>(now - last).count(),
              std::chrono::duration<double>(now - start).count());
    last = now;
  }
  return 0;
}
