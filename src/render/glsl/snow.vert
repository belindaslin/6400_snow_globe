#version 330 core
uniform mat4 model_matrix, view_matrix, projection_matrix;
uniform vec3 camera_position;
uniform float point_scale;   // flake diameter (world units) * viewport height / 2
in vec3 vertex_position;
in vec4 vertex_color;        // (local |vorticity|, kind: 0 snow / 1 glitter, random 0..1, 1)
in vec3 vertex_normal;       // glitter: normal of its flat face
out float vorticity, kind, hue;
out vec3 face_normal, view_dir;
void main() {
  vec4 world = model_matrix * vec4(vertex_position, 1.0);
  gl_Position = projection_matrix * view_matrix * world;
  kind = vertex_color.g;
  gl_PointSize = point_scale * projection_matrix[1][1] / gl_Position.w * (kind > 0.5 ? 0.8 : 1.0);
  vorticity = vertex_color.r;
  hue = vertex_color.b;
  face_normal = vertex_normal;
  view_dir = normalize(camera_position - world.xyz);
}
