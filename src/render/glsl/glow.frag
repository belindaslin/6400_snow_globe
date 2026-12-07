#version 330 core
in vec3 color;
out vec4 frag_color;
void main() {
  float r = length(gl_PointCoord * 2.0 - 1.0);
  // A hot core plus a soft halo, added on top of the scene (premultiplied, alpha 0).
  float g = smoothstep(0.35, 0.0, r) + 0.25 * exp(-r * r * 6.0) * smoothstep(1.0, 0.6, r);
  if (g < 0.002) discard;
  frag_color = vec4(color * g, 0.0);
}
