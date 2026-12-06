#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include <glm/vec3.hpp>

#include "gfx/GL.h"

namespace hm {

/// Vertex layout shared by every lit mesh (flat-shaded, vertex-coloured).
struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec3 color;
    float emissive = 0.0f;  // self-illumination strength (lanterns, windows)
};

/// Attribute locations, mirrored in assets/shaders/lit.vert and shadow.vert.
namespace attrib {
inline constexpr GLuint kPosition = 0;
inline constexpr GLuint kNormal = 1;
inline constexpr GLuint kColor = 2;
inline constexpr GLuint kInstanceModel = 3;  // occupies 3..6 (mat4)
inline constexpr GLuint kInstanceTint = 7;
inline constexpr GLuint kEmissive = 8;
}  // namespace attrib

struct Bounds {
    glm::vec3 min{0.0f};
    glm::vec3 max{0.0f};
};

/// GPU vertex/index buffers plus a VAO. Instance attributes are bound by the Renderer.
class Mesh {
public:
    Mesh(std::span<const Vertex> vertices, std::span<const std::uint32_t> indices);
    ~Mesh();
    Mesh(Mesh&& other) noexcept;
    Mesh& operator=(Mesh&& other) noexcept;
    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    void bind() const { glBindVertexArray(vao_); }
    GLsizei indexCount() const { return indexCount_; }
    const Bounds& bounds() const { return bounds_; }

    /// Builds a flat-shaded triangle list: every triangle gets its own vertices and face normal.
    static Mesh flatShaded(std::span<const glm::vec3> positions, std::span<const glm::vec3> colors,
                           std::span<const std::uint32_t> indices, std::span<const float> emissive = {});

private:
    void release();

    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    GLuint ebo_ = 0;
    GLsizei indexCount_ = 0;
    Bounds bounds_;
};

}  // namespace hm
