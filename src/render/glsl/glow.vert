#version 330 core
// Emissive light sprites: the lantern flame and the fairy lights on the trees.
uniform mat4 model_matrix, view_matrix, projection_matrix;
uniform float point_scale, time;
in vec3 vertex_position;
in vec4 vertex_color;    // (linear rgb, twinkle phase 0..1)
in vec3 vertex_normal;   // (diameter in 0.022-unit flakes, brightness, twinkle depth 0..1)
out vec3 color;
void main() {
  gl_Position = projection_matrix * view_matrix * model_matrix * vec4(vertex_position, 1.0);
  float ph = 6.2832 * vertex_color.a;
  float tw = 0.5 + 0.5 * sin(time * (1.3 + 2.0 * vertex_color.a) + ph) * sin(time * 0.7 + 3.0 * ph);
  color = vertex_color.rgb * vertex_normal.y * mix(1.0, 0.25 + 0.75 * tw, vertex_normal.z);
  gl_PointSize = point_scale * projection_matrix[1][1] / gl_Position.w * vertex_normal.x;
}
