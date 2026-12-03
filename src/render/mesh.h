#pragma once
#include <glm/glm.hpp>
#include <cmath>
#include <vector>
#include "gloo/VertexObject.hpp"

struct Vertex { glm::vec3 p, n; };

namespace geom {
using glm::vec3;
inline void tri(std::vector<Vertex>& o, vec3 a, vec3 b, vec3 c, vec3 na, vec3 nb, vec3 nc) {
    o.push_back({a, na}); o.push_back({b, nb}); o.push_back({c, nc});
}
inline void quad(std::vector<Vertex>& o, vec3 a, vec3 b, vec3 c, vec3 d, vec3 n) {
    tri(o, a, b, c, n, n, n); tri(o, a, c, d, n, n, n);
}
inline std::vector<Vertex> sphere(float r, int stacks, int slices) {
    std::vector<Vertex> o;
    auto P = [&](int i, int j) {
        float th = 3.14159265f * i / stacks, ph = 6.2831853f * j / slices;
        return vec3(std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph));
    };
    for (int i = 0; i < stacks; ++i) for (int j = 0; j < slices; ++j) {
        vec3 a = P(i, j), b = P(i + 1, j), c = P(i + 1, j + 1), d = P(i, j + 1);
        tri(o, a * r, b * r, c * r, a, b, c); tri(o, a * r, c * r, d * r, a, c, d);
    }
    return o;
}
inline std::vector<Vertex> box(float hx, float hy, float hz) {
    std::vector<Vertex> o;
    vec3 s(hx, hy, hz);
    auto face = [&](vec3 n, vec3 u, vec3 v) {
        vec3 c = n * s;  u *= s; v *= s;
        quad(o, c - u - v, c + u - v, c + u + v, c - u + v, n);
    };
    face({1,0,0}, {0,0,-1}, {0,1,0}); face({-1,0,0}, {0,0,1}, {0,1,0});
    face({0,1,0}, {1,0,0}, {0,0,-1});  face({0,-1,0}, {1,0,0}, {0,0,1});
    face({0,0,1}, {1,0,0}, {0,1,0});   face({0,0,-1}, {-1,0,0}, {0,1,0});
    return o;
}
inline std::vector<Vertex> cylinder(float r, float y0, float y1, int seg) {
    std::vector<Vertex> o;
    for (int i = 0; i < seg; ++i) {
        float a0 = 6.2831853f * i / seg, a1 = 6.2831853f * (i + 1) / seg;
        vec3 d0(std::cos(a0), 0, std::sin(a0)), d1(std::cos(a1), 0, std::sin(a1));
        tri(o, d0 * r + vec3(0, y0, 0), d1 * r + vec3(0, y0, 0), d1 * r + vec3(0, y1, 0), d0, d1, d1);
        tri(o, d0 * r + vec3(0, y0, 0), d1 * r + vec3(0, y1, 0), d0 * r + vec3(0, y1, 0), d0, d1, d0);
        vec3 up(0, 1, 0), dn(0, -1, 0);
        tri(o, vec3(0, y1, 0), d0 * r + vec3(0, y1, 0), d1 * r + vec3(0, y1, 0), up, up, up);
        tri(o, vec3(0, y0, 0), d1 * r + vec3(0, y0, 0), d0 * r + vec3(0, y0, 0), dn, dn, dn);
    }
    return o;
}
// Base at y=0, apex at y=h.
inline std::vector<Vertex> cone(float r, float h, int seg) {
    std::vector<Vertex> o;
    for (int i = 0; i < seg; ++i) {
        float a0 = 6.2831853f * i / seg, a1 = 6.2831853f * (i + 1) / seg, am = 0.5f * (a0 + a1);
        vec3 p0(r * std::cos(a0), 0, r * std::sin(a0)), p1(r * std::cos(a1), 0, r * std::sin(a1)), apex(0, h, 0);
        vec3 n = glm::normalize(vec3(std::cos(am) * h, r, std::sin(am) * h));
        tri(o, p0, p1, apex, n, n, n);
        vec3 dn(0, -1, 0);
        tri(o, vec3(0), p1, p0, dn, dn, dn);
    }
    return o;
}
}  // namespace geom

// Non-indexed triangle list -> gloo vertex object (positions + normals).
inline std::shared_ptr<GLOO::VertexObject> ToVertexObject(const std::vector<Vertex>& verts) {
    auto pos = std::make_unique<GLOO::PositionArray>(), nrm = std::make_unique<GLOO::NormalArray>();
    for (auto& v : verts) { pos->push_back(v.p); nrm->push_back(v.n); }
    auto vo = std::make_shared<GLOO::VertexObject>();
    vo->UpdatePositions(std::move(pos));
    vo->UpdateNormals(std::move(nrm));
    return vo;
}
