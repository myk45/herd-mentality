#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "core/Random.h"
#include "game/Collision.h"
#include "game/Species.h"
#include "game/Terrain.h"
#include "game/Theme.h"

namespace hm {

enum class GateSide { North, South, East, West };

/// A rectangular fenced enclosure that accepts one species through a gate gap.
struct Pen {
    Species species;
    glm::vec2 center;
    glm::vec2 halfExtents;
    GateSide gate;
    float gateWidth;

    bool contains(glm::vec2 p, float margin = 0.0f) const {
        const glm::vec2 d = glm::abs(p - center);
        return d.x < halfExtents.x - margin && d.y < halfExtents.y - margin;
    }
    glm::vec2 clampInside(glm::vec2 p, float margin) const {
        return glm::clamp(p, center - halfExtents + margin, center + halfExtents - margin);
    }
    /// Outward unit normal of the gate wall.
    glm::vec2 gateNormal() const;
    glm::vec2 gateCenter() const;
};

/// How a prop behaves visually (mapped to render flags by the presentation layer).
enum class PropStyle { Solid, Foliage, Grass };

/// A static decoration placed in the world.
struct Prop {
    std::string model;
    glm::vec2 position;
    float heading = 0.0f;
    float scale = 1.0f;
    glm::vec4 tint{1.0f};
    PropStyle style = PropStyle::Solid;
};

/// The farm: terrain, pens, fences, props and the collision world built from them.
class Farm {
public:
    Farm(std::uint64_t seed, const Theme& theme);

    const Theme& theme() const { return theme_; }
    /// World positions of lantern flames (point lights at dusk and night).
    const std::vector<glm::vec3>& lanternLights() const { return lanternLights_; }

    const Terrain& terrain() const { return *terrain_; }
    const CollisionWorld& collision() const { return collision_; }
    const std::vector<Pen>& pens() const { return pens_; }
    const Pen& penFor(Species s) const { return pens_[static_cast<std::size_t>(s)]; }
    /// The pen containing p (with margin), or nullptr.
    const Pen* penAt(glm::vec2 p, float margin = 0.0f) const;
    const std::vector<Segment>& fences() const { return fences_; }
    const std::vector<Prop>& props() const { return props_; }

    float fieldHalfSize() const { return kFieldHalfSize; }
    glm::vec2 windmillPosition() const { return windmillPos_; }
    glm::vec2 dogStart() const { return {0.0f, 38.0f}; }
    const Circle& pond() const { return terrain_->features().pond; }
    glm::vec2 barnCenter() const { return barnCenter_; }
    glm::vec2 barnHalfExtents() const { return barnHalf_; }

    /// A random point near `center` that is inside the field, outside pens and clear of obstacles.
    glm::vec2 randomOpenPoint(Random& rng, glm::vec2 center, float spread, float clearance) const;
    bool isOpen(glm::vec2 p, float clearance) const;
    /// A point just outside the farm fence (where the fox comes from).
    glm::vec2 randomEdgePoint(Random& rng) const;

    static constexpr float kFieldHalfSize = 46.0f;

private:
    void buildPens();
    void buildFence(glm::vec2 a, glm::vec2 b, bool jumpable);
    void placeLanterns();
    const char* pick(const std::vector<WeightedModel>& models, Random& rng) const;
    void buildPenFences(const Pen& pen);
    void scatterProps(Random& rng);
    bool blocksLayout(glm::vec2 p, float clearance) const;

    const Theme& theme_;
    std::unique_ptr<Terrain> terrain_;
    std::vector<glm::vec3> lanternLights_;
    CollisionWorld collision_;
    std::vector<Pen> pens_;
    std::vector<Segment> fences_;
    std::vector<Prop> props_;
    std::vector<Segment> paths_;
    glm::vec2 windmillPos_{-10.0f, -37.0f};
    glm::vec2 barnCenter_{0.0f, -36.0f};
    glm::vec2 barnHalf_{3.2f, 4.2f};
};

}  // namespace hm
