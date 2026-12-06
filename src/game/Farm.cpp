#include "game/Farm.h"

#include <cmath>

#include "core/MathUtil.h"

namespace hm {

glm::vec2 Pen::gateNormal() const {
    switch (gate) {
        case GateSide::North: return {0.0f, -1.0f};
        case GateSide::South: return {0.0f, 1.0f};
        case GateSide::East: return {1.0f, 0.0f};
        case GateSide::West: return {-1.0f, 0.0f};
    }
    return {0.0f, 1.0f};
}

glm::vec2 Pen::gateCenter() const {
    const glm::vec2 n = gateNormal();
    return center + n * (std::abs(n.x) * halfExtents.x + std::abs(n.y) * halfExtents.y);
}

Farm::Farm(std::uint64_t seed, const Theme& theme) : theme_(theme) {
    buildPens();

    // Dirt tracks from the barn to every gate.
    const glm::vec2 barnDoor = barnCenter_ + glm::vec2(0.0f, barnHalf_.y + 0.5f);
    const glm::vec2 hub{0.0f, -6.0f};
    paths_ = {{barnDoor, hub}, {hub, {0.0f, 40.0f}}};
    for (const Pen& pen : pens_) {
        const glm::vec2 gate = pen.gateCenter() + pen.gateNormal() * 1.5f;
        const glm::vec2 elbow = (pen.gate == GateSide::South) ? glm::vec2(gate.x, hub.y - 8.0f) : glm::vec2(hub.x, gate.y);
        paths_.push_back({pen.gateCenter() - pen.gateNormal() * 2.0f, gate});
        paths_.push_back({gate, elbow});
        paths_.push_back({elbow, (pen.gate == GateSide::South) ? glm::vec2(hub.x, elbow.y) : hub});
    }

    GroundFeatures ground;
    ground.fieldHalfSize = kFieldHalfSize;
    ground.paths = paths_;
    const Pen& pigs = penFor(Species::Pig);
    ground.mud = {{pigs.center + glm::vec2(-1.0f, 1.5f), 3.2f}, {pigs.center + glm::vec2(9.5f, -6.0f), 2.2f}};
    ground.pond = {{8.0f, 20.0f}, 6.0f};
    ground.palette = theme_.palette;
    terrain_ = std::make_unique<Terrain>(std::move(ground));

    // Outer farm fence.
    const float f = kFieldHalfSize;
    buildFence({-f, -f}, {f, -f}, false);
    buildFence({f, -f}, {f, f}, false);
    buildFence({f, f}, {-f, f}, false);
    buildFence({-f, f}, {-f, -f}, false);
    for (const Pen& pen : pens_) buildPenFences(pen);

    // Landmarks.
    props_.push_back({theme_.house, barnCenter_, 0.0f, 1.0f});
    collision_.addBox(barnCenter_, barnHalf_);
    props_.push_back({theme_.landmark, windmillPos_, 0.0f, 1.0f});
    collision_.addCircle(windmillPos_, 1.6f);
    collision_.addCircle(pond().center, pond().radius + 0.6f);

    const Pen& chickens = penFor(Species::Chicken);
    const glm::vec2 coopPos = chickens.center + glm::vec2(2.6f, -2.4f);
    props_.push_back({theme_.coop, coopPos, -kPi * 0.5f, 1.0f});
    collision_.addBox(coopPos, {0.9f, 1.1f});

    const Pen& cows = penFor(Species::Cow);
    props_.push_back({"trough", cows.center + glm::vec2(0.0f, -4.6f), 0.0f, 1.0f});
    collision_.addBox(cows.center + glm::vec2(0.0f, -4.6f), {0.85f, 0.35f});
    props_.push_back({"trough", pigs.center + glm::vec2(-4.4f, -4.0f), kPi * 0.5f, 0.8f});

    const Pen& sheep = penFor(Species::Sheep);
    for (const glm::vec2 offset : {glm::vec2(-6.0f, -4.0f), glm::vec2(-4.6f, -4.3f)}) {
        props_.push_back({"haybale", sheep.center + offset, 0.3f, 1.0f});
        collision_.addCircle(sheep.center + offset, 0.6f);
    }
    for (const ThemeExtra& extra : theme_.extras) {
        props_.push_back({extra.model, extra.position, extra.heading, extra.scale});
        if (extra.collisionRadius > 0.0f) collision_.addCircle(extra.position, extra.collisionRadius * extra.scale);
    }
    placeLanterns();

    Random rng(seed);
    scatterProps(rng);
}

void Farm::placeLanterns() {
    std::vector<glm::vec2> spots = {barnCenter_ + glm::vec2(-2.4f, barnHalf_.y + 0.9f),
                                    barnCenter_ + glm::vec2(2.4f, barnHalf_.y + 0.9f),
                                    {1.9f, 8.0f}, {-1.9f, 21.0f}, {1.9f, 34.0f}, {-1.9f, -12.0f}};
    for (const Pen& pen : pens_) {
        const glm::vec2 n = pen.gateNormal();
        const glm::vec2 along{-n.y, n.x};
        spots.push_back(pen.gateCenter() - along * (pen.gateWidth * 0.5f + 0.9f) + n * 0.8f);
    }
    for (const glm::vec2& p : spots) {
        props_.push_back({theme_.lantern, p, 0.0f, 1.0f});
        collision_.addCircle(p, 0.25f);
        lanternLights_.push_back(terrain_->surface(p, theme_.lanternLightHeight));
    }
}

const char* Farm::pick(const std::vector<WeightedModel>& models, Random& rng) const {
    float total = 0.0f;
    for (const WeightedModel& m : models) total += m.weight;
    float r = rng.range(0.0f, total);
    for (const WeightedModel& m : models) {
        if ((r -= m.weight) <= 0.0f) return m.model;
    }
    return models.back().model;
}

void Farm::buildPens() {
    pens_.resize(kSpeciesCount);
    pens_[static_cast<std::size_t>(Species::Sheep)] = {Species::Sheep, {-24.0f, -27.0f}, {8.0f, 6.0f}, GateSide::South, 5.5f};
    pens_[static_cast<std::size_t>(Species::Pig)] = {Species::Pig, {-32.0f, 10.0f}, {6.5f, 7.0f}, GateSide::East, 5.0f};
    pens_[static_cast<std::size_t>(Species::Cow)] = {Species::Cow, {24.0f, -27.0f}, {8.5f, 6.5f}, GateSide::South, 6.0f};
    pens_[static_cast<std::size_t>(Species::Chicken)] = {Species::Chicken, {32.0f, 10.0f}, {5.5f, 5.5f}, GateSide::West, 4.0f};
}

void Farm::buildFence(glm::vec2 a, glm::vec2 b, bool jumpable) {
    fences_.push_back({a, b, jumpable});
    collision_.addSegment(a, b, jumpable);
}

void Farm::buildPenFences(const Pen& pen) {
    const glm::vec2 c = pen.center, h = pen.halfExtents;
    const glm::vec2 corners[4] = {c + glm::vec2(-h.x, -h.y), c + glm::vec2(h.x, -h.y), c + glm::vec2(h.x, h.y),
                                  c + glm::vec2(-h.x, h.y)};
    const GateSide sides[4] = {GateSide::North, GateSide::East, GateSide::South, GateSide::West};
    for (int i = 0; i < 4; ++i) {
        const glm::vec2 a = corners[i], b = corners[(i + 1) % 4];
        if (sides[i] != pen.gate) {
            buildFence(a, b, true);
            continue;
        }
        // Split the gate wall around a centred opening.
        const glm::vec2 mid = (a + b) * 0.5f;
        const glm::vec2 dir = glm::normalize(b - a);
        buildFence(a, mid - dir * (pen.gateWidth * 0.5f), true);
        buildFence(mid + dir * (pen.gateWidth * 0.5f), b, true);
    }
}

const Pen* Farm::penAt(glm::vec2 p, float margin) const {
    for (const Pen& pen : pens_) {
        if (pen.contains(p, margin)) return &pen;
    }
    return nullptr;
}

bool Farm::blocksLayout(glm::vec2 p, float clearance) const {
    for (const Pen& pen : pens_) {
        if (pen.contains(p, -clearance - 2.0f)) return true;
        if (glm::length(p - pen.gateCenter()) < 6.0f + clearance) return true;
    }
    if (glm::all(glm::lessThan(glm::abs(p - barnCenter_), barnHalf_ + clearance + 3.0f))) return true;
    if (glm::length(p - windmillPos_) < 3.0f + clearance) return true;
    if (glm::length(p - pond().center) < pond().radius + 2.0f + clearance) return true;
    for (const Segment& s : paths_) {
        if (glm::length(p - closestPointOnSegment(s, p)) < 2.0f + clearance) return true;
    }
    return false;
}

bool Farm::isOpen(glm::vec2 p, float clearance) const {
    const float limit = kFieldHalfSize - 1.5f - clearance;
    if (std::abs(p.x) > limit || std::abs(p.y) > limit) return false;
    if (penAt(p, -clearance - 0.5f)) return false;
    for (const Circle& c : collision_.circles()) {
        if (glm::length(p - c.center) < c.radius + clearance) return false;
    }
    for (const Segment& s : collision_.segments()) {
        if (glm::length(p - closestPointOnSegment(s, p)) < clearance) return false;
    }
    return true;
}

glm::vec2 Farm::randomOpenPoint(Random& rng, glm::vec2 center, float spread, float clearance) const {
    for (int attempt = 0; attempt < 64; ++attempt) {
        const glm::vec2 p = center + rng.inDisc() * spread;
        if (isOpen(p, clearance)) return p;
    }
    for (int attempt = 0; attempt < 256; ++attempt) {
        const glm::vec2 p{rng.range(-30.0f, 30.0f), rng.range(-5.0f, 35.0f)};
        if (isOpen(p, clearance)) return p;
    }
    return {0.0f, 30.0f};
}

glm::vec2 Farm::randomEdgePoint(Random& rng) const {
    const float d = kFieldHalfSize + 6.0f;
    const float t = rng.range(-d * 0.8f, d * 0.8f);
    switch (rng.rangeInt(0, 2)) {  // never from the north (behind the barn and pens)
        case 0: return {d, t};
        case 1: return {-d, t};
        default: return {t, d};
    }
}

void Farm::scatterProps(Random& rng) {
    const auto place = [&](const char* model, glm::vec2 p, float scale, float collideRadius, glm::vec4 tint,
                           PropStyle style) {
        props_.push_back({model, p, rng.range(0.0f, kTau), scale, tint, style});
        if (collideRadius > 0.0f) collision_.addCircle(p, collideRadius * scale);
    };

    // Trees inside the field give the herd something to flow around.
    for (int placed = 0, attempts = 0; placed < 14 && attempts < 2000; ++attempts) {
        const glm::vec2 p{rng.range(-42.0f, 42.0f), rng.range(-42.0f, 42.0f)};
        if (blocksLayout(p, 4.0f) || !isOpen(p, 4.0f)) continue;
        place(pick(theme_.fieldTrees, rng), p, rng.range(0.85f, 1.25f), 0.4f, glm::vec4(1.0f), PropStyle::Foliage);
        ++placed;
    }
    for (int placed = 0, attempts = 0; placed < 12 && attempts < 2000; ++attempts) {
        const glm::vec2 p{rng.range(-43.0f, 43.0f), rng.range(-43.0f, 43.0f)};
        if (blocksLayout(p, 1.5f) || !isOpen(p, 1.5f)) continue;
        place("rock", p, rng.range(0.6f, 1.3f), 0.7f, glm::vec4(1.0f), PropStyle::Solid);
        ++placed;
    }
    // Decor patch (pumpkins, clay pots, lavender, bamboo...).
    for (int i = 0; i < 14; ++i) {
        const glm::vec2 p = glm::vec2(-16.0f, 36.0f) + rng.inDisc() * 4.0f;
        if (!blocksLayout(p, 0.3f)) place(theme_.decor, p, rng.range(0.7f, 1.3f), 0.0f, glm::vec4(1.0f), PropStyle::Solid);
    }
    // Forest on the hills outside the fence.
    for (int i = 0; i < 420; ++i) {
        const float angle = rng.range(0.0f, kTau);
        const float r = rng.range(kFieldHalfSize + 5.0f, Terrain::kExtent - 8.0f);
        glm::vec2 p{std::cos(angle) * r, std::sin(angle) * r};
        p = glm::clamp(p, glm::vec2(-Terrain::kExtent + 6.0f), glm::vec2(Terrain::kExtent - 6.0f));
        if (std::max(std::abs(p.x), std::abs(p.y)) < kFieldHalfSize + 4.0f) continue;
        props_.push_back({pick(theme_.forestTrees, rng), p, rng.range(0.0f, kTau), rng.range(1.0f, 1.9f),
                          glm::vec4(1.0f), PropStyle::Foliage});
    }
    for (int i = 0; i < 60; ++i) {
        const glm::vec2 p{rng.range(-100.0f, 100.0f), rng.range(-100.0f, 100.0f)};
        if (std::max(std::abs(p.x), std::abs(p.y)) < kFieldHalfSize + 3.0f) continue;
        props_.push_back({"rock", p, rng.range(0.0f, kTau), rng.range(1.0f, 2.6f)});
    }

    // Grass tufts and wildflowers (no collision, drawn with wind sway).
    const auto& flowerColors = theme_.flowers;
    const auto onDirt = [&](glm::vec2 p) {
        if (glm::length(p - pond().center) < pond().radius + 1.5f) return true;
        for (const Segment& s : paths_) {
            if (glm::length(p - closestPointOnSegment(s, p)) < 1.8f) return true;
        }
        for (const Circle& m : terrain_->features().mud) {
            if (glm::length(p - m.center) < m.radius) return true;
        }
        return false;
    };
    for (int i = 0; i < 9000; ++i) {
        const glm::vec2 p{rng.range(-75.0f, 75.0f), rng.range(-75.0f, 75.0f)};
        if (onDirt(p)) continue;
        props_.push_back({"grass", p, rng.range(0.0f, kTau), rng.range(0.7f, 1.5f), glm::vec4(1.0f),
                          PropStyle::Grass});
    }
    for (int i = 0; i < 900; ++i) {
        const glm::vec2 p{rng.range(-44.0f, 44.0f), rng.range(-44.0f, 44.0f)};
        if (onDirt(p) || penAt(p, -0.5f)) continue;
        props_.push_back({"flower", p, rng.range(0.0f, kTau), rng.range(0.8f, 1.3f),
                          flowerColors[static_cast<std::size_t>(rng.rangeInt(0, 4))], PropStyle::Grass});
    }
}

}  // namespace hm
