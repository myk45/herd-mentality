#pragma once

#include <vector>

#include <glm/vec2.hpp>

namespace hm {

struct Segment {
    glm::vec2 a;
    glm::vec2 b;
};

struct Circle {
    glm::vec2 center;
    float radius;
};

/// Static 2D obstacles on the ground plane (fences as segments, trunks/rocks/pond as circles).
class CollisionWorld {
public:
    void addSegment(glm::vec2 a, glm::vec2 b) { segments_.push_back({a, b}); }
    void addCircle(glm::vec2 center, float radius) { circles_.push_back({center, radius}); }
    /// Axis-aligned box outline.
    void addBox(glm::vec2 center, glm::vec2 halfExtents);

    /// Pushes a circle of `radius` at `p` out of every obstacle. Segments are optional
    /// so agile creatures (the fox) can hop fences.
    glm::vec2 resolve(glm::vec2 p, float radius, bool includeSegments = true) const;

    /// Steering vector away from obstacles within `lookAhead` of the body's surface.
    glm::vec2 avoidance(glm::vec2 p, float radius, float lookAhead) const;

    const std::vector<Segment>& segments() const { return segments_; }
    const std::vector<Circle>& circles() const { return circles_; }

private:
    std::vector<Segment> segments_;
    std::vector<Circle> circles_;
};

/// Closest point to p on segment s.
glm::vec2 closestPointOnSegment(const Segment& s, glm::vec2 p);

}  // namespace hm
