#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "core/Random.h"
#include "game/Animal.h"
#include "game/Dog.h"
#include "game/Events.h"
#include "game/Farm.h"
#include "game/Fox.h"
#include "game/Herd.h"

namespace hm {

/// Difficulty for one day.
struct DayConfig {
    int day = 1;
    std::array<int, kSpeciesCount> counts{};
    float duration = 150.0f;       // seconds until the storm fully hits
    float stormDuration = 28.0f;   // final stretch with rain and thunder
    float foxFirstAppearance = 40.0f;
    float foxInterval = 30.0f;
    float quota = 0.6f;            // fraction of animals that must be home

    static DayConfig forDay(int day);
};

struct DayResult {
    int day = 1;
    std::array<int, kSpeciesCount> penned{};
    std::array<int, kSpeciesCount> total{};
    int lost = 0;
    int animalPoints = 0;
    int timeBonus = 0;
    int perfectBonus = 0;
    bool passed = false;
    bool perfect = false;
};

enum class SessionPhase { Playing, DayOver };

/// The rules of a run: days, spawning, the clock, scoring and win/lose.
class GameSession {
public:
    GameSession(const Farm& farm, std::uint64_t seed);

    void startDay(int day);
    /// Jumps the day clock forward (benchmarks, screenshots).
    void fastForward(float progress) { elapsed_ = std::max(elapsed_, progress * config_.duration); }
    void update(float dt, const DogIntent& intent, EventQueue& events);

    SessionPhase phase() const { return phase_; }
    const DayConfig& config() const { return config_; }
    const DayResult& result() const { return result_; }

    const Dog& dog() const { return dog_; }
    const std::vector<Animal>& animals() const { return animals_; }
    const Fox& fox() const { return fox_; }

    float elapsed() const { return elapsed_; }
    float remaining() const { return std::max(0.0f, config_.duration - elapsed_); }
    float progress() const { return std::min(1.0f, elapsed_ / config_.duration); }
    float storm() const;
    float flash() const { return flash_; }

    int score() const { return score_; }
    int combo() const { return combo_; }
    int pennedCount(Species s) const;
    int totalCount(Species s) const;
    int savedCount() const;
    int animalCount() const { return static_cast<int>(animals_.size()); }
    int requiredCount() const;

private:
    void spawnAnimals();
    void scoreEvents(EventQueue& events, std::size_t firstNew, float dt);
    void updateWeather(float dt, EventQueue& events);
    /// Dragon breath: burns free animals in the cone in front of the dog.
    void applyFire(EventQueue& events);
    void finishDay(bool allHome, EventQueue& events);

    const Farm& farm_;
    Random rng_;
    HerdSystem herd_;
    FoxBrain foxBrain_;

    DayConfig config_;
    DayResult result_;
    SessionPhase phase_ = SessionPhase::Playing;
    Dog dog_;
    Fox fox_;
    std::vector<Animal> animals_;

    float elapsed_ = 0.0f;
    float flash_ = 0.0f;
    float lightningTimer_ = 0.0f;
    int score_ = 0;
    int dayPoints_ = 0;
    int combo_ = 0;
    float comboTimer_ = 0.0f;
};

}  // namespace hm
