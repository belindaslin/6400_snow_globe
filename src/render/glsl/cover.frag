#version 330 core
// Accumulated snow: a soft white layer, opacity from the cover map, lit like the flakes (ambient,
// the key light with its shadows, and the warm lamps), drawn with premultiplied alpha.
in vec3 world_position;
in vec2 uv;
in float mask;
out vec4 frag_color;
uniform sampler2D cover_map, shadow_tex;
uniform mat4 world_to_light_ndc_matrix;
uniform vec3 camera_position, key_dir, key_color, ambient_color, point_atten;
uniform int num_points;
uniform vec3 point_pos[4], point_color[4];
float Shadow(vec3 p, vec3 N) {
  vec4 lp = world_to_light_ndc_matrix * vec4(p + N * 0.01, 1.0);
  vec3 s = lp.xyz / lp.w * 0.5 + 0.5;
  if (s.z > 1.0 || s.x < 0.0 || s.x > 1.0 || s.y < 0.0 || s.y > 1.0) return 1.0;
  vec2 t = 2.0 / vec2(textureSize(shadow_tex, 0));
  float l = 0.0;
  for (int i = 0; i < 4; ++i) {
    vec2 o = vec2(i & 1, i >> 1) * 2.0 - 1.0;
    l += s.z - 0.002 > texture(shadow_tex, s.xy + o * t).r ? 0.0 : 0.25;
  }
  return l;
}
void main() {
  float c = texture(cover_map, uv).r;
  float r = length(world_position.xz);
  float a = min(c * 1.15, 1.0) * mask * smoothstep(0.80, 0.72, r);   // fades out at the glass
  if (a < 0.01) discard;
  vec3 N = normalize(cross(dFdx(world_position), dFdy(world_position)));
  if (N.y < 0.0) N = -N;
  float lit = Shadow(world_position, N);
  float wrap = max((dot(N, -key_dir) + 0.3) / 1.3, 0.0);   // snow is translucent: light wraps past the terminator
  vec3 e = ambient_color * 2.2 + key_color * lit * wrap;
  for (int i = 0; i < num_points; ++i) {
    vec3 Lv = point_pos[i] - world_position;
    float d = length(Lv);
    float att = 1.0 / (point_atten.x + point_atten.y * d + point_atten.z * d * d);
    e += point_color[i] * att * max((dot(N, Lv / d) + 0.3) / 1.3, 0.0);
  }
  frag_color = vec4(vec3(0.92, 0.95, 1.0) * e * a, a);
}
