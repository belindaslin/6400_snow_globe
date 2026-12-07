#version 330 core
// Snow and glitter point sprites. Glitter is a flat mirror, so its whole shading (reflection,
// glints, holographic tint) is per particle and done here. Snow is shaded per pixel as a small
// flat translucent flake in snow.frag.
uniform mat4 model_matrix, view_matrix, projection_matrix, world_to_light_ndc_matrix;
uniform vec3 camera_position;
uniform float point_scale;   // flake diameter (world units) * viewport height / 2
uniform sampler2D shadow_tex, env_map;
uniform float env_turn;
uniform vec3 key_dir, key_color, point_atten;
uniform int num_points;
uniform vec3 point_pos[4], point_color[4];
in vec3 vertex_position;
in vec4 vertex_color;        // (local |vorticity|, kind: 0 snow / 1 glitter, random 0..1, 1)
in vec3 vertex_normal;       // normal of the flake's flat face (tumbles with the water)
out float vorticity, kind, hue, lit, glint;
out vec3 world_pos, glitter_color, flake_n;   // flake_n: the flake's face normal (world)
const float PI = 3.14159265;
vec3 Env(vec3 d) {
  return textureLod(env_map, vec2(atan(d.z, d.x) / (2.0 * PI) + 0.5 + env_turn, acos(clamp(-d.y, -1.0, 1.0)) / PI), 0.0).rgb;
}
float Shadow(vec3 p) {   // 4 taps at the particle's center: flakes darken under roofs and trees
  vec4 lp = world_to_light_ndc_matrix * vec4(p, 1.0);
  vec3 s = lp.xyz / lp.w * 0.5 + 0.5;
  if (s.z > 1.0) return 1.0;
  vec2 t = 2.0 / vec2(textureSize(shadow_tex, 0));
  float l = 0.0;
  for (int i = 0; i < 4; ++i) {
    vec2 o = vec2(i & 1, i >> 1) * 2.0 - 1.0;
    l += s.z - 0.002 > textureLod(shadow_tex, s.xy + o * t, 0.0).r ? 0.0 : 0.25;
  }
  return l;
}
void main() {
  vec4 world = model_matrix * vec4(vertex_position, 1.0);
  world_pos = world.xyz;
  gl_Position = projection_matrix * view_matrix * world;
  kind = vertex_color.g;
  vorticity = vertex_color.r;
  hue = vertex_color.b;
  lit = Shadow(world.xyz);
  vec3 V = normalize(camera_position - world.xyz);
  flake_n = normalize(vertex_normal);
  float size = (0.7 + 0.6 * fract(hue * 7.31)) * 0.62;   // snow: many small flakes that vary in size
  glint = 0.0;
  glitter_color = vec3(0.0);
  if (kind > 0.5) {
    vec3 N = normalize(vertex_normal);
    if (dot(N, V) < 0.0) N = -N;   // two-sided flake
    float NV = dot(N, V);
    // Base: gold, holographic silver, red or green foil. Holographic foil changes hue with angle.
    vec3 holo = 0.55 + 0.45 * cos(6.2832 * (vec3(0.0, 0.33, 0.67) + 1.7 * NV + hue * 3.0));
    vec3 base = hue < 0.3 ? vec3(1.0, 0.66, 0.22) : hue < 0.6 ? holo : hue < 0.8 ? vec3(0.9, 0.1, 0.12) : vec3(0.15, 0.75, 0.3);
    // Mirror reflection of the street, then sharp highlights from the key and the warm lamps.
    vec3 c = base * Env(reflect(-V, N)) * 0.9 + base * 0.05;
    vec3 H = normalize(-key_dir + V);
    vec3 spec = key_color * lit * pow(max(dot(N, H), 0.0), 300.0);
    for (int i = 0; i < num_points; ++i) {
      vec3 Lv = point_pos[i] - world.xyz;
      float d = length(Lv);
      float att = 1.0 / (point_atten.x + point_atten.y * d + point_atten.z * d * d);
      spec += point_color[i] * att * pow(max(dot(N, normalize(Lv / d + V)), 0.0), 300.0);
    }
    spec *= 40.0;
    spec *= 12.0 / max(12.0, max(spec.r, max(spec.g, spec.b)));   // a flake right at a lamp still flashes, but bounded
    glitter_color = c + spec * mix(vec3(1.0), base, 0.35);
    glint = clamp(dot(spec, vec3(0.3, 0.5, 0.2)) / 6.0, 0.0, 1.0);
    size = 0.8 * (1.0 + 1.6 * glint);   // a flashing flake throws a larger star
  }
  gl_PointSize = point_scale * projection_matrix[1][1] / gl_Position.w * size;
}
