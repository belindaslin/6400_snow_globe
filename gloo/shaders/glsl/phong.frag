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

float CalcShadow() {
    vec3 p = light_ndc_position.xyz / light_ndc_position.w;
    p = p * 0.5 + 0.5;
    if (p.z > 1.0) {
        return 1.0;
    }
    float bias = 0.001;
    float depth = texture(shadow_tex, p.xy).r;
    if (p.z - bias > depth) {
        return 0.0;
    }
    return 1.0;
}

vec3 CalcAmbientLight() {
    return ambient_light.ambient * GetAmbientColor();
}

vec3 CalcPointLight(vec3 normal, vec3 view_dir) {
    PointLight light = point_light;
    vec3 light_dir = normalize(light.position - world_position);

    float diffuse_intensity = max(dot(normal, light_dir), 0.0);
    vec3 diffuse_color = diffuse_intensity * light.diffuse * GetDiffuseColor();

    vec3 reflect_dir = reflect(-light_dir, normal);
    // Matte when the material has no shininess (the Kenney models): pow(0, 0) is NaN.
    float specular_intensity = material.shininess < 1.0 ? 0.0 : pow(
        max(dot(view_dir, reflect_dir), 0.0), material.shininess);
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

    vec3 reflect_dir = reflect(-light_dir, normal);
    // Matte when the material has no shininess (the Kenney models): pow(0, 0) is NaN.
    float specular_intensity = material.shininess < 1.0 ? 0.0 : pow(
        max(dot(view_dir, reflect_dir), 0.0), material.shininess);
    vec3 specular_color = specular_intensity * 
        light.specular * GetSpecularColor();

    vec3 final_color = CalcShadow() * (diffuse_color + specular_color);
    return final_color;
}

