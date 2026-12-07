#include "render/SnowCover.hpp"

#include <algorithm>
#include <cmath>

#include "world.h"

namespace GLOO {
SnowCover::SnowCover() : bytes_(CoverField::R * CoverField::R, 0) {
  TextureConfig cfg{{GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE}, {GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE},
                    {GL_TEXTURE_MIN_FILTER, GL_LINEAR}, {GL_TEXTURE_MAG_FILTER, GL_LINEAR}};
  tex_ = std::make_shared<Texture>(cfg);
  tex_->Reserve(GL_R8, CoverField::R, CoverField::R, GL_RED, GL_UNSIGNED_BYTE);

  // Heights of the top surface (ground, roofs, trees) on a grid over the village footprint.
  const int G = 192;
  const float half = CoverField::kHalf, step = 2.f * half / G;
  auto height = [&](int i, int j) {
    return world::restHeight(-half + i * step, -half + j * step) + 0.012f;   // clears the roof models, which the analytic heights only approximate
  };
  std::vector<float> h((G + 1) * (G + 1));
  for (int j = 0; j <= G; ++j) for (int i = 0; i <= G; ++i) h[j * (G + 1) + i] = height(i, j);
  auto at = [&](int i, int j) { return h[std::clamp(j, 0, G) * (G + 1) + std::clamp(i, 0, G)]; };

  auto pos = make_unique<PositionArray>();
  auto nrm = make_unique<NormalArray>();
  for (int j = 0; j <= G; ++j) for (int i = 0; i <= G; ++i) {
    pos->push_back({-half + i * step, at(i, j), -half + j * step});
    // Snow stays on gentle slopes: the cliffs at roof edges and steep cones get none.
    float slope = std::max({std::abs(at(i + 1, j) - at(i, j)), std::abs(at(i, j) - at(i - 1, j)),
                            std::abs(at(i, j + 1) - at(i, j)), std::abs(at(i, j) - at(i, j - 1))}) / step;
    float t = std::clamp((slope - 0.8f) / (4.f - 0.8f), 0.f, 1.f);
    nrm->push_back({1.f - t * t * (3.f - 2.f * t), 0.f, 0.f});
  }
  auto idx = make_unique<IndexArray>();
  for (int j = 0; j < G; ++j) for (int i = 0; i < G; ++i) {
    unsigned a = j * (G + 1) + i, b = a + 1, c = a + (G + 1), d = c + 1;
    idx->insert(idx->end(), {a, c, b, b, c, d});
  }
  mesh = std::make_shared<VertexObject>();
  mesh->UpdatePositions(std::move(pos));
  mesh->UpdateNormals(std::move(nrm));
  mesh->UpdateIndices(std::move(idx));

  shader = std::make_shared<GlobeShader>("cover");
  shader->cover_map = tex_;
}

void SnowCover::Update(const Snow& snow, float dt) {
  snow.restingSnowWorld(rest_);
  field.update(rest_, dt);
  for (size_t c = 0; c < bytes_.size(); ++c)
    bytes_[c] = (unsigned char)std::lround(std::clamp(field.v[c], 0.f, 1.f) * 255.f);
  glBindTexture(GL_TEXTURE_2D, tex_->GetHandle());
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, CoverField::R, CoverField::R, GL_RED, GL_UNSIGNED_BYTE, bytes_.data());
}
}  // namespace GLOO
