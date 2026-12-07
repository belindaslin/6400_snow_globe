#version 330 core
in vec3 vertex_position;   // full-screen quad in NDC
out vec2 ndc;
void main() {
  ndc = vertex_position.xy;
  gl_Position = vec4(vertex_position.xy, 1.0, 1.0);   // at the far plane: only fills empty pixels
}
