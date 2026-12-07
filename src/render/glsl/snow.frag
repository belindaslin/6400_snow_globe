#version 330 core
in float vorticity, kind, hue, lit, glint;
in vec3 world_pos, glitter_color;
out vec4 frag_color;
uniform mat4 view_matrix;
uniform vec3 camera_position, key_dir, key_color, ambient_color, point_atten;
uniform int num_points;
uniform vec3 point_pos[4], point_color[4];
uniform float show_vorticity;   // 0: natural colors, 1: tint every particle by the local swirl
// swirl heat-map: white (calm) -> yellow -> red (strong eddy)
vec3 Swirl(float w) {
  float t = clamp(w / 1.5, 0.0, 1.0);
  vec3 hot = mix(vec3(1.0, 0.95, 0.3), vec3(1.0, 0.1, 0.05), smoothstep(0.4, 1.0, t));
  return mix(vec3(1.0), hot, smoothstep(0.05, 0.35, t));
}
// Wrapped diffuse: snow is translucent, so light reaches past the terminator.
float Wrap(vec3 N, vec3 L) { return max((dot(N, L) + 0.4) / 1.4, 0.0); }
void main() {
  vec2 pc = gl_PointCoord * 2.0 - 1.0;
  vec3 c;
  float a;
  if (kind > 0.5) {
    // Glitter: the flake is a small diamond in the sprite's center. A flash adds a thin
    // four-point star around it.
    vec2 q = pc * (1.0 + 1.6 * glint);
    a = smoothstep(1.0, 0.7, abs(q.x) + abs(q.y));
    float star = glint * (exp(-abs(pc.y) * 22.0) * exp(-abs(pc.x) * 3.0) + exp(-abs(pc.x) * 22.0) * exp(-abs(pc.y) * 3.0));
    c = glitter_color;
    if (a + star < 0.01) discard;
    frag_color = vec4(mix(c, Swirl(vorticity), show_vorticity) * (a + 1.5 * star), a);   // star arms only add light
    return;
  } else {
    // Snow: an irregular, fluffy disk shaded as a sphere.
    float r = length(pc), ang = atan(pc.y, pc.x);
    float edge = 0.9 - 0.12 * (0.5 + 0.5 * sin(5.0 * ang + hue * 40.0)) * (0.5 + 0.5 * sin(3.0 * ang - hue * 23.0));
    a = smoothstep(edge, edge - 0.35, r);
    if (a < 0.01) discard;
    vec3 Nv = vec3(pc.x, -pc.y, sqrt(max(1.0 - min(r * r, 1.0), 0.0)));
    vec3 N = normalize(transpose(mat3(view_matrix)) * Nv);
    vec3 V = normalize(camera_position - world_pos);
    vec3 e = ambient_color * 2.2 + key_color * lit * (Wrap(N, -key_dir) + 0.35 * pow(max(dot(-V, -key_dir), 0.0), 4.0));
    for (int i = 0; i < num_points; ++i) {
      vec3 Lv = point_pos[i] - world_pos;
      float d = length(Lv);
      float att = 1.0 / (point_atten.x + point_atten.y * d + point_atten.z * d * d);
      e += point_color[i] * att * (Wrap(N, Lv / d) + 0.5 * pow(max(dot(-V, Lv / d), 0.0), 4.0));
    }
    c = vec3(0.92, 0.95, 1.0) * e;
    a *= 0.95;
  }
  frag_color = vec4(mix(c, Swirl(vorticity), show_vorticity) * a, a);   // premultiplied alpha
}
