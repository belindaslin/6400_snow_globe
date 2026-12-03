#version 330 core
uniform mat4 model_matrix, view_matrix, projection_matrix;
in vec3 vertex_position;
in vec3 vertex_normal;
out vec3 world_position;
out vec3 world_normal;
void main() {
  world_position = vec3(model_matrix * vec4(vertex_position, 1.0));
  world_normal = mat3(model_matrix) * vertex_normal;
  gl_Position = projection_matrix * view_matrix * vec4(world_position, 1.0);
}
