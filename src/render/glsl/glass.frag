#version 330 core
in vec3 world_position;
out vec4 frag_color;
uniform mat4 view_matrix, projection_matrix;
uniform vec3 camera_position;
uniform sampler2D scene_color, scene_depth, env_map;
uniform int glass_mode;   // 0 no glass, 1 refraction, 2 refraction + Fresnel reflection
uniform int water;        // 1: absorption, haze, dispersion and shimmer of the water inside
uniform float env_turn;   // yaw of the environment, in turns
uniform vec3 key_dir, key_color, ambient_color, point_atten;
uniform int num_points;
uniform vec3 point_pos[4], point_color[4];
uniform float flow, time;
const float PI = 3.14159265;
vec3 Env(vec3 d) {   // equirectangular environment lookup (linear HDR)
  return texture(env_map, vec2(atan(d.z, d.x) / (2.0 * PI) + 0.5 + env_turn, acos(clamp(-d.y, -1.0, 1.0)) / PI)).rgb;
}
vec2 ToScreen(vec3 p) {
  vec4 c = projection_matrix * view_matrix * vec4(p, 1.0);
  return c.xy / c.w * 0.5 + 0.5;
}
// Refraction, image-space approximation (cf. Wyman 2005): bend the view ray into the water
// (the thin glass shell barely changes its direction), follow it to the globe's mid-plane
// facing the camera, and read the rendered interior there. Rays bend toward the axis, so the
// village and snow appear magnified, like a ball lens. Returns the screen position.
vec2 Refracted(vec3 I, vec3 N, float eta, vec3 wobble) {
  vec3 T = refract(I, N, 1.0 / eta);
  vec3 F = normalize(-camera_position);
  float t = clamp(dot(-world_position, F) / dot(T, F), 0.0, 2.0);
  return ToScreen(world_position + T * t + wobble);
}
float HG(float c, float g) {   // Henyey-Greenstein phase function
  return (1.0 - g * g) / (4.0 * PI * pow(1.0 + g * g - 2.0 * g * c, 1.5));
}
void main() {
  vec3 N = normalize(world_position);   // the globe is the unit sphere at the origin
  vec3 I = normalize(world_position - camera_position);
  if (dot(N, I) > 0.0) discard;         // front surface only
  vec2 uv = gl_FragCoord.xy / vec2(textureSize(scene_color, 0));
  if (texture(scene_depth, uv).r < gl_FragCoord.z) discard;   // the base is in front of the glass
  vec3 color = texture(scene_color, uv).rgb;
  if (glass_mode == 0) { frag_color = vec4(color, 1.0); return; }

  // Moving water bends light a little where it swirls: a faint shimmer that fades as it settles.
  vec3 p = world_position;
  vec3 wobble = water == 1 ? flow * 0.003 * vec3(sin(p.y * 23.0 + time * 3.1) + sin(p.z * 17.0 - time * 2.3),
                                                cos(p.x * 19.0 - time * 2.7) + sin(p.z * 29.0 + time * 1.9), 0.0) : vec3(0.0);
  // Dispersion: red bends least, blue most (water's indices at 650 and 450 nm). The mid-plane
  // approximation exaggerates the split away from the rim, so it fades out toward the center.
  vec2 uvg = Refracted(I, N, 1.333, wobble);
  if (water == 1) {
    float spread = 3.0 * smoothstep(0.75, 0.15, -dot(I, N));
    vec2 uvr = mix(uvg, Refracted(I, N, 1.331, wobble), spread), uvb = mix(uvg, Refracted(I, N, 1.337, wobble), spread);
    color = vec3(texture(scene_color, uvr).r, texture(scene_color, uvg).g, texture(scene_color, uvb).b);
  } else {
    color = texture(scene_color, uvg).rgb;
  }
  vec3 T = refract(I, N, 1.0 / 1.333);
  float cos_i = clamp(-dot(I, N), 0.0, 1.0);

  if (water == 1) {
    // Path length in the water: to the far side of the sphere, or to the village if it is closer.
    float d = -2.0 * dot(world_position, T);
    vec4 q = inverse(projection_matrix * view_matrix) * vec4(vec3(uvg, texture(scene_depth, uvg).r) * 2.0 - 1.0, 1.0);
    vec3 Q = q.xyz / q.w;
    if (length(Q) < 1.0) d = min(d, length(Q - world_position));
    d = clamp(d, 0.0, 2.0);   // the sphere's diameter (guards against stray depth values)
    // Beer-Lambert absorption (water swallows a little red) and light scattered toward the eye by
    // the fine particles suspended in it, mostly from the warm lamps. The lamps' own halos come from
    // bloom, so this is a broad glow (soft falloff, weak forward peak).
    color *= exp(-vec3(0.16, 0.06, 0.05) * d);
    vec3 S = ambient_color * 0.25 / (4.0 * PI) + key_color * 0.15 * HG(dot(T, -key_dir), 0.5);
    for (int k = 0; k < 4; ++k) {
      vec3 x = world_position + T * d * (float(k) + 0.5) / 4.0;
      for (int i = 0; i < num_points; ++i) {
        vec3 L = point_pos[i] - x;
        float r = length(L);
        S += 0.25 * point_color[i] / (1.0 + 8.0 * r * r) * HG(dot(T, L / r), 0.2);
      }
    }
    float haze = 1.0 - exp(-0.35 * d);
    color = color * (1.0 - 0.4 * haze) + haze * S * 1.5;
    // Near the silhouette the light inside reflects off the glass (total internal reflection), so
    // the edge of a water-filled globe looks like a dark, mirrored ring.
    float rim = smoothstep(0.38, 0.05, cos_i);
    vec2 uvm = ToScreen(world_position * 0.55);   // the interior, seen mirrored near the edge
    color = mix(color, 0.45 * texture(scene_color, uvm).rgb, rim * 0.6);
  } else {
    color *= vec3(0.96, 0.98, 1.0);
  }
  if (glass_mode == 2) {
    vec3 R = reflect(I, N);
    float fresnel = 0.04 + 0.96 * pow(1.0 - cos_i, 5.0);   // Schlick, n = 1.5
    color = mix(color, Env(R), fresnel);
    color += key_color * 6.0 * pow(max(dot(R, -key_dir), 0.0), 400.0);   // key light glint
  }
  frag_color = vec4(clamp(color, 0.0, 1000.0), 1.0);
}
