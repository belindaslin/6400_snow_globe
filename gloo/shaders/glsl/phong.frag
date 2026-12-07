#version 330 core

out vec4 frag_color;

struct AmbientLight {
    bool enabled;
    vec3 ambient;
};

struct PointLight {
    bool enabled;
    vec3 position;
    vec3 diffuse;
    vec3 specular;
    vec3 attenuation;
};

struct DirectionalLight {
    bool enabled;
    vec3 direction;
    vec3 diffuse;
    vec3 specular;
};
struct Material {
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
    float shininess;
};

in vec3 world_position;
in vec3 world_normal;
in vec2 tex_coord;
in vec4 light_ndc_position;

uniform vec3 camera_position;

uniform Material material; // material properties of the object
uniform AmbientLight ambient_light;
uniform PointLight point_light; 
uniform DirectionalLight directional_light;

uniform bool ambient_enabled;
uniform bool diffuse_enabled;
uniform bool specular_enabled;
uniform sampler2D ambient_tex;
uniform sampler2D diffuse_tex;
uniform sampler2D specular_tex;
uniform sampler2D shadow_tex;
uniform mat4 world_to_light_ndc_matrix;
uniform float window_glow;   // > 0 only for the cabin-window models: emissive glass (see WindowShader)

vec3 CalcAmbientLight();
vec3 CalcPointLight(vec3 normal, vec3 view_dir);
vec3 CalcDirectionalLight(vec3 normal, vec3 view_dir);

void main() {
    vec3 normal = normalize(world_normal);
    vec3 view_dir = normalize(camera_position - world_position);

    frag_color = vec4(0.0);

    if (ambient_light.enabled) {
        frag_color += vec4(CalcAmbientLight(), 1.0);
    }
    
    if (point_light.enabled) {
        frag_color += vec4(CalcPointLight(normal, view_dir), 1.0);
    }

    if (directional_light.enabled) {
        frag_color += vec4(CalcDirectionalLight(normal, view_dir), 1.0);
    }

    // Lit windows: the glass swatch of the colormap (u ~ 0.72) glows warm, in HDR so it blooms.
    if (window_glow > 0.0 && diffuse_enabled && tex_coord.x > 0.6) {
        frag_color.rgb += window_glow * vec3(1.0, 0.58, 0.22);
    }
}

vec3 GetAmbientColor() {
    if (ambient_enabled) {
        return pow(texture(ambient_tex, tex_coord).rgb, vec3(2.2));
    }
    return pow(material.ambient, vec3(2.2));
}

vec3 GetDiffuseColor() {
    if (diffuse_enabled) {
        return pow(texture(diffuse_tex, tex_coord).rgb, vec3(2.2));
    }
    return pow(material.diffuse, vec3(2.2));
}

vec3 GetSpecularColor() {
    if (specular_enabled) {
        return texture(specular_tex, tex_coord).rgb;
    }
    return material.specular;
}

// Soft shadow: 16 Poisson-disk taps over a ~1 cm penumbra, rotated per pixel so the sampling
// pattern turns into fine noise, with a normal offset and a slope-scaled bias against acne.
const vec2 kPoisson[16] = vec2[](
    vec2(-0.942, -0.399), vec2(0.946, -0.769), vec2(-0.094, -0.929), vec2(0.345, 0.294),
    vec2(-0.916, 0.458), vec2(-0.815, -0.879), vec2(-0.383, 0.277), vec2(0.975, 0.756),
    vec2(0.443, -0.975), vec2(0.537, -0.474), vec2(-0.265, -0.419), vec2(0.792, 0.191),
    vec2(-0.242, 0.997), vec2(-0.814, 0.914), vec2(0.200, 0.786), vec2(0.144, -0.141));
float CalcShadow(vec3 normal, vec3 light_dir) {
    float cos_t = clamp(dot(normal, light_dir), 0.0, 1.0);
    vec4 lp = world_to_light_ndc_matrix * vec4(world_position + normal * 0.004 * (1.0 - cos_t), 1.0);
    vec3 p = lp.xyz / lp.w * 0.5 + 0.5;
    if (p.z > 1.0) {
        return 1.0;
    }
    float bias = 0.0003 + 0.0012 * (1.0 - cos_t);
    vec2 texel = 1.0 / vec2(textureSize(shadow_tex, 0));
    float a = 6.2832 * fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
    mat2 rot = mat2(cos(a), sin(a), -sin(a), cos(a));
    float lit = 0.0;
    for (int i = 0; i < 16; ++i) {
        float depth = texture(shadow_tex, p.xy + rot * kPoisson[i] * 9.0 * texel).r;
        lit += p.z - bias > depth ? 0.0 : 1.0;
    }
    return lit / 16.0;
}

// Blinn-Phong lobe. Materials without a shininess (the Kenney models) are matte: pow(x, 0)
// would light every pixel and pow(0, 0) is NaN.
float SpecularLobe(vec3 normal, vec3 light_dir, vec3 view_dir) {
    if (material.shininess < 1.0) {
        return 0.0;
    }
    return pow(max(dot(normal, normalize(light_dir + view_dir)), 0.0), 2.0 * material.shininess);
}

vec3 CalcAmbientLight() {
    return ambient_light.ambient * GetAmbientColor();
}

vec3 CalcPointLight(vec3 normal, vec3 view_dir) {
    PointLight light = point_light;
    vec3 light_dir = normalize(light.position - world_position);

    float diffuse_intensity = max(dot(normal, light_dir), 0.0);
    vec3 diffuse_color = diffuse_intensity * light.diffuse * GetDiffuseColor();

    float specular_intensity = SpecularLobe(normal, light_dir, view_dir);
    vec3 specular_color = specular_intensity * 
        light.specular * GetSpecularColor();

    float distance = length(light.position - world_position);
    float attenuation = 1.0 / (light.attenuation.x + 
        light.attenuation.y * distance + 
        light.attenuation.z * (distance * distance));

    return attenuation * (diffuse_color + specular_color);
}

vec3 CalcDirectionalLight(vec3 normal, vec3 view_dir) {
    DirectionalLight light = directional_light;
    vec3 light_dir = normalize(-light.direction);
    float diffuse_intensity = max(dot(normal, light_dir), 0.0);
    vec3 diffuse_color = diffuse_intensity * light.diffuse * GetDiffuseColor();

    float specular_intensity = SpecularLobe(normal, light_dir, view_dir);
    vec3 specular_color = specular_intensity * 
        light.specular * GetSpecularColor();

    vec3 final_color = CalcShadow(normal, light_dir) * (diffuse_color + specular_color);
    return final_color;
}

