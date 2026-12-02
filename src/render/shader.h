#pragma once
#include "render/gl.h"
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <cstdio>
#include <cstdlib>

class Shader {
public:
    Shader(const char* vs, const char* fs) {
        GLuint v = compile(GL_VERTEX_SHADER, vs), f = compile(GL_FRAGMENT_SHADER, fs);
        id = glCreateProgram();
        glAttachShader(id, v); glAttachShader(id, f); glLinkProgram(id);
        GLint ok; glGetProgramiv(id, GL_LINK_STATUS, &ok);
        if (!ok) { char log[1024]; glGetProgramInfoLog(id, 1024, nullptr, log); std::fprintf(stderr, "link: %s\n", log); std::exit(1); }
        glDeleteShader(v); glDeleteShader(f);
    }
    void use() const { glUseProgram(id); }
    void set(const char* n, const glm::mat4& m) const { glUniformMatrix4fv(glGetUniformLocation(id, n), 1, GL_FALSE, glm::value_ptr(m)); }
    void set(const char* n, const glm::vec3& v) const { glUniform3fv(glGetUniformLocation(id, n), 1, glm::value_ptr(v)); }
    void set(const char* n, float x) const { glUniform1f(glGetUniformLocation(id, n), x); }
private:
    GLuint id;
    static GLuint compile(GLenum type, const char* src) {
        GLuint s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr); glCompileShader(s);
        GLint ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) { char log[1024]; glGetShaderInfoLog(s, 1024, nullptr, log); std::fprintf(stderr, "shader: %s\n", log); std::exit(1); }
        return s;
    }
};
