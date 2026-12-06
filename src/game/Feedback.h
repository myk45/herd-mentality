#pragma once

#include "audio/AudioEngine.h"
#include "core/Random.h"
#include "game/Events.h"
#include "game/Farm.h"
#include "game/GameSession.h"
#include "gfx/Camera.h"
#include "gfx/ParticleSystem.h"

namespace hm {

/// Turns simulation events and state into sound and particles (barks, hearts, rain...).
class Feedback {
public:
    Feedback(AudioEngine& audio, ParticleSystem& particles, const Farm& farm);

    void handle(const EventQueue& events, const GameSession& session);
    /// Ambient effects: rain, dust, loop volumes, listener placement.
    void update(float dt, const GameSession& session, const Camera& camera, bool inGame, bool nightMode);

private:
    void burst(const glm::vec3& at, int count, const glm::vec4& color, float speed, float size, float life,
               float gravity, float upward);
    void barkRing(glm::vec2 at);
    void hearts(glm::vec2 at);
    void spawnRain(float dt, float storm, const Camera& camera);
    void spawnDust(float dt, const GameSession& session);
    void spawnFireflies(float dt, const Camera& camera);
    void spawnFlames(float dt, const GameSession& session);
    glm::vec3 surface(glm::vec2 p, float lift = 0.0f) const { return farm_.terrain().surface(p, lift); }

    AudioEngine& audio_;
    ParticleSystem& particles_;
    const Farm& farm_;
    Random rng_{777};
    float rainAccumulator_ = 0.0f;
    float dustAccumulator_ = 0.0f;
    float fireflyAccumulator_ = 0.0f;
    float spookVoiceCooldown_ = 0.0f;
};

}  // namespace hm
