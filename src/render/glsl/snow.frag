#version 330 core
in float vorticity, kind, hue;
in vec3 face_normal, view_dir;
out vec4 frag_color;
uniform float show_vorticity;   // 0: natural colors, 1: tint every particle by the local swirl
// swirl heat-map: white (calm) -> yellow -> red (strong eddy)
vec3 Swirl(float w) {
  float t = clamp(w / 1.5, 0.0, 1.0);
  vec3 hot = mix(vec3(1.0, 0.95, 0.3), vec3(1.0, 0.1, 0.05), smoothstep(0.4, 1.0, t));
  return mix(vec3(1.0), hot, smoothstep(0.05, 0.35, t));
}
void main() {
  vec2 pc = gl_PointCoord - 0.5;
  vec3 c;
  float a;
  if (kind > 0.5) {
    // Glitter: a small flat metallic flake (diamond sprite) that flashes when its tumbling face
    // mirrors the sun toward the eye.
    a = smoothstep(0.5, 0.35, abs(pc.x) + abs(pc.y));
    vec3 base = hue < 0.34 ? vec3(1.0, 0.78, 0.3) : hue < 0.67 ? vec3(0.85, 0.88, 0.95) : vec3(1.0, 0.35, 0.45);
    vec3 N = normalize(face_normal), L = normalize(vec3(0.5, 1.0, 0.6));
    float glint = pow(abs(dot(N, normalize(L + view_dir))), 30.0);
    c = base * (0.6 + 0.5 * abs(dot(N, L))) + vec3(1.0, 0.95, 0.85) * glint * 4.0;
  } else {
    a = 0.95 * smoothstep(1.0, 0.4, length(pc) * 2.0);
    c = vec3(1.0);
  }
  if (a < 0.01) discard;
  frag_color = vec4(mix(c, Swirl(vorticity), show_vorticity), a);
}
