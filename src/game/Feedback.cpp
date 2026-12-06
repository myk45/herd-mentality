#include "game/Feedback.h"

#include <algorithm>
#include <cmath>

#include "core/MathUtil.h"
#include "game/Dog.h"

namespace hm {

Feedback::Feedback(AudioEngine& audio, ParticleSystem& particles, const Farm& farm)
    : audio_(audio), particles_(particles), farm_(farm) {}

void Feedback::burst(const glm::vec3& at, int count, const glm::vec4& color, float speed, float size, float life,
                     float gravity, float upward) {
    for (int i = 0; i < count; ++i) {
        Particle p;
        const glm::vec2 d = rng_.inDisc();
        p.position = at;
        p.velocity = glm::vec3(d.x * speed, upward * rng_.range(0.5f, 1.0f), d.y * speed);
        p.color = color;
        p.size = size * rng_.range(0.7f, 1.3f);
        p.life = p.maxLife = life * rng_.range(0.7f, 1.2f);
        p.gravity = gravity;
        p.drag = 1.5f;
        p.shrink = true;
        particles_.emit(p);
    }
}

void Feedback::barkRing(glm::vec2 at) {
    constexpr int kCount = 40;
    for (int i = 0; i < kCount; ++i) {
        const float a = kTau * static_cast<float>(i) / kCount;
        Particle p;
        p.position = surface(at, 0.35f);
        p.velocity = glm::vec3(std::cos(a), 0.0f, std::sin(a)) * 13.0f;
        p.color = {1.0f, 0.95f, 0.8f, 0.55f};
        p.size = 0.18f;
        p.life = p.maxLife = 0.55f;
        p.drag = 2.5f;
        particles_.emit(p);
    }
}

void Feedback::hearts(glm::vec2 at) {
    for (int i = 0; i < 10; ++i) {
        Particle p;
        const glm::vec2 d = rng_.inDisc() * 0.5f;
        p.position = surface(at + d, 1.0f);
        p.velocity = glm::vec3(d.x, rng_.range(1.5f, 3.0f), d.y);
        p.color = i % 3 == 0 ? glm::vec4(1.0f, 0.85f, 0.3f, 1.0f) : glm::vec4(1.0f, 0.4f, 0.55f, 1.0f);
        p.size = rng_.range(0.1f, 0.18f);
        p.life = p.maxLife = rng_.range(0.9f, 1.4f);
        p.drag = 0.8f;
        particles_.emit(p);
    }
}

void Feedback::handle(const EventQueue& events, const GameSession& session) {
    for (const GameEvent& e : events) {
        switch (e.type) {
            case GameEventType::Bark:
                audio_.playAt(Sfx::Bark, surface(e.position), 1.0f, 0.06f);
                barkRing(e.position);
                break;
            case GameEventType::DogFire: audio_.playAt(Sfx::Fire, surface(e.position), 1.0f, 0.05f); break;
            case GameEventType::AnimalBurned: {
                const glm::vec3 p = surface(e.position, 0.5f);
                audio_.playAt(Sfx::Sizzle, p, 0.9f, 0.1f);
                audio_.playAt(traits(e.species).voice, p, 0.7f, 0.25f);
                burst(p, 22, {0.18f, 0.16f, 0.15f, 0.8f}, 2.5f, 0.35f, 1.6f, -0.5f, 0.6f);  // smoke
                for (int i = 0; i < 18; ++i) {                                                  // embers
                    Particle ember;
                    ember.position = p;
                    ember.velocity = glm::vec3(rng_.range(-3.0f, 3.0f), rng_.range(2.0f, 6.0f), rng_.range(-3.0f, 3.0f));
                    ember.color = {1.0f, 0.55f, 0.15f, 1.0f};
                    ember.size = 0.07f;
                    ember.life = ember.maxLife = rng_.range(0.6f, 1.3f);
                    ember.gravity = 6.0f;
                    ember.glow = 12.0f;
                    ember.shrink = true;
                    particles_.emit(ember);
                }
                break;
            }
            case GameEventType::DogJumped: audio_.playAt(Sfx::Jump, surface(e.position), 0.6f, 0.05f); break;
            case GameEventType::DogLanded:
                audio_.playAt(Sfx::Land, surface(e.position), 0.7f, 0.1f);
                burst(surface(e.position, 0.05f), 8, {0.72f, 0.62f, 0.46f, 0.45f}, 2.2f, 0.16f, 0.6f, 0.0f, 0.6f);
                break;
            case GameEventType::AnimalPenned:
                audio_.play(Sfx::Chime, 0.5f, 1.0f + 0.06f * static_cast<float>(session.combo() - 1));
                audio_.playAt(traits(e.species).voice, surface(e.position), 0.7f);
                hearts(e.position);
                break;
            case GameEventType::AnimalVocal:
                audio_.playAt(traits(e.species).voice, surface(e.position), 0.55f);
                break;
            case GameEventType::AnimalSpooked:
                if (e.species == Species::Chicken) {
                    burst(surface(e.position, 0.3f), 4, {1.0f, 1.0f, 0.97f, 1.0f}, 1.5f, 0.06f, 1.2f, 2.0f, 2.0f);
                }
                if (spookVoiceCooldown_ <= 0.0f) {
                    audio_.playAt(traits(e.species).voice, surface(e.position), 0.6f, 0.12f);
                    spookVoiceCooldown_ = 0.25f;
                }
                break;
            case GameEventType::FoxAppeared: audio_.playAt(Sfx::FoxYip, surface(e.position), 1.6f); break;
            case GameEventType::FoxGrabbed:
                audio_.playAt(Sfx::Squawk, surface(e.position), 1.2f);
                burst(surface(e.position, 0.4f), 14, {1.0f, 1.0f, 0.97f, 1.0f}, 2.5f, 0.07f, 1.5f, 1.5f, 2.5f);
                break;
            case GameEventType::FoxScared:
                audio_.playAt(Sfx::FoxYip, surface(e.position), 1.2f, 0.0f);
                burst(surface(e.position, 0.2f), 10, {0.6f, 0.5f, 0.35f, 0.7f}, 2.0f, 0.15f, 0.8f, 0.0f, 0.5f);
                break;
            case GameEventType::FoxEscaped:
            case GameEventType::AnimalLost: break;
            case GameEventType::Thunder: audio_.play(Sfx::Thunder, 0.9f, rng_.range(0.85f, 1.1f)); break;
            case GameEventType::DayStarted: audio_.play(Sfx::DayStart, 0.6f); break;
            case GameEventType::AllPenned: break;
            case GameEventType::DayEnded: audio_.play(e.value ? Sfx::DayWin : Sfx::DayLose, 0.7f); break;
        }
    }
}

void Feedback::spawnRain(float dt, float storm, const Camera& camera) {
    if (storm <= 0.02f) return;
    rainAccumulator_ += dt * storm * 2600.0f;
    const glm::vec3 center = camera.position() + camera.forward() * 8.0f;
    const glm::vec3 wind{3.5f, 0.0f, 1.5f};
    while (rainAccumulator_ >= 1.0f) {
        rainAccumulator_ -= 1.0f;
        const glm::vec2 d = rng_.inDisc() * 26.0f;
        const glm::vec2 xz{center.x + d.x, center.z + d.y};
        const glm::vec2 fromCamera = xz - glm::vec2(camera.position().x, camera.position().z);
        if (glm::dot(fromCamera, fromCamera) < 25.0f) continue;  // streaks right at the lens look huge
        Particle p;
        p.position = glm::vec3(xz.x, camera.position().y + rng_.range(6.0f, 14.0f), xz.y) - wind * 0.4f;
        p.velocity = glm::vec3(wind.x, -24.0f, wind.z);
        p.color = {0.75f, 0.8f, 0.92f, 0.35f};
        p.size = 0.025f;
        p.stretch = 12.0f;
        p.life = p.maxLife = 1.5f;
        p.fade = false;
        p.groundY = farm_.terrain().height(xz);
        particles_.emit(p);
    }
}

void Feedback::spawnDust(float dt, const GameSession& session) {
    dustAccumulator_ += dt * 30.0f;
    if (dustAccumulator_ < 1.0f) return;
    dustAccumulator_ = 0.0f;
    const auto puff = [&](glm::vec2 at, float size) {
        Particle p;
        const glm::vec2 j = rng_.inDisc() * 0.2f;
        p.position = surface(at + j, 0.08f);
        p.velocity = glm::vec3(j.x, rng_.range(0.3f, 0.8f), j.y);
        p.color = {0.7f, 0.6f, 0.45f, 0.35f};
        p.size = size;
        p.life = p.maxLife = 0.7f;
        p.drag = 1.0f;
        particles_.emit(p);
    };
    const Dog& dog = session.dog();
    if (glm::length(dog.velocity) > dog_tuning::kWalkSpeed + 0.5f) puff(dog.position, 0.22f);
    for (const Animal& a : session.animals()) {
        if (a.state == AnimalState::Fleeing && glm::length(a.velocity) > traits(a.species).fleeSpeed * 0.7f &&
            rng_.chance(0.25f)) {
            puff(a.position, traits(a.species).radius * 0.5f);
        }
    }
}

void Feedback::spawnFireflies(float dt, const Camera& camera) {
    fireflyAccumulator_ += dt * 14.0f;
    while (fireflyAccumulator_ >= 1.0f) {
        fireflyAccumulator_ -= 1.0f;
        const glm::vec2 d = rng_.inDisc() * 28.0f;
        const glm::vec2 xz{camera.position().x + d.x, camera.position().z + d.y};
        Particle p;
        p.position = surface(xz, rng_.range(0.3f, 2.2f));
        p.velocity = glm::vec3(rng_.range(-0.4f, 0.4f), rng_.range(-0.1f, 0.2f), rng_.range(-0.4f, 0.4f));
        p.color = {0.85f, 1.0f, 0.35f, 1.0f};
        p.size = 0.05f;
        p.life = p.maxLife = rng_.range(3.0f, 6.0f);
        p.glow = 9.0f;
        p.flicker = rng_.range(2.0f, 4.0f);
        particles_.emit(p);
    }
}

void Feedback::spawnFlames(float dt, const GameSession& session) {
    const Dog& dog = session.dog();
    if (!dog.breathingFire()) return;
    const glm::vec2 forward = forwardOf(dog.heading);
    const glm::vec3 dir3{forward.x, 0.0f, forward.y};
    const glm::vec3 mouth = surface(dog.position + forward * 0.75f, 0.5f + dog.height);
    const int count = static_cast<int>(dt * 420.0f) + 1;
    for (int i = 0; i < count; ++i) {
        Particle flame;
        const float spread = rng_.range(-dog_tuning::kFireHalfAngle, dog_tuning::kFireHalfAngle) * 0.8f;
        const glm::vec2 d = forwardOf(dog.heading + spread);
        const float speed = rng_.range(9.0f, 13.0f);
        flame.position = mouth + dir3 * rng_.range(0.0f, 0.3f);
        flame.velocity = glm::vec3(d.x, rng_.range(0.05f, 0.25f), d.y) * speed + glm::vec3(dog.velocity.x, 0.0f, dog.velocity.y);
        const float heat = rng_.range(0.0f, 1.0f);
        flame.color = glm::mix(glm::vec4(0.95f, 0.18f, 0.03f, 0.85f), glm::vec4(1.0f, 0.62f, 0.15f, 1.0f), heat);
        flame.size = rng_.range(0.18f, 0.32f);
        flame.life = flame.maxLife = dog_tuning::kFireRange / speed * rng_.range(0.75f, 1.0f);
        flame.gravity = -2.0f;  // hot air rises
        flame.glow = 2.5f + 4.0f * heat;
        flame.drag = 0.6f;
        particles_.emit(flame);
    }
}

void Feedback::update(float dt, const GameSession& session, const Camera& camera, bool inGame, bool nightMode) {
    spookVoiceCooldown_ = std::max(0.0f, spookVoiceCooldown_ - dt);
    audio_.setListener(camera.position(), camera.right());
    const float storm = session.storm();
    const float calm = 1.0f - storm;
    audio_.setLoopVolume(Loop::Music, (inGame ? 0.32f : 0.45f) * (nightMode ? 0.75f : 1.0f) * (1.0f - 0.75f * storm));
    audio_.setLoopVolume(Loop::Wind, 0.12f + 0.45f * storm);
    audio_.setLoopVolume(Loop::Rain, storm * 0.7f);
    audio_.setLoopVolume(Loop::Crickets, nightMode ? 0.35f * calm : 0.0f);
    audio_.setLoopVolume(Loop::Birds, nightMode ? 0.0f : 0.22f * calm * (1.0f - session.progress() * 0.6f));
    spawnRain(dt, storm, camera);
    spawnDust(dt, session);
    spawnFlames(dt, session);
    if (nightMode && storm < 0.5f) spawnFireflies(dt, camera);
}

}  // namespace hm
