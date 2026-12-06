#include "game/WorldView.h"

#include <cmath>
#include <map>
#include <string>

#include <glm/gtc/matrix_transform.hpp>

#include "core/MathUtil.h"
#include "game/Dog.h"

namespace hm {
namespace {

glm::mat4 placement(const glm::vec3& position, float heading, float scale = 1.0f) {
    glm::mat4 m = glm::translate(glm::mat4(1.0f), position);
    m = glm::rotate(m, heading, glm::vec3(0.0f, 1.0f, 0.0f));
    return glm::scale(m, glm::vec3(scale));
}

std::uint32_t flagsFor(PropStyle style) {
    switch (style) {
        case PropStyle::Solid: return draw::kDefault;
        case PropStyle::Foliage: return draw::kFoliageWind;
        case PropStyle::Grass: return draw::kGrassWind | draw::kNoShadow;
    }
    return draw::kDefault;
}

}  // namespace

WorldView::WorldView(Renderer& renderer, ModelLibrary& models, const Farm& farm, float grassDensity)
    : renderer_(renderer), models_(models), farm_(farm), grassDensity_(grassDensity) {
    for (std::size_t i = 0; i < kSpeciesCount; ++i) {
        const auto s = static_cast<Species>(i);
        const Model& m = models_.get(s == Species::Cow ? farm_.theme().cow : traits(s).model);
        species_[i] = {&m, Rig::fromModel(m)};
    }
    const auto load = [&](const char* name) {
        const Model& m = models_.get(name);
        return CreatureAsset{&m, Rig::fromModel(m)};
    };
    dog_ = load("dog");
    fox_ = load("fox");
    landmark_ = load(farm_.theme().landmark);
    buildStaticScene();
}

void WorldView::buildStaticScene() {
    renderer_.clearStatic();
    terrainMesh_ = std::make_unique<Mesh>(farm_.terrain().buildMesh(1.5f));
    const InstanceData ground{glm::mat4(1.0f), glm::vec4(1.0f)};
    renderer_.addStatic(*terrainMesh_, std::span<const InstanceData>(&ground, 1));
    addFences();
    addProps();
    addWater();
    addPenSigns();
}

void WorldView::addFences() {
    const Model& fence = models_.get(farm_.theme().fence);
    const Terrain& terrain = farm_.terrain();
    std::vector<glm::mat4> worlds;
    for (const Segment& s : farm_.fences()) {
        const glm::vec2 d = s.b - s.a;
        const float length = glm::length(d);
        const int sections = std::max(1, static_cast<int>(std::round(length / 2.0f)));
        const float sectionLength = length / static_cast<float>(sections);
        const float angle = std::atan2(-d.y, d.x);  // model +X along the segment
        for (int i = 0; i < sections; ++i) {
            const glm::vec2 mid = s.a + d * ((static_cast<float>(i) + 0.5f) / static_cast<float>(sections));
            glm::mat4 m = glm::translate(glm::mat4(1.0f), terrain.surface(mid, -0.05f));
            m = glm::rotate(m, angle, glm::vec3(0, 1, 0));
            m = glm::scale(m, glm::vec3(sectionLength / 2.0f, 1.0f, 1.0f));
            worlds.push_back(m);
        }
    }
    renderer_.addStaticModel(fence, worlds);
}

void WorldView::addProps() {
    // Group by (model, style) so each group becomes one static instanced batch per part.
    struct Group {
        std::vector<glm::mat4> worlds;
        std::vector<glm::vec4> tints;
    };
    std::map<std::pair<std::string, PropStyle>, Group> groups;
    const Terrain& terrain = farm_.terrain();
    std::size_t grassIndex = 0;
    const auto keepEvery = static_cast<std::size_t>(std::max(1.0f, std::round(1.0f / std::max(grassDensity_, 0.05f))));
    for (const Prop& prop : farm_.props()) {
        if (prop.style == PropStyle::Grass && (grassIndex++ % keepEvery) != 0) continue;
        const float sink = prop.style == PropStyle::Foliage ? 0.15f * prop.scale : 0.02f;
        Group& g = groups[{prop.model, prop.style}];
        g.worlds.push_back(placement(terrain.surface(prop.position, -sink), prop.heading, prop.scale));
        g.tints.push_back(prop.tint);
    }
    std::vector<InstanceData> instances;
    for (const auto& [key, group] : groups) {
        const Model& model = models_.get(key.first);
        for (const ModelPart& part : model.parts()) {
            if (part.name == "blades") continue;  // animated separately
            instances.clear();
            for (std::size_t i = 0; i < group.worlds.size(); ++i) {
                instances.push_back({group.worlds[i] * part.bind, group.tints[i]});
            }
            renderer_.addStatic(part.mesh, instances, flagsFor(key.second));
        }
    }
}

void WorldView::addWater() {
    const Circle& pond = farm_.pond();
    constexpr int kSegments = 28;
    const float radius = pond.radius + 1.3f;
    std::vector<glm::vec3> positions{glm::vec3(0.0f)};
    std::vector<glm::vec3> colors{glm::vec3(0.06f, 0.2f, 0.25f)};
    std::vector<std::uint32_t> indices;
    for (int i = 0; i < kSegments; ++i) {
        const float a = kTau * static_cast<float>(i) / kSegments;
        positions.emplace_back(std::cos(a) * radius, 0.0f, std::sin(a) * radius);
        colors.emplace_back(0.08f, 0.26f, 0.3f);
    }
    for (int i = 0; i < kSegments; ++i) {
        // Counter-clockwise seen from above.
        indices.push_back(0);
        indices.push_back(static_cast<std::uint32_t>(1 + (i + 1) % kSegments));
        indices.push_back(static_cast<std::uint32_t>(1 + i));
    }
    waterMesh_ = std::make_unique<Mesh>(Mesh::flatShaded(positions, colors, indices));
    const InstanceData water{
        glm::translate(glm::mat4(1.0f), glm::vec3(pond.center.x, farm_.terrain().waterLevel(), pond.center.y)),
        glm::vec4(1.0f, 1.0f, 1.0f, 0.78f)};
    renderer_.addStatic(*waterMesh_, std::span<const InstanceData>(&water, 1), draw::kWater);
}

void WorldView::addPenSigns() {
    const Model& post = models_.get("post");
    std::vector<glm::mat4> worlds;
    signPositions_.clear();
    for (const Pen& pen : farm_.pens()) {
        const glm::vec2 n = pen.gateNormal();
        const glm::vec2 along{-n.y, n.x};
        const glm::vec2 p = pen.gateCenter() + along * (pen.gateWidth * 0.5f + 0.9f) + n * 0.8f;
        const glm::vec3 base = farm_.terrain().surface(p);
        worlds.push_back(placement(base, 0.0f));
        signPositions_.push_back(base + glm::vec3(0.0f, 1.66f, 0.0f));
    }
    renderer_.addStaticModel(post, worlds);
}

void WorldView::submitCreature(const CreatureAsset& asset, glm::vec2 position, float heading, float lift,
                               const PoseParams& params, float roll, float scale) {
    buildPose(asset.rig, asset.model->parts().size(), params, pose_);
    glm::mat4 world = placement(farm_.terrain().surface(position, lift), heading, scale);
    if (roll != 0.0f) world = glm::rotate(world, roll, glm::vec3(0.0f, 0.0f, 1.0f));
    renderer_.submitModel(*asset.model, world, pose_);
}

void WorldView::submitDog(const Dog& dog, float time) {
    const float speed = glm::length(dog.velocity);
    PoseParams p;
    p.gaitPhase = dog.gaitPhase;
    p.stride = std::min(1.0f, speed / dog_tuning::kWalkSpeed);
    const float barkLift = dog.barkTimer > 0.0f ? std::sin(dog.barkTimer / 0.35f * kPi) : 0.0f;
    p.headPitch = -0.45f * barkLift + (dog.sneaking ? 0.25f : 0.0f);
    p.tailAngle = std::sin(time * (speed > 0.5f ? 14.0f : 20.0f)) * 0.6f;
    p.tailLift = 0.3f;
    float bob = std::abs(std::sin(dog.gaitPhase)) * 0.07f * p.stride + barkLift * 0.05f;
    if (dog.airborne()) {
        // Tuck the legs forward/back like a leaping corgi and stretch the tail out.
        p.gaitPhase = kPi * 0.5f;
        p.stride = 1.1f;
        p.tailLift = 0.7f;
        p.headPitch = -0.25f;
        bob = dog.height;
    }
    submitCreature(dog_, dog.position, dog.heading, bob - (dog.sneaking ? 0.06f : 0.0f), p);
}

void WorldView::submitAnimal(const Animal& a, float time) {
    if (a.state == AnimalState::Lost) return;
    const SpeciesTraits& t = traits(a.species);
    const CreatureAsset& asset = species_[static_cast<std::size_t>(a.species)];
    const float speed = glm::length(a.velocity);
    const float phaseOffset = static_cast<float>(a.id) * 1.7f;

    PoseParams p;
    p.gaitPhase = a.gaitPhase;
    p.stride = std::min(1.0f, speed / (t.walkSpeed * 2.5f)) + (speed > 0.05f ? 0.25f : 0.0f);
    p.tailAngle = std::sin(time * 3.0f + phaseOffset) * 0.25f;
    float lift = std::abs(std::sin(a.gaitPhase)) * 0.05f * std::min(1.0f, speed / t.walkSpeed);
    float roll = 0.0f;

    switch (a.state) {
        case AnimalState::Grazing:
            p.headPitch = a.species == Species::Chicken
                              ? 0.5f + 0.5f * std::max(0.0f, std::sin(time * 7.0f + phaseOffset))
                              : 0.55f + 0.08f * std::sin(time * 2.0f + phaseOffset);
            break;
        case AnimalState::Fleeing:
            p.headPitch = -0.15f;
            p.tailLift = 0.4f;
            if (a.species == Species::Chicken) lift += std::abs(std::sin(time * 18.0f + phaseOffset)) * 0.12f;
            break;
        case AnimalState::Penned:
            if (a.happyTimer > 0.0f) {
                lift += std::abs(std::sin(a.happyTimer * 9.0f)) * 0.35f * (a.happyTimer / 1.2f);
                p.tailAngle = std::sin(time * 18.0f) * 0.6f;
            }
            p.headPitch = speed < 0.1f ? 0.4f : 0.0f;
            break;
        case AnimalState::Carried:
            lift = 0.3f;
            roll = 1.2f;
            p.stride = 1.0f;
            p.gaitPhase = time * 25.0f;
            break;
        default: p.headYaw = std::sin(time * 0.7f + phaseOffset) * 0.3f; break;
    }
    submitCreature(asset, a.position, a.heading, lift, p, roll);
}

void WorldView::submitFox(const Fox& fox) {
    if (!fox.visible()) return;
    const float speed = glm::length(fox.velocity);
    PoseParams p;
    p.gaitPhase = fox.gaitPhase;
    p.stride = std::min(1.0f, speed / 5.0f);
    p.tailLift = fox.state == FoxState::Fleeing ? -0.2f : 0.15f;
    p.headPitch = fox.state == FoxState::Stalking ? 0.15f : -0.1f;
    const float bob = std::abs(std::sin(fox.gaitPhase)) * 0.08f * p.stride;
    submitCreature(fox_, fox.position, fox.heading, bob, p);
}

void WorldView::submit(const GameSession& session, float time, float storm, float lightLevel, bool nightMode) {
    submitDog(session.dog(), time);
    for (const Animal& a : session.animals()) submitAnimal(a, time);
    submitFox(session.fox());

    // The landmark's moving part (windmill sails, well pulley) spins faster in the storm.
    if (landmark_.rig.blades >= 0) {
        const glm::vec2 wm = farm_.windmillPosition();
        PoseParams sails;
        sails.bladeAngle = time * farm_.theme().landmarkSpin * (1.0f + 4.0f * storm);
        buildPose(landmark_.rig, landmark_.model->parts().size(), sails, pose_);
        const glm::mat4 world = placement(farm_.terrain().surface(wm, -0.1f), 0.0f);
        const auto bladeIndex = static_cast<std::size_t>(landmark_.rig.blades);
        const ModelPart& blades = landmark_.model->parts()[bladeIndex];
        renderer_.submit(blades.mesh, world * blades.bind * pose_[bladeIndex]);
    }

    // Lantern flames become point lights once they glow; they flicker gently.
    if (lightLevel > 0.05f) {
        const float strength = lightLevel / 3.0f;
        int i = 0;
        for (const glm::vec3& p : farm_.lanternLights()) {
            const float flicker = 0.9f + 0.1f * std::sin(time * 9.0f + static_cast<float>(i) * 1.7f) *
                                             std::sin(time * 5.3f + static_cast<float>(i));
            renderer_.addLight({p, 9.0f, farm_.theme().lanternColor * strength * flicker});
            ++i;
        }
    }
    // Dragon breath lights up everything in front of the dog.
    if (session.dog().breathingFire()) {
        const Dog& dog = session.dog();
        const glm::vec2 ahead = dog.position + forwardOf(dog.heading) * 3.0f;
        const float flicker = 0.85f + 0.15f * std::sin(time * 40.0f);
        renderer_.addLight({farm_.terrain().surface(ahead, 1.0f + dog.height), 10.0f,
                            glm::vec3(4.0f, 1.8f, 0.5f) * flicker});
    }
    // At night Biscuit's collar lamp lights the way.
    if (nightMode) {
        const Dog& dog = session.dog();
        renderer_.addLight({farm_.terrain().surface(dog.position, 1.3f + dog.height), 8.0f,
                            glm::vec3(1.0f, 0.85f, 0.6f) * 1.1f});
        const Fox& fox = session.fox();
        if (fox.visible()) {  // the fox's eyes glint
            renderer_.addLight({farm_.terrain().surface(fox.position, 0.8f), 2.5f, glm::vec3(1.2f, 0.9f, 0.3f)});
        }
    }

    // Miniature animals spinning above each pen's sign post.
    for (std::size_t i = 0; i < signPositions_.size() && i < kSpeciesCount; ++i) {
        const CreatureAsset& asset = species_[i];
        const float scale = traits(static_cast<Species>(i)).signScale * 0.55f;
        const float bob = std::sin(time * 2.0f + static_cast<float>(i)) * 0.06f;
        const glm::mat4 m = placement(signPositions_[i] + glm::vec3(0.0f, bob, 0.0f), time * 0.8f, scale);
        renderer_.submitModel(*asset.model, m);
    }
}

}  // namespace hm
