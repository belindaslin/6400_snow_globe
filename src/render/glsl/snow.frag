#version 330 core
in float vorticity;
out vec4 frag_color;
uniform float show_vorticity;
void main() {
  float a = smoothstep(1.0, 0.4, length(gl_PointCoord - 0.5) * 2.0);
  if (a < 0.01) discard;
  // swirl heat-map: white (calm) -> yellow -> red (strong eddy)
  float t = clamp(vorticity / 1.5, 0.0, 1.0);
  vec3 hot = mix(vec3(1.0, 0.95, 0.3), vec3(1.0, 0.1, 0.05), smoothstep(0.4, 1.0, t));
  vec3 c = mix(vec3(1.0), hot, smoothstep(0.05, 0.35, t));
  frag_color = vec4(mix(vec3(1.0), c, show_vorticity), 0.95 * a);
}
