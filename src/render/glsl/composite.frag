#version 330 core
// Final pass: box-filter the supersampled HDR image down to the window, add bloom from its mip
// chain, then grade, tonemap (ACES) and gamma-encode.
in vec2 ndc;
out vec4 frag_color;
uniform sampler2D scene_color;   // the post target (scene + glass), linear HDR, mipmapped
uniform float exposure, bloom;
vec3 ACES(vec3 x) {   // Narkowicz's fit of the ACES filmic curve
  return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}
// Four bilinear taps around uv at mip level L: smooths the blocky look of coarse levels.
vec3 Blur(vec2 uv, float L) {
  vec2 d = 0.75 * exp2(L) / vec2(textureSize(scene_color, 0));
  return 0.25 * (textureLod(scene_color, uv + vec2(d.x, d.y), L).rgb + textureLod(scene_color, uv + vec2(-d.x, d.y), L).rgb +
                 textureLod(scene_color, uv + vec2(d.x, -d.y), L).rgb + textureLod(scene_color, uv - d, L).rgb);
}
void main() {
  vec2 uv = ndc * 0.5 + 0.5;
  vec2 f = 0.25 * vec2(dFdx(uv.x), dFdy(uv.y));   // a quarter of one window pixel
  vec3 c = 0.25 * (textureLod(scene_color, uv + f, 0.0).rgb + textureLod(scene_color, uv - f, 0.0).rgb +
                   textureLod(scene_color, uv + vec2(f.x, -f.y), 0.0).rgb + textureLod(scene_color, uv + vec2(-f.x, f.y), 0.0).rgb);
  // Bloom: only light above ~1 spreads, tight halos (fine levels) plus a broad warm glow.
  vec3 b = vec3(0.0);
  const float w[5] = float[](0.30, 0.25, 0.20, 0.15, 0.10);
  for (int i = 0; i < 5; ++i) b += w[i] * max(Blur(uv, 2.0 + float(i)) - 0.9, 0.0);
  c = max(c, 0.0);
  c += bloom * b * vec3(1.0, 0.9, 0.75);
  c = max(mix(vec3(dot(c, vec3(0.2126, 0.7152, 0.0722))), c, 1.15), 0.0);   // a little more saturation
  c *= 1.0 - 0.22 * dot(ndc, ndc);                 // vignette
  c = ACES(c * exposure);
  frag_color = vec4(pow(c, vec3(1.0 / 2.2)), 1.0);
}
