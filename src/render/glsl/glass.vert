#version 330 core
uniform mat4 model_matrix, view_matrix, projection_matrix;
in vec3 vertex_position;
out vec3 world_position;
void main() {
  world_position = vec3(model_matrix * vec4(vertex_position, 1.0));
  gl_Position = projection_matrix * view_matrix * vec4(world_position, 1.0);
}
