#include "game/Terrain.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "core/MathUtil.h"
#include "core/Noise.h"

namespace hm {
namespace {

glm::vec3 srgb(float r, float g, float b) { return glm::pow(glm::vec3(r, g, b), glm::vec3(2.2f)); }

}  // namespace

Terrain::Terrain(GroundFeatures features) : features_(std::move(features)) {
    // Water sits a little below the pond's rim.
    const Circle& pond = features_.pond;
    if (pond.radius > 0.0f) {
        float rim = 0.0f;
        constexpr int kSamples = 16;
        for (int i = 0; i < kSamples; ++i) {
            const float a = kTau * static_cast<float>(i) / kSamples;
            rim += height(pond.center + glm::vec2(std::cos(a), std::sin(a)) * (pond.radius + 1.0f));
        }
        waterLevel_ = rim / kSamples - 0.3f;
    }
}

float Terrain::height(glm::vec2 p) const {
    float h = 0.35f * std::sin(p.x * 0.08f + 1.3f) * std::cos(p.y * 0.07f + 0.4f) +
              0.6f * (noise::fbm(p.x * 0.03f + 10.0f, p.y * 0.03f + 3.0f, 3, 7) - 0.5f);

    // Rolling hills enclose the farm.
    const float edge = std::max(std::abs(p.x), std::abs(p.y));
    const float hills = smoothstep01((edge - features_.fieldHalfSize - 3.0f) / 40.0f);
    h += hills * hills * (9.0f + 10.0f * noise::fbm(p.x * 0.04f, p.y * 0.04f, 3, 11));

    const Circle& pond = features_.pond;
    if (pond.radius > 0.0f) {
        const float d = glm::length(p - pond.center);
        h -= 1.2f * (1.0f - smoothstep01((d - pond.radius * 0.3f) / (pond.radius * 0.7f + 1.5f)));
    }
    return h;
}

float Terrain::distanceToPath(glm::vec2 p) const {
    float best = std::numeric_limits<float>::max();
    for (const Segment& s : features_.paths) best = std::min(best, glm::length(p - closestPointOnSegment(s, p)));
    return best;
}

glm::vec3 Terrain::groundColor(glm::vec2 p, float h) const {
    const float n = noise::fbm(p.x * 0.07f, p.y * 0.07f, 3, 21);
    const float n2 = noise::value(p.x * 0.35f, p.y * 0.35f, 23);
    glm::vec3 c = glm::mix(srgb(0.33f, 0.58f, 0.2f), srgb(0.47f, 0.69f, 0.27f), n);
    c = glm::mix(c, srgb(0.6f, 0.7f, 0.3f), smoothstep01((n2 - 0.75f) * 5.0f) * 0.5f);

    const float edge = std::max(std::abs(p.x), std::abs(p.y));
    const float wild = smoothstep01((edge - features_.fieldHalfSize) / 12.0f);
    c = glm::mix(c, glm::mix(srgb(0.25f, 0.47f, 0.2f), srgb(0.36f, 0.55f, 0.22f), n), wild);

    const float pathFuzz = features_.pathWidth * (0.8f + 0.5f * n2);
    if (distanceToPath(p) < pathFuzz) c = glm::mix(srgb(0.66f, 0.52f, 0.34f), srgb(0.58f, 0.45f, 0.3f), n2);

    for (const Circle& m : features_.mud) {
        const float d = glm::length(p - m.center);
        if (d < m.radius * (0.85f + 0.3f * n2)) c = glm::mix(srgb(0.42f, 0.3f, 0.19f), srgb(0.36f, 0.25f, 0.16f), n2);
    }

    const Circle& pond = features_.pond;
    if (pond.radius > 0.0f && glm::length(p - pond.center) < pond.radius + 1.6f) {
        c = h < waterLevel_ - 0.25f ? srgb(0.34f, 0.4f, 0.27f) : srgb(0.79f, 0.71f, 0.5f);
    }
    // Per-triangle sparkle keeps the low-poly facets readable.
    return c * (0.94f + 0.12f * noise::hash2(static_cast<int>(p.x * 7.0f), static_cast<int>(p.y * 7.0f), 5));
}

Mesh Terrain::buildMesh(float cellSize) const {
    const int cells = static_cast<int>(2.0f * kExtent / cellSize);
    std::vector<glm::vec3> positions, colors;
    std::vector<std::uint32_t> indices;
    positions.reserve(static_cast<std::size_t>(cells * cells * 6));
    colors.reserve(positions.capacity());
    indices.reserve(positions.capacity());

    const auto corner = [&](int i, int j) {
        const glm::vec2 p{-kExtent + static_cast<float>(i) * cellSize, -kExtent + static_cast<float>(j) * cellSize};
        return glm::vec3(p.x, height(p), p.y);
    };
    const auto addTriangle = [&](const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
        const glm::vec3 centroid = (a + b + c) / 3.0f;
        const glm::vec3 color = groundColor({centroid.x, centroid.z}, centroid.y);
        for (const glm::vec3* v : {&a, &b, &c}) {
            indices.push_back(static_cast<std::uint32_t>(positions.size()));
            positions.push_back(*v);
            colors.push_back(color);
        }
    };

    for (int j = 0; j < cells; ++j) {
        for (int i = 0; i < cells; ++i) {
            const glm::vec3 p00 = corner(i, j), p10 = corner(i + 1, j);
            const glm::vec3 p01 = corner(i, j + 1), p11 = corner(i + 1, j + 1);
            // Counter-clockwise when viewed from above (+Y), alternating the diagonal.
            if ((i + j) % 2 == 0) {
                addTriangle(p00, p01, p11);
                addTriangle(p00, p11, p10);
            } else {
                addTriangle(p00, p01, p10);
                addTriangle(p10, p01, p11);
            }
        }
    }
    return Mesh::flatShaded(positions, colors, indices);
}

}  // namespace hm
