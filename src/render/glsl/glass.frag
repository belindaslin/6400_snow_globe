#version 330 core
in vec3 world_position;
out vec4 frag_color;
uniform mat4 view_matrix, projection_matrix;
uniform vec3 camera_position;
uniform sampler2D scene_color, scene_depth, env_map;
uniform int glass_mode;   // 0 no glass, 1 refraction, 2 refraction + Fresnel reflection
uniform float env_turn;   // yaw of the environment, in turns
const float PI = 3.14159265;
vec3 Env(vec3 d) {   // equirectangular environment lookup
  return texture(env_map, vec2(atan(d.z, d.x) / (2.0 * PI) + 0.5 + env_turn, acos(clamp(-d.y, -1.0, 1.0)) / PI)).rgb;
}
vec2 ToScreen(vec3 p) {
  vec4 c = projection_matrix * view_matrix * vec4(p, 1.0);
  return c.xy / c.w * 0.5 + 0.5;
}
void main() {
  vec3 N = normalize(world_position);   // the globe is the unit sphere at the origin
  vec3 I = normalize(world_position - camera_position);
  if (dot(N, I) > 0.0) discard;         // front surface only
  vec2 uv = gl_FragCoord.xy / vec2(textureSize(scene_color, 0));
  if (texture(scene_depth, uv).r < gl_FragCoord.z) discard;   // the base is in front of the glass
  vec3 color = texture(scene_color, uv).rgb;
  if (glass_mode == 0) { frag_color = vec4(color, 1.0); return; }

  // Refraction, image-space approximation (cf. Wyman 2005): bend the view ray into the water
  // (the thin glass shell barely changes its direction), follow it to the globe's mid-plane
  // facing the camera, and sample the rendered interior there. Rays bend toward the axis, so
  // the village and snow appear magnified, like a ball lens.
  vec3 T = refract(I, N, 1.0 / 1.33);
  vec3 F = normalize(-camera_position);
  float t = clamp(dot(-world_position, F) / dot(T, F), 0.0, 2.0);
  color = texture(scene_color, ToScreen(world_position + T * t)).rgb * vec3(0.96, 0.98, 1.0);
  if (glass_mode == 2) {
    vec3 R = reflect(I, N);
    float fresnel = 0.04 + 0.96 * pow(1.0 - clamp(-dot(I, N), 0.0, 1.0), 5.0);   // Schlick, n = 1.5
    color = mix(color, Env(R), fresnel);
    color += pow(max(dot(R, normalize(vec3(0.5, 1.0, 0.6))), 0.0), 300.0);         // sun glint
  }
  frag_color = vec4(color, 1.0);
}
