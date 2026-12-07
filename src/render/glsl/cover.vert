#version 330 core
// A heightfield draped over the ground, roofs and trees (heights from world::restHeight, computed
// once on the CPU); the snow cover map lifts it where snow has piled up.
uniform mat4 model_matrix, view_matrix, projection_matrix;
uniform sampler2D cover_map;
uniform float cover_thick;   // how high full cover lifts the layer (world units)
in vec3 vertex_position;     // village frame
in vec3 vertex_normal;       // x: 1 on gentle slopes, 0 on cliffs and steep faces (no snow there)
out vec3 world_position;
out vec2 uv;
out float mask;
const float kHalf = 0.85;    // CoverField::kHalf
void main() {
  uv = (vertex_position.xz + kHalf) / (2.0 * kHalf);
  mask = vertex_normal.x;
  vec3 p = vertex_position;
  p.y += texture(cover_map, uv).r * cover_thick;
  vec4 w = model_matrix * vec4(p, 1.0);
  world_position = w.xyz;
  gl_Position = projection_matrix * view_matrix * w;
}
