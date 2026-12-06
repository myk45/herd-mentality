#pragma once

#include <vector>

#include <glm/glm.hpp>

#include "game/Collision.h"
#include "game/Theme.h"
#include "gfx/Mesh.h"

namespace hm {

/// Ground features that shape and colour the terrain.
struct GroundFeatures {
    float fieldHalfSize = 46.0f;   // the farm fence; hills rise beyond it
    std::vector<Segment> paths;    // dirt tracks
    float pathWidth = 1.6f;
    std::vector<Circle> mud;
    Circle pond{{0.0f, 0.0f}, 0.0f};
    ThemePalette palette{};
};

/// Analytic heightfield shared by gameplay (placement) and rendering (mesh).
class Terrain {
public:
    static constexpr float kExtent = 120.0f;  // half-size of the rendered ground

    explicit Terrain(GroundFeatures features);

    float height(glm::vec2 p) const;
    glm::vec3 surface(glm::vec2 p, float lift = 0.0f) const { return {p.x, height(p) + lift, p.y}; }
    float waterLevel() const { return waterLevel_; }
    const GroundFeatures& features() const { return features_; }

    /// Flat-shaded, vertex-coloured triangle mesh of the ground.
    Mesh buildMesh(float cellSize) const;

private:
    glm::vec3 groundColor(glm::vec2 p, float h) const;
    float distanceToPath(glm::vec2 p) const;

    GroundFeatures features_;
    float waterLevel_ = 0.0f;
};

}  // namespace hm
