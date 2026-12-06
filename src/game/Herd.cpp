#include "game/Herd.h"

#include <algorithm>
#include <cmath>

#include "core/MathUtil.h"
#include "game/Dog.h"

namespace hm {
namespace {

constexpr float kFoxFearRadius = 7.0f;
constexpr float kPenAssistRadius = 7.0f;
constexpr float kTurnRate = 7.0f;

int cellCoord(float v, float origin, float size, int dim) {
    return std::clamp(static_cast<int>((v - origin) / size), 0, dim - 1);
}

}  // namespace

void HerdSystem::rebuildGrid(const std::vector<Animal>& animals) {
    for (auto& cell : grid_) cell.clear();
    for (std::size_t i = 0; i < animals.size(); ++i) {
        if (!animals[i].isActive() || animals[i].state == AnimalState::Carried) continue;
        const int cx = cellCoord(animals[i].position.x, kGridOrigin, kCellSize, kGridDim);
        const int cy = cellCoord(animals[i].position.y, kGridOrigin, kCellSize, kGridDim);
        grid_[static_cast<std::size_t>(cy * kGridDim + cx)].push_back(static_cast<int>(i));
    }
}

template <typename Fn>
void HerdSystem::forEachNear(glm::vec2 p, float radius, Fn&& fn) const {
    const int x0 = cellCoord(p.x - radius, kGridOrigin, kCellSize, kGridDim);
    const int x1 = cellCoord(p.x + radius, kGridOrigin, kCellSize, kGridDim);
    const int y0 = cellCoord(p.y - radius, kGridOrigin, kCellSize, kGridDim);
    const int y1 = cellCoord(p.y + radius, kGridOrigin, kCellSize, kGridDim);
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            for (int index : grid_[static_cast<std::size_t>(y * kGridDim + x)]) fn(index);
        }
    }
}

HerdSystem::Neighborhood HerdSystem::gatherNeighbors(const std::vector<Animal>& animals, const Animal& self) const {
    const SpeciesTraits& t = traits(self.species);
    Neighborhood n;
    forEachNear(self.position, t.neighborRadius, [&](int index) {
        const Animal& other = animals[static_cast<std::size_t>(index)];
        if (other.id == self.id) return;
        const glm::vec2 d = self.position - other.position;
        const float dist2 = glm::dot(d, d);
        if (dist2 > t.neighborRadius * t.neighborRadius || dist2 < 1e-6f) return;
        const float dist = std::sqrt(dist2);
        const float personalSpace = (t.radius + traits(other.species).radius) * 1.6f;
        if (dist < personalSpace) n.separation += (d / dist) * (1.0f - dist / personalSpace);
        if (other.species == self.species && other.state != AnimalState::Penned) {
            n.cohesionCenter += other.position;
            n.averageVelocity += other.velocity;
            ++n.sameSpecies;
        }
    });
    if (n.sameSpecies > 0) {
        n.cohesionCenter /= static_cast<float>(n.sameSpecies);
        n.averageVelocity /= static_cast<float>(n.sameSpecies);
    }
    return n;
}

void HerdSystem::update(std::vector<Animal>& animals, const Threats& threats, const Farm& farm, float dt, Random& rng,
                        EventQueue& events) {
    rebuildGrid(animals);
    for (Animal& a : animals) {
        a.vocalTimer -= dt;
        a.happyTimer = std::max(0.0f, a.happyTimer - dt);
        if (a.isFree()) {
            steerFree(a, animals, threats, farm, dt, rng, events);
        } else if (a.state == AnimalState::Penned) {
            steerPenned(a, animals, farm, dt, rng);
        }
    }
    separateOverlaps(animals);

    for (Animal& a : animals) {
        if (!a.isFree()) continue;
        const Pen& home = farm.penFor(a.species);
        if (home.contains(a.position, traits(a.species).radius * 0.5f)) {
            a.state = AnimalState::Penned;
            a.panic = 0.0f;
            a.happyTimer = 1.2f;
            a.stateTimer = rng.range(1.0f, 3.0f);
            events.push_back({GameEventType::AnimalPenned, a.position, a.species, traits(a.species).points});
        }
    }
}

void HerdSystem::steerFree(Animal& a, const std::vector<Animal>& animals, const Threats& threats, const Farm& farm,
                           float dt, Random& rng, EventQueue& events) {
    const SpeciesTraits& t = traits(a.species);

    // --- Threat assessment -------------------------------------------------------------
    a.panic = std::max(0.0f, a.panic - 0.45f * dt);
    const glm::vec2 fromDog = a.position - threats.dogPosition;
    const float dogDist = glm::length(fromDog);
    if (threats.barked && dogDist < dog_tuning::kBarkRadius) {
        const float strength = 1.0f - dogDist / dog_tuning::kBarkRadius;
        a.panic = std::min(1.0f, a.panic + 0.6f + 0.6f * strength);
        a.velocity += safeNormalize(fromDog) * (t.fleeSpeed * 0.5f * strength);
        events.push_back({GameEventType::AnimalSpooked, a.position, a.species});
    }

    float fearRadius = t.fearRadius * (1.0f + a.panic * 0.7f);
    if (threats.dogSneaking) fearRadius *= 0.55f;
    if (threats.dogSpeed > 7.0f) fearRadius *= 1.2f;
    float threat = dogDist < fearRadius ? 1.0f - dogDist / fearRadius : 0.0f;
    glm::vec2 fleeDir = safeNormalize(fromDog, a.wanderDir) * threat;

    if (threats.foxVisible && (a.species == Species::Chicken || a.species == Species::Sheep)) {
        const glm::vec2 fromFox = a.position - threats.foxPosition;
        const float foxDist = glm::length(fromFox);
        if (foxDist < kFoxFearRadius) {
            const float foxThreat = 1.0f - foxDist / kFoxFearRadius;
            fleeDir += safeNormalize(fromFox) * foxThreat;
            threat = std::max(threat, foxThreat);
        }
    }

    // --- Desired velocity ---------------------------------------------------------------
    a.stateTimer -= dt;
    glm::vec2 desired{0.0f};
    const float alarm = std::max(threat, a.panic * 0.8f);
    if (alarm > 0.05f) {
        if (a.state != AnimalState::Fleeing && a.vocalTimer < 0.0f && rng.chance(0.5f)) {
            events.push_back({GameEventType::AnimalVocal, a.position, a.species});
            a.vocalTimer = rng.range(3.0f, 7.0f);
        }
        a.state = AnimalState::Fleeing;
        glm::vec2 dir = safeNormalize(fleeDir, safeNormalize(a.velocity, a.wanderDir));
        if (t.jitter > 0.0f) {
            const float wobble = std::sin(a.stateTimer * 9.0f + static_cast<float>(a.id)) * t.jitter * 0.6f;
            const float c = std::cos(wobble), s = std::sin(wobble);
            dir = {dir.x * c - dir.y * s, dir.x * s + dir.y * c};
        }
        desired = dir * t.fleeSpeed * std::clamp(0.35f + alarm, 0.35f, 1.0f);
    } else {
        if (a.state == AnimalState::Fleeing || a.stateTimer <= 0.0f) {
            const bool graze = rng.chance(t.grazeChance);
            a.state = graze ? AnimalState::Grazing : AnimalState::Wandering;
            a.stateTimer = graze ? rng.range(2.0f, 6.0f) : rng.range(1.5f, 4.0f);
            if (!graze) a.wanderDir = safeNormalize(rng.inDisc());
        }
        if (a.state == AnimalState::Wandering) {
            const float turn = rng.range(-1.0f, 1.0f) * 1.5f * dt;
            const float c = std::cos(turn), s = std::sin(turn);
            a.wanderDir = {a.wanderDir.x * c - a.wanderDir.y * s, a.wanderDir.x * s + a.wanderDir.y * c};
            desired = a.wanderDir * t.walkSpeed;
        }
        if (a.vocalTimer < 0.0f) {
            a.vocalTimer = rng.range(8.0f, 20.0f);
            events.push_back({GameEventType::AnimalVocal, a.position, a.species});
        }
    }

    // --- Flocking ---------------------------------------------------------------------
    const Neighborhood n = gatherNeighbors(animals, a);
    glm::vec2 force = n.separation * t.separation * 4.0f;
    if (n.sameSpecies > 0) {
        const float herdInstinct = a.state == AnimalState::Fleeing ? 1.6f : 0.6f;
        force += safeNormalize(n.cohesionCenter - a.position, {0.0f, 0.0f}) * t.cohesion * herdInstinct;
        force += (n.averageVelocity - a.velocity) * t.alignment * 0.5f;
    }

    // --- Gentle assist: animals near their own gate tend to walk in --------------------
    const Pen& home = farm.penFor(a.species);
    const glm::vec2 toGate = home.gateCenter() - a.position;
    const float gateDist = glm::length(toGate);
    if (gateDist < kPenAssistRadius && glm::dot(-toGate, home.gateNormal()) > 0.0f) {
        force += safeNormalize(home.center - a.position) * 2.2f * (1.0f - gateDist / kPenAssistRadius);
    }

    force += farm.collision().avoidance(a.position, t.radius, 1.2f) * 4.0f;

    // --- Integrate ----------------------------------------------------------------------
    const glm::vec2 steering = (desired - a.velocity) * (a.state == AnimalState::Grazing ? 3.0f : t.acceleration * 0.6f);
    a.velocity += (steering + force * t.acceleration * 0.5f) * dt;
    a.velocity = clampLength(a.velocity, t.fleeSpeed);

    const glm::vec2 previous = a.position;
    a.position = farm.collision().resolve(a.position + a.velocity * dt, t.radius);
    a.velocity = (a.position - previous) / dt;

    const float speed = glm::length(a.velocity);
    if (speed > 0.15f) a.heading = approachAngle(a.heading, headingOf(a.velocity), kTurnRate * dt);
    a.gaitPhase += speed / t.strideLength * kTau * dt;
}

void HerdSystem::steerPenned(Animal& a, const std::vector<Animal>& animals, const Farm& farm, float dt, Random& rng) {
    const SpeciesTraits& t = traits(a.species);
    const Pen& pen = farm.penFor(a.species);
    const float margin = t.radius + 0.4f;

    a.stateTimer -= dt;
    if (a.stateTimer <= 0.0f) {
        a.stateTimer = rng.range(2.0f, 6.0f);
        a.wanderDir = rng.chance(0.6f) ? glm::vec2(0.0f) : safeNormalize(rng.inDisc());
    }
    glm::vec2 desired = a.wanderDir * t.walkSpeed * 0.6f;
    // Drift away from the gate so newcomers have room.
    desired += -pen.gateNormal() * 0.25f * (pen.contains(a.position, 2.5f) ? 0.0f : 1.0f);

    const Neighborhood n = gatherNeighbors(animals, a);
    const glm::vec2 force = n.separation * t.separation * 3.0f;
    a.velocity += ((desired - a.velocity) * 3.0f + force * 3.0f) * dt;
    a.velocity = clampLength(a.velocity, t.walkSpeed * 1.5f);

    const glm::vec2 previous = a.position;
    glm::vec2 p = farm.collision().resolve(a.position + a.velocity * dt, t.radius);
    p = pen.clampInside(p, margin);
    a.position = p;
    a.velocity = (p - previous) / dt;

    const float speed = glm::length(a.velocity);
    if (speed > 0.1f) a.heading = approachAngle(a.heading, headingOf(a.velocity), 4.0f * dt);
    a.gaitPhase += speed / t.strideLength * kTau * dt;
}

void HerdSystem::separateOverlaps(std::vector<Animal>& animals) const {
    for (Animal& a : animals) {
        if (!a.isActive() || a.state == AnimalState::Carried) continue;
        const float ra = traits(a.species).radius;
        forEachNear(a.position, ra + 1.0f, [&](int index) {
            Animal& b = animals[static_cast<std::size_t>(index)];
            if (b.id <= a.id || !b.isActive() || b.state == AnimalState::Carried) return;
            const glm::vec2 d = b.position - a.position;
            const float minDist = ra + traits(b.species).radius;
            const float dist2 = glm::dot(d, d);
            if (dist2 >= minDist * minDist) return;
            const float dist = std::sqrt(dist2);
            const glm::vec2 n = dist > 1e-5f ? d / dist : glm::vec2(1.0f, 0.0f);
            const glm::vec2 push = n * (minDist - dist) * 0.5f;
            a.position -= push;
            b.position += push;
        });
    }
}

}  // namespace hm
