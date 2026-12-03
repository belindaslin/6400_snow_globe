#version 330 core
in vec3 world_position;
in vec3 world_normal;
out vec4 frag_color;
uniform vec3 camera_position;
void main() {  // placeholder: rim-weighted tint; real Fresnel/refraction comes later
  vec3 V = normalize(camera_position - world_position);
  vec3 N = normalize(world_normal); if (dot(N, V) < 0.0) N = -N;   // both shell layers face the viewer
  float f = pow(1.0 - max(dot(N, V), 0.0), 3.0);
  vec3 c = mix(vec3(0.55, 0.75, 0.95), vec3(1.0), f);
  float s = pow(max(dot(reflect(-normalize(vec3(0.5, 1.0, 0.6)), N), V), 0.0), 60.0);
  frag_color = vec4(c + s, 0.07 + 0.55 * f + s);
}
