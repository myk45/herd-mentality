#include "game/Collision.h"

#include <algorithm>
#include <cmath>

#include <glm/geometric.hpp>

namespace hm {

glm::vec2 closestPointOnSegment(const Segment& s, glm::vec2 p) {
    const glm::vec2 ab = s.b - s.a;
    const float len2 = glm::dot(ab, ab);
    const float t = len2 > 0.0f ? std::clamp(glm::dot(p - s.a, ab) / len2, 0.0f, 1.0f) : 0.0f;
    return s.a + ab * t;
}

void CollisionWorld::addBox(glm::vec2 center, glm::vec2 h) {
    const glm::vec2 c[4] = {center + glm::vec2(-h.x, -h.y), center + glm::vec2(h.x, -h.y),
                            center + glm::vec2(h.x, h.y), center + glm::vec2(-h.x, h.y)};
    for (int i = 0; i < 4; ++i) addSegment(c[i], c[(i + 1) % 4]);
}

glm::vec2 CollisionWorld::resolve(glm::vec2 p, float radius, Fences fences) const {
    for (int iteration = 0; iteration < 2; ++iteration) {
        for (const Circle& c : circles_) {
            const glm::vec2 d = p - c.center;
            const float minDist = c.radius + radius;
            const float d2 = glm::dot(d, d);
            if (d2 < minDist * minDist) {
                const float dist = std::sqrt(d2);
                p = dist > 1e-5f ? c.center + d * (minDist / dist) : c.center + glm::vec2(minDist, 0.0f);
            }
        }
        if (fences == Fences::None) continue;
        for (const Segment& s : segments_) {
            if (s.jumpable && fences == Fences::TallOnly) continue;
            const glm::vec2 q = closestPointOnSegment(s, p);
            const glm::vec2 d = p - q;
            const float d2 = glm::dot(d, d);
            if (d2 < radius * radius) {
                const float dist = std::sqrt(d2);
                if (dist > 1e-5f) {
                    p = q + d * (radius / dist);
                } else {
                    const glm::vec2 ab = glm::normalize(s.b - s.a);
                    p = q + glm::vec2(-ab.y, ab.x) * radius;
                }
            }
        }
    }
    return p;
}

glm::vec2 CollisionWorld::avoidance(glm::vec2 p, float radius, float lookAhead) const {
    glm::vec2 steer{0.0f};
    const auto push = [&](glm::vec2 from, float surfaceDist) {
        if (surfaceDist < lookAhead) {
            const glm::vec2 d = p - from;
            const float len = glm::length(d);
            if (len > 1e-5f) steer += (d / len) * (1.0f - std::max(surfaceDist, 0.0f) / lookAhead);
        }
    };
    for (const Circle& c : circles_) {
        const glm::vec2 d = p - c.center;
        const float reach = c.radius + radius + lookAhead;
        if (glm::dot(d, d) < reach * reach) push(c.center, glm::length(d) - c.radius - radius);
    }
    for (const Segment& s : segments_) {
        const glm::vec2 q = closestPointOnSegment(s, p);
        push(q, glm::length(p - q) - radius);
    }
    return steer;
}

}  // namespace hm
