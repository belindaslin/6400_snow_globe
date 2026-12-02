#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include "render/gl.h"
#include "render/mesh.h"
#include "render/shader.h"
#include "fluid/fluid3d.h"
#include "snow/particles.h"
#include "world.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static const char* kSceneVS = R"(#version 410 core
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNormal;
uniform mat4 uModel, uViewProj;
out vec3 vN; out vec3 vPos;
void main(){ vec4 w = uModel*vec4(aPos,1); vPos=w.xyz; vN=mat3(uModel)*aNormal; gl_Position=uViewProj*w; })";
static const char* kPhongFS = R"(#version 410 core
in vec3 vN; in vec3 vPos; out vec4 o;
uniform vec3 uColor, uEye;
void main(){
  vec3 N=normalize(vN), V=normalize(uEye-vPos);
  vec3 L1=normalize(vec3(0.5,1.0,0.6)), L2=normalize(vec3(-0.7,0.3,-0.4));
  vec3 c = uColor*(0.28 + 0.75*max(dot(N,L1),0.0) + 0.25*max(dot(N,L2),0.0));
  c += 0.25*pow(max(dot(N,normalize(L1+V)),0.0),32.0);
  o=vec4(c,1);
})";
static const char* kGlassFS = R"(#version 410 core
in vec3 vN; in vec3 vPos; out vec4 o;
uniform vec3 uEye;
void main(){   // placeholder: rim-weighted tint; real Fresnel/refraction comes later
  vec3 N=normalize(vN); if(!gl_FrontFacing) N=-N;
  vec3 V=normalize(uEye-vPos);
  float f=pow(1.0-max(dot(N,V),0.0),3.0);
  vec3 c=mix(vec3(0.55,0.75,0.95),vec3(1.0),f);
  float s=pow(max(dot(reflect(-normalize(vec3(0.5,1.0,0.6)),N),V),0.0),60.0);
  o=vec4(c+s, 0.07+0.55*f+s);
})";
static const char* kSnowVS = R"(#version 410 core
layout(location=0) in vec3 aPos; uniform mat4 uViewProj; uniform float uSize;
void main(){ gl_Position=uViewProj*vec4(aPos,1); gl_PointSize=uSize/gl_Position.w; })";
static const char* kSnowFS = R"(#version 410 core
out vec4 o;
void main(){ float d=length(gl_PointCoord-0.5)*2.0; float a=smoothstep(1.0,0.4,d); if(a<0.01) discard; o=vec4(1.0,1.0,1.0,0.95*a); })";

struct Input {
    float yaw = 0.6f, pitch = 0.25f, dist = 4.2f;
    double lastX = 0, lastY = 0; bool leftDown = false, rightDown = false, shift = false;
    glm::vec2 mouseVel{0};   // px/s, filtered
    bool haveLast = false;
} in;

int main(int argc, char** argv) {
    int N = 32, flakes = 4000;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--n") && i + 1 < argc) N = std::atoi(argv[++i]);
        if (!std::strcmp(argv[i], "--flakes") && i + 1 < argc) flakes = std::atoi(argv[++i]);
    }
    if (!glfwInit()) return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    GLFWwindow* win = glfwCreateWindow(1024, 768, "Snow Globe", nullptr, nullptr);
    if (!win) { std::fprintf(stderr, "window creation failed\n"); glfwTerminate(); return 1; }
    glfwMakeContextCurrent(win);
    glfwSwapInterval(1);

    glfwSetMouseButtonCallback(win, [](GLFWwindow* w, int b, int a, int mods) {
        if (b == GLFW_MOUSE_BUTTON_LEFT) in.leftDown = (a == GLFW_PRESS);
        if (b == GLFW_MOUSE_BUTTON_RIGHT) in.rightDown = (a == GLFW_PRESS);
        in.shift = (mods & GLFW_MOD_SHIFT) != 0;
        if (a == GLFW_PRESS) { glfwGetCursorPos(w, &in.lastX, &in.lastY); }
    });
    glfwSetCursorPosCallback(win, [](GLFWwindow*, double x, double y) {
        double dx = x - in.lastX, dy = y - in.lastY; in.lastX = x; in.lastY = y;
        if (in.rightDown || (in.leftDown && in.shift)) {
            in.yaw -= float(dx) * 0.005f;
            in.pitch = std::clamp(in.pitch + float(dy) * 0.005f, -0.2f, 1.4f);
        } else if (in.leftDown) {
            in.mouseVel = glm::mix(in.mouseVel, glm::vec2(float(dx), float(dy)) * 60.f, 0.5f);  // px/frame -> px/s
        }
    });
    glfwSetScrollCallback(win, [](GLFWwindow*, double, double dy) {
        in.dist = std::clamp(in.dist - float(dy) * 0.2f, 2.5f, 8.f);
    });

    Shader scene(kSceneVS, kPhongFS), glass(kSceneVS, kGlassFS), snowSh(kSnowVS, kSnowFS);
    Mesh sphere, box, cylBase, ground, cone4, coneTree, trunk;
    sphere.upload(geom::sphere(1.f, 48, 96));
    box.upload(geom::box(0.5f, 0.5f, 0.5f));
    cylBase.upload(geom::cylinder(0.95f, -1.25f, world::kGroundY, 64));
    ground.upload(geom::cylinder(world::kGroundRadius, world::kGroundY, world::kGroundY + 0.012f, 64));
    cone4.upload(geom::cone(0.7071f, 1.f, 4));
    coneTree.upload(geom::cone(0.5f, 1.f, 16));
    trunk.upload(geom::cylinder(0.5f, 0.f, 1.f, 10));

    GLuint snowVao, snowVbo;
    glGenVertexArrays(1, &snowVao); glGenBuffers(1, &snowVbo);
    glBindVertexArray(snowVao); glBindBuffer(GL_ARRAY_BUFFER, snowVbo);
    glBufferData(GL_ARRAY_BUFFER, flakes * sizeof(glm::vec3), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), nullptr);

    Fluid3D fluid(N, world::kFluidR);
    Snow snow(flakes);
    std::vector<glm::vec3> flakeWorld;
    std::printf("N=%d flakes=%d  | left-drag: shake  right-drag / shift+left: orbit  scroll: zoom  space: kick  esc: quit\n", N, flakes);

    using clk = std::chrono::steady_clock;
    auto last = clk::now(); double simMs = 0, titleT = 0; int frames = 0; float time = 0;
    glm::vec2 prevG{0};
    while (!glfwWindowShouldClose(win)) {
        if (glfwGetKey(win, GLFW_KEY_ESCAPE) == GLFW_PRESS) break;
        const float dt = 1.f / 60.f;

        // Camera basis for mapping screen-space shaking into the world.
        glm::vec3 eye(in.dist * std::cos(in.pitch) * std::sin(in.yaw), in.dist * std::sin(in.pitch),
                      in.dist * std::cos(in.pitch) * std::cos(in.yaw));
        glm::vec3 fwd = glm::normalize(-eye), right = glm::normalize(glm::cross(fwd, glm::vec3(0, 1, 0)));
        glm::vec3 up = glm::cross(right, fwd);

        // Globe velocity from the mouse; the water feels the opposite acceleration in the globe frame.
        glm::vec2 g = in.mouseVel * 0.002f;            // world units / s
        glm::vec2 a = (g - prevG) / dt; prevG = g;
        glm::vec3 aw = right * a.x - up * a.y;
        if (glfwGetKey(win, GLFW_KEY_SPACE) == GLFW_PRESS) aw += glm::vec3(std::sin(time * 40.f), 0.2f, std::cos(time * 33.f)) * 60.f;
        glm::vec3 af = -aw * world::kFluidR;
        float mag = glm::length(af); if (mag > 80.f) af *= 80.f / mag;
        in.mouseVel *= 0.8f;                           // decays when the mouse stops

        auto t0 = clk::now();
        fluid.step(dt, {af.x, af.y, af.z});
        snow.update(fluid, dt, time);
        simMs += std::chrono::duration<double, std::milli>(clk::now() - t0).count();
        time += dt;

        int fw, fh; glfwGetFramebufferSize(win, &fw, &fh);
        glViewport(0, 0, fw, fh);
        glClearColor(0.07f, 0.09f, 0.16f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST); glEnable(GL_MULTISAMPLE); glEnable(GL_PROGRAM_POINT_SIZE);
        float fov = glm::radians(40.f);
        glm::mat4 VP = glm::perspective(fov, float(fw) / std::max(fh, 1), 0.1f, 50.f) *
                       glm::lookAt(eye, glm::vec3(0, -0.1f, 0), glm::vec3(0, 1, 0));

        // Opaque scene.
        scene.use(); scene.set("uViewProj", VP); scene.set("uEye", eye);
        auto draw = [&](const Mesh& m, glm::mat4 M, glm::vec3 c) { scene.set("uModel", M); scene.set("uColor", c); m.draw(); };
        draw(cylBase, glm::mat4(1), {0.35f, 0.22f, 0.12f});
        draw(ground, glm::mat4(1), {0.92f, 0.94f, 0.98f});
        for (auto& h : world::houses()) {
            float y0 = world::kGroundY;
            draw(box, glm::scale(glm::translate(glm::mat4(1), {h.x, y0 + h.h * 0.5f, h.z}), {h.w, h.h, h.d}), h.wall);
            glm::mat4 R = glm::translate(glm::mat4(1), {h.x, y0 + h.h, h.z});
            R = glm::rotate(R, glm::radians(45.f), {0, 1, 0});
            draw(cone4, glm::scale(R, {h.w * 1.25f, h.roofH, h.d * 1.25f}), h.roof);
        }
        for (auto& t : world::trees()) {
            float y0 = world::kGroundY;
            draw(trunk, glm::scale(glm::translate(glm::mat4(1), {t.x, y0, t.z}), {0.03f * t.s, 0.08f * t.s, 0.03f * t.s}), {0.35f, 0.2f, 0.1f});
            for (int k = 0; k < 2; ++k)
                draw(coneTree, glm::scale(glm::translate(glm::mat4(1), {t.x, y0 + (0.06f + 0.09f * k) * t.s, t.z}),
                     {0.16f * t.s * (1 - 0.3f * k), 0.17f * t.s, 0.16f * t.s * (1 - 0.3f * k)}), {0.12f, 0.38f, 0.2f});
        }

        // Snow, then glass (both blended, no depth writes).
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
        snow.worldPositions(flakeWorld);
        glBindBuffer(GL_ARRAY_BUFFER, snowVbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, flakeWorld.size() * sizeof(glm::vec3), flakeWorld.data());
        snowSh.use(); snowSh.set("uViewProj", VP);
        snowSh.set("uSize", 0.022f * fh / (2.f * std::tan(fov * 0.5f)));
        glBindVertexArray(snowVao); glDrawArrays(GL_POINTS, 0, flakes);
        glass.use(); glass.set("uViewProj", VP); glass.set("uEye", eye); glass.set("uModel", glm::mat4(1));
        sphere.draw();
        glDepthMask(GL_TRUE); glDisable(GL_BLEND);

        glfwSwapBuffers(win);
        glfwPollEvents();

        ++frames;
        double now = std::chrono::duration<double>(clk::now() - last).count();
        if (now > 0.5) {
            char title[160];
            std::snprintf(title, sizeof title, "Snow Globe | %.0f fps | sim %.2f ms | N=%d | resting %d/%d",
                          frames / now, simMs / frames, N, snow.restingCount(), snow.count());
            glfwSetWindowTitle(win, title);
            last = clk::now(); frames = 0; simMs = 0;
        }
    }
    glfwTerminate();
}
