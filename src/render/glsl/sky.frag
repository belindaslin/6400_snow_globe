#version 330 core
in vec2 ndc;
out vec4 frag_color;
uniform mat4 view_matrix, projection_matrix;
uniform vec3 camera_position;
uniform sampler2D env_map;   // equirectangular
uniform float env_turn;      // yaw of the environment, in turns
const float PI = 3.14159265;
vec3 Env(vec3 d) {
  return texture(env_map, vec2(atan(d.z, d.x) / (2.0 * PI) + 0.5 + env_turn, acos(clamp(-d.y, -1.0, 1.0)) / PI)).rgb;
}
void main() {
  vec4 p = inverse(projection_matrix * view_matrix) * vec4(ndc, 1.0, 1.0);
  frag_color = vec4(Env(normalize(p.xyz / p.w - camera_position)), 1.0);
}
