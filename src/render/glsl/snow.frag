#version 330 core
in float vorticity, kind, hue, lit, glint;
in vec3 world_pos, glitter_color, flake_n;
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
    // Snow: a small flat plastic flake, tumbling. Its face normal (world) is turned into view space;
    // a disc seen at that tilt is an ellipse whose short axis lies along the normal's screen
    // direction and is |n.z| times as long. The outline is irregular, the shading matte.
    vec3 n = normalize(mat3(view_matrix) * flake_n);
    float tilt = max(abs(n.z), 0.14);                       // edge-on flakes stay a thin sliver
    vec2 s = vec2(pc.x, -pc.y);                              // screen coordinates, y up
    vec2 m = length(n.xy) > 1e-4 ? normalize(n.xy) : vec2(1.0, 0.0);
    vec2 q = vec2(dot(s, m) / tilt, dot(s, vec2(-m.y, m.x)));   // coordinates in the flake's own plane
    float r = length(q), ang = atan(q.y, q.x);
    float edge = 0.92 - 0.2 * (0.5 + 0.5 * sin(3.0 * ang + hue * 40.0)) * (0.5 + 0.5 * sin(5.0 * ang - hue * 23.0));
    a = smoothstep(edge, edge - 0.14, r);
    if (a < 0.01) discard;
    vec3 N = normalize(flake_n);
    vec3 V = normalize(camera_position - world_pos);
    // Lit from both sides (thin translucent plastic): |N.L| lights the key, and a flake turned
    // toward a lamp brightens softly. A little forward scatter when the light is behind it.
    vec3 Lk = -key_dir;
    vec3 e = ambient_color * 2.2 + key_color * lit * (0.25 + 0.75 * abs(dot(N, Lk)) + 0.35 * pow(max(dot(-V, Lk), 0.0), 4.0));
    for (int i = 0; i < num_points; ++i) {
      vec3 Lv = point_pos[i] - world_pos;
      float d = length(Lv);
      vec3 Ld = Lv / d;
      float att = 1.0 / (point_atten.x + point_atten.y * d + point_atten.z * d * d);
      e += point_color[i] * att * (0.15 + 0.85 * abs(dot(N, Ld)) + 0.5 * pow(max(dot(-V, Ld), 0.0), 4.0));
    }
    c = vec3(0.92, 0.95, 1.0) * e;
    a *= 0.95;
  }
  frag_color = vec4(mix(c, Swirl(vorticity), show_vorticity) * a, a);   // premultiplied alpha
}
