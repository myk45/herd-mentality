#pragma once

#include <array>
#include <memory>
#include <vector>

#include <glm/glm.hpp>

#include "game/Animation.h"
#include "game/Farm.h"
#include "game/GameSession.h"
#include "gfx/Model.h"
#include "gfx/Renderer.h"

namespace hm {

/// Translates the farm and the live session into renderer submissions: static scenery
/// is uploaded once, creatures are posed and submitted every frame.
class WorldView {
public:
    WorldView(Renderer& renderer, ModelLibrary& models, const Farm& farm, float grassDensity);

    /// `lightLevel` 0..~3 scales lantern glow (matches Environment::emissive).
    void submit(const GameSession& session, float time, float storm, float lightLevel, bool nightMode);

private:
    struct CreatureAsset {
        const Model* model = nullptr;
        Rig rig;
    };

    void buildStaticScene();
    void addFences();
    void addProps();
    void addWater();
    void addPenSigns();

    void submitDog(const Dog& dog, float time);
    void submitAnimal(const Animal& animal, float time);
    void submitFox(const Fox& fox);
    void submitCreature(const CreatureAsset& asset, glm::vec2 position, float heading, float lift,
                        const PoseParams& params, float roll = 0.0f, float scale = 1.0f);

    Renderer& renderer_;
    ModelLibrary& models_;
    const Farm& farm_;
    std::array<CreatureAsset, kSpeciesCount> species_;
    CreatureAsset dog_;
    CreatureAsset fox_;
    CreatureAsset landmark_;
    float grassDensity_ = 1.0f;
    std::unique_ptr<Mesh> terrainMesh_;
    std::unique_ptr<Mesh> waterMesh_;
    std::vector<glm::mat4> pose_;
    std::vector<glm::vec3> signPositions_;
};

}  // namespace hm
