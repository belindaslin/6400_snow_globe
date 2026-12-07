#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "SnowGlobeApp.hpp"
#include "gloo/external.hpp"
#include "stb_image_write.h"

using namespace GLOO;

// Writes the window's framebuffer to a PNG (reads the app's own GL buffer, so it needs no screen access).
static void SaveFramebuffer(const std::string& path) {
  GLFWwindow* win = glfwGetCurrentContext();
  int w, h;
  glfwGetFramebufferSize(win, &w, &h);
  std::vector<unsigned char> px(size_t(w) * h * 4), flipped(px.size());
  glReadBuffer(GL_FRONT);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  for (int y = 0; y < h; ++y)
    std::memcpy(&flipped[size_t(y) * w * 4], &px[size_t(h - 1 - y) * w * 4], size_t(w) * 4);
  for (size_t i = 3; i < flipped.size(); i += 4) flipped[i] = 255;
  stbi_write_png(path.c_str(), w, h, 4, flipped.data(), w * 4);
  std::printf("wrote %s (%dx%d)\n", path.c_str(), w, h);
}

int main(int argc, char** argv) {
  int n = 32, flakes = 9000, glitter = 1500;
  // --shot <prefix> --shot-times 3,12,25: step the simulation at a fixed 60 Hz, save <prefix>_<t>.png at
  // each of those simulated seconds, and exit.
  std::string shot_prefix;
  std::set<int> shot_frames;
  for (int i = 1; i + 1 < argc; ++i) {
    if (!std::strcmp(argv[i], "--n")) n = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--flakes")) flakes = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--glitter")) glitter = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--shot")) shot_prefix = argv[++i];
    else if (!std::strcmp(argv[i], "--shot-times"))
      for (const char* q = argv[++i]; *q;) { shot_frames.insert(std::atoi(q) * 60); while (*q && *q != ',') ++q; if (*q) ++q; }
  }
  auto app = make_unique<SnowGlobeApp>("Snow Globe", glm::ivec2(1024, 768), n, flakes, glitter);
  app->SetupScene();

  if (!shot_prefix.empty()) {
    int last_frame = shot_frames.empty() ? 0 : *shot_frames.rbegin();
    for (int f = 1; f <= last_frame && !app->IsFinished(); ++f) {
      app->Tick(1.0 / 60, f / 60.0);
      if (shot_frames.count(f)) SaveFramebuffer(shot_prefix + "_" + std::to_string(f / 60) + "s.png");
    }
    return 0;
  }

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
