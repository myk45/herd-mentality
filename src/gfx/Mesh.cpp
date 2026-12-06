#include "gfx/Mesh.h"

#include <cstddef>
#include <utility>

#include <glm/glm.hpp>

namespace hm {

Mesh::Mesh(std::span<const Vertex> vertices, std::span<const std::uint32_t> indices)
    : indexCount_(static_cast<GLsizei>(indices.size())) {
    if (!vertices.empty()) {
        bounds_.min = bounds_.max = vertices.front().position;
        for (const Vertex& v : vertices) {
            bounds_.min = glm::min(bounds_.min, v.position);
            bounds_.max = glm::max(bounds_.max, v.position);
        }
    }

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glGenBuffers(1, &ebo_);
    glBindVertexArray(vao_);

    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size_bytes()), vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(indices.size_bytes()), indices.data(),
                 GL_STATIC_DRAW);

    const auto stride = static_cast<GLsizei>(sizeof(Vertex));
    glEnableVertexAttribArray(attrib::kPosition);
    glVertexAttribPointer(attrib::kPosition, 3, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<const void*>(offsetof(Vertex, position)));
    glEnableVertexAttribArray(attrib::kNormal);
    glVertexAttribPointer(attrib::kNormal, 3, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<const void*>(offsetof(Vertex, normal)));
    glEnableVertexAttribArray(attrib::kColor);
    glVertexAttribPointer(attrib::kColor, 3, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<const void*>(offsetof(Vertex, color)));
    glEnableVertexAttribArray(attrib::kEmissive);
    glVertexAttribPointer(attrib::kEmissive, 1, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<const void*>(offsetof(Vertex, emissive)));

    // Instance attributes: enabled here, pointed at an instance buffer per draw by the Renderer.
    for (GLuint i = 0; i < 5; ++i) {
        glEnableVertexAttribArray(attrib::kInstanceModel + i);
        glVertexAttribDivisor(attrib::kInstanceModel + i, 1);
    }
    glBindVertexArray(0);
}

Mesh Mesh::flatShaded(std::span<const glm::vec3> positions, std::span<const glm::vec3> colors,
                      std::span<const std::uint32_t> indices, std::span<const float> emissive) {
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> flatIndices;
    vertices.reserve(indices.size());
    flatIndices.reserve(indices.size());
    for (size_t t = 0; t + 2 < indices.size(); t += 3) {
        const glm::vec3& a = positions[indices[t]];
        const glm::vec3& b = positions[indices[t + 1]];
        const glm::vec3& c = positions[indices[t + 2]];
        const glm::vec3 cross = glm::cross(b - a, c - a);
        const float len = glm::length(cross);
        if (len < 1e-12f) continue;  // drop degenerate triangles
        const glm::vec3 n = cross / len;
        for (int k = 0; k < 3; ++k) {
            const std::uint32_t src = indices[t + static_cast<size_t>(k)];
            flatIndices.push_back(static_cast<std::uint32_t>(vertices.size()));
            vertices.push_back({positions[src], n, colors[src], emissive.empty() ? 0.0f : emissive[src]});
        }
    }
    return Mesh(vertices, flatIndices);
}

Mesh::~Mesh() { release(); }

Mesh::Mesh(Mesh&& other) noexcept
    : vao_(std::exchange(other.vao_, 0)),
      vbo_(std::exchange(other.vbo_, 0)),
      ebo_(std::exchange(other.ebo_, 0)),
      indexCount_(std::exchange(other.indexCount_, 0)),
      bounds_(other.bounds_) {}

Mesh& Mesh::operator=(Mesh&& other) noexcept {
    if (this != &other) {
        release();
        vao_ = std::exchange(other.vao_, 0);
        vbo_ = std::exchange(other.vbo_, 0);
        ebo_ = std::exchange(other.ebo_, 0);
        indexCount_ = std::exchange(other.indexCount_, 0);
        bounds_ = other.bounds_;
    }
    return *this;
}

void Mesh::release() {
    if (ebo_) glDeleteBuffers(1, &ebo_);
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    vao_ = vbo_ = ebo_ = 0;
}

}  // namespace hm
