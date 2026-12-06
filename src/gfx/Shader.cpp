#include "gfx/Shader.h"

#include <stdexcept>
#include <utility>

#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "core/Paths.h"

namespace hm {
namespace {

GLuint compile(GLenum type, std::string_view source, const std::string& label) {
    const GLuint shader = glCreateShader(type);
    const char* src = source.data();
    const auto len = static_cast<GLint>(source.size());
    glShaderSource(shader, 1, &src, &len);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char infoLog[4096];
        glGetShaderInfoLog(shader, sizeof(infoLog), nullptr, infoLog);
        glDeleteShader(shader);
        throw std::runtime_error("shader compile failed (" + label + "):\n" + infoLog);
    }
    return shader;
}

}  // namespace

Shader Shader::load(const std::string& name) {
    const std::string vs = readTextFile(Paths::asset("shaders/" + name + ".vert"));
    const std::string fs = readTextFile(Paths::asset("shaders/" + name + ".frag"));
    return fromSource(vs, fs, name);
}

Shader Shader::fromSource(std::string_view vertexSrc, std::string_view fragmentSrc, const std::string& label) {
    const GLuint vs = compile(GL_VERTEX_SHADER, vertexSrc, label + ".vert");
    const GLuint fs = compile(GL_FRAGMENT_SHADER, fragmentSrc, label + ".frag");
    Shader shader;
    shader.program_ = glCreateProgram();
    glAttachShader(shader.program_, vs);
    glAttachShader(shader.program_, fs);
    glLinkProgram(shader.program_);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(shader.program_, GL_LINK_STATUS, &ok);
    if (!ok) {
        char infoLog[4096];
        glGetProgramInfoLog(shader.program_, sizeof(infoLog), nullptr, infoLog);
        throw std::runtime_error("shader link failed (" + label + "):\n" + infoLog);
    }
    return shader;
}

Shader::~Shader() {
    if (program_) glDeleteProgram(program_);
}

Shader::Shader(Shader&& other) noexcept
    : program_(std::exchange(other.program_, 0)), locations_(std::move(other.locations_)) {}

Shader& Shader::operator=(Shader&& other) noexcept {
    if (this != &other) {
        if (program_) glDeleteProgram(program_);
        program_ = std::exchange(other.program_, 0);
        locations_ = std::move(other.locations_);
    }
    return *this;
}

GLint Shader::location(const char* name) {
    auto it = locations_.find(name);
    if (it != locations_.end()) return it->second;
    const GLint loc = glGetUniformLocation(program_, name);
    locations_.emplace(name, loc);
    return loc;
}

void Shader::set(const char* name, int v) { glUniform1i(location(name), v); }
void Shader::set(const char* name, float v) { glUniform1f(location(name), v); }
void Shader::set(const char* name, const glm::vec2& v) { glUniform2f(location(name), v.x, v.y); }
void Shader::set(const char* name, const glm::vec3& v) { glUniform3f(location(name), v.x, v.y, v.z); }
void Shader::set(const char* name, const glm::vec4& v) { glUniform4f(location(name), v.x, v.y, v.z, v.w); }
void Shader::set(const char* name, const glm::mat4& m) {
    glUniformMatrix4fv(location(name), 1, GL_FALSE, glm::value_ptr(m));
}

}  // namespace hm
