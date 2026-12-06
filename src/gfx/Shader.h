#pragma once

#include <string>
#include <string_view>
#include <unordered_map>

#include <glm/fwd.hpp>

#include "gfx/GL.h"

namespace hm {

/// A linked GLSL program with cached uniform locations. Move-only.
class Shader {
public:
    Shader() = default;
    /// Loads assets/shaders/<name>.vert and <name>.frag. Throws on compile/link failure.
    static Shader load(const std::string& name);
    static Shader fromSource(std::string_view vertexSrc, std::string_view fragmentSrc, const std::string& label);

    ~Shader();
    Shader(Shader&& other) noexcept;
    Shader& operator=(Shader&& other) noexcept;
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    void use() const { glUseProgram(program_); }

    void set(const char* name, int v);
    void set(const char* name, float v);
    void set(const char* name, const glm::vec2& v);
    void set(const char* name, const glm::vec3& v);
    void set(const char* name, const glm::vec4& v);
    void set(const char* name, const glm::mat4& m);

private:
    GLint location(const char* name);

    GLuint program_ = 0;
    std::unordered_map<std::string, GLint> locations_;
};

}  // namespace hm
