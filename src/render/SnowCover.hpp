#pragma once
#include <memory>

#include "gloo/VertexObject.hpp"
#include "gloo/gl_wrapper/Texture.hpp"
#include "render/GlobeShader.hpp"
#include "snow/cover.h"
#include "snow/particles.h"

namespace GLOO {
// Accumulated snow on the ground, roofs and trees. The geometry is a grid draped over the village's
// footprint (heights from world::restHeight, so call the constructor while the village angle is 0),
// drawn by the "cover" shader; its opacity and thickness come from a CoverField that is rebuilt from
// the resting flakes every frame and uploaded as a texture. Add `mesh` under the village node.
class SnowCover {
 public:
  SnowCover();
  void Update(const Snow& snow, float dt);   // call once per frame

  CoverField field;
  std::shared_ptr<GlobeShader> shader;
  std::shared_ptr<VertexObject> mesh;

 private:
  std::shared_ptr<Texture> tex_;
  std::vector<glm::vec3> rest_;
  std::vector<unsigned char> bytes_;
};
}  // namespace GLOO
