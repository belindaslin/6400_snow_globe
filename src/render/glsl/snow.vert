#version 330 core
uniform mat4 model_matrix, view_matrix, projection_matrix;
uniform float point_scale;   // flake diameter (world units) * viewport height / 2
in vec3 vertex_position;
in vec4 vertex_color;        // r = local |vorticity|
out float vorticity;
void main() {
  gl_Position = projection_matrix * view_matrix * model_matrix * vec4(vertex_position, 1.0);
  gl_PointSize = point_scale * projection_matrix[1][1] / gl_Position.w;
  vorticity = vertex_color.r;
}
