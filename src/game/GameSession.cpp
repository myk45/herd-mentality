#include "game/GameSession.h"

#include <algorithm>
#include <cmath>

#include "core/MathUtil.h"

namespace hm {
namespace {
constexpr float kComboWindow = 4.0f;
constexpr int kMaxCombo = 5;
constexpr int kTimeBonusPerSecond = 10;
constexpr int kPerfectBonus = 500;
}  // namespace

DayConfig DayConfig::forDay(int day) {
    DayConfig c;
    c.day = day;
    const int d = day - 1;
    c.counts[static_cast<std::size_t>(Species::Sheep)] = 8 + 2 * d;
    c.counts[static_cast<std::size_t>(Species::Pig)] = 3 + d;
    c.counts[static_cast<std::size_t>(Species::Cow)] = 2 + d / 2 + (d > 0 ? 1 : 0);
    c.counts[static_cast<std::size_t>(Species::Chicken)] = 5 + d;
    c.duration = std::min(140.0f + 20.0f * static_cast<float>(d), 240.0f);
    c.stormDuration = 28.0f;
    c.foxFirstAppearance = c.duration * (d == 0 ? 0.35f : 0.2f);
    c.foxInterval = std::max(14.0f, 30.0f - 3.0f * static_cast<float>(d));
    c.quota = std::min(0.6f + 0.04f * static_cast<float>(d), 0.8f);
    return c;
}

GameSession::GameSession(const Farm& farm, std::uint64_t seed) : farm_(farm), rng_(seed) {}

void GameSession::startDay(int day) {
    config_ = DayConfig::forDay(day);
    result_ = DayResult{};
    result_.day = day;
    phase_ = SessionPhase::Playing;
    elapsed_ = 0.0f;
    flash_ = 0.0f;
    lightningTimer_ = 0.0f;
    dayPoints_ = 0;
    combo_ = 0;
    comboTimer_ = 0.0f;

    dog_ = Dog{};
    dog_.position = farm_.dogStart();
    dog_.heading = kPi;  // facing north, toward the pens
    foxBrain_.reset(fox_, config_.foxFirstAppearance);
    spawnAnimals();
}

void GameSession::spawnAnimals() {
    animals_.clear();
    const auto spawnGroup = [&](Species s, glm::vec2 center, float spread) {
        const int count = config_.counts[static_cast<std::size_t>(s)];
        for (int i = 0; i < count; ++i) {
            Animal a;
            a.id = static_cast<int>(animals_.size());
            a.species = s;
            a.position = farm_.randomOpenPoint(rng_, center, spread, traits(s).radius + 0.3f);
            a.heading = rng_.range(0.0f, kTau);
            a.wanderDir = forwardOf(a.heading);
            a.stateTimer = rng_.range(0.0f, 3.0f);
            a.vocalTimer = rng_.range(2.0f, 15.0f);
            a.gaitPhase = rng_.range(0.0f, kTau);
            animals_.push_back(a);
        }
    };
    spawnGroup(Species::Sheep, {rng_.range(-24.0f, -8.0f), rng_.range(10.0f, 28.0f)}, 6.0f);
    spawnGroup(Species::Cow, {rng_.range(14.0f, 30.0f), rng_.range(18.0f, 32.0f)}, 6.0f);
    spawnGroup(Species::Pig, {0.0f, 12.0f}, 24.0f);
    spawnGroup(Species::Chicken, {rng_.range(8.0f, 18.0f), rng_.range(-4.0f, 4.0f)}, 7.0f);
}

float GameSession::storm() const {
    const float stormStart = config_.duration - config_.stormDuration;
    return smoothstep01((elapsed_ - stormStart) / config_.stormDuration);
}

void GameSession::update(float dt, const DogIntent& intent, EventQueue& events) {
    flash_ *= std::exp(-7.0f * dt);
    if (phase_ != SessionPhase::Playing) return;

    elapsed_ += dt;
    const std::size_t firstNew = events.size();

    const bool firedBefore = dog_.breathingFire();
    const bool barked = updateDog(dog_, intent, farm_.collision(), dt, events);
    const bool fireStarted = dog_.breathingFire() && !firedBefore;
    if (dog_.breathingFire()) applyFire(events);
    Threats threats;
    threats.dogPosition = dog_.position;
    threats.dogSpeed = glm::length(dog_.velocity);
    threats.dogSneaking = dog_.sneaking;
    threats.barked = barked || fireStarted;  // a roar of flame spooks everything
    threats.foxVisible = fox_.visible();
    threats.foxPosition = fox_.position;
    herd_.update(animals_, threats, farm_, dt, rng_, events);
    foxBrain_.update(fox_, animals_, dog_, barked || fireStarted, farm_, dt, config_.foxInterval, rng_, events);

    scoreEvents(events, firstNew, dt);
    updateWeather(dt, events);

    const bool allSettled = std::none_of(animals_.begin(), animals_.end(), [](const Animal& a) {
        return a.isFree() || a.state == AnimalState::Carried;
    });
    if (allSettled) {
        finishDay(true, events);
    } else if (elapsed_ >= config_.duration) {
        finishDay(false, events);
    }
}

void GameSession::scoreEvents(EventQueue& events, std::size_t firstNew, float dt) {
    comboTimer_ = std::max(0.0f, comboTimer_ - dt);
    for (std::size_t i = firstNew; i < events.size(); ++i) {
        GameEvent& e = events[i];
        if (e.type != GameEventType::AnimalPenned) continue;
        combo_ = comboTimer_ > 0.0f ? std::min(combo_ + 1, kMaxCombo) : 1;
        comboTimer_ = kComboWindow;
        e.value *= combo_;  // report the awarded amount to the HUD
        dayPoints_ += e.value;
        score_ += e.value;
    }
    if (comboTimer_ <= 0.0f) combo_ = 0;
}

void GameSession::applyFire(EventQueue& events) {
    using namespace dog_tuning;
    const glm::vec2 forward = forwardOf(dog_.heading);
    const float minCos = std::cos(kFireHalfAngle);
    for (Animal& a : animals_) {
        if (!a.isFree()) continue;  // penned animals are safe at home
        const glm::vec2 d = a.position - dog_.position;
        const float dist = glm::length(d);
        if (dist > kFireRange + traits(a.species).radius || dist < 1e-3f) continue;
        if (glm::dot(d / dist, forward) < minCos && dist > 1.0f) continue;
        a.state = AnimalState::Lost;
        a.velocity = glm::vec2(0.0f);
        events.push_back({GameEventType::AnimalBurned, a.position, a.species});
    }
}

void GameSession::updateWeather(float dt, EventQueue& events) {
    const float s = storm();
    if (s < 0.35f) return;
    lightningTimer_ -= dt;
    if (lightningTimer_ <= 0.0f) {
        flash_ = 1.0f;
        lightningTimer_ = rng_.range(2.5f, 6.0f) * (1.4f - s);
        events.push_back({GameEventType::Thunder, dog_.position});
    }
}

void GameSession::finishDay(bool allHome, EventQueue& events) {
    phase_ = SessionPhase::DayOver;
    for (const Animal& a : animals_) {
        const auto s = static_cast<std::size_t>(a.species);
        result_.total[s]++;
        if (a.state == AnimalState::Penned) result_.penned[s]++;
        if (a.state == AnimalState::Lost) result_.lost++;
    }
    result_.animalPoints = dayPoints_;
    result_.passed = savedCount() >= requiredCount();
    result_.perfect = savedCount() == animalCount();
    if (allHome) result_.timeBonus = static_cast<int>(remaining()) * kTimeBonusPerSecond;
    if (result_.perfect) result_.perfectBonus = kPerfectBonus;
    score_ += result_.timeBonus + result_.perfectBonus;
    if (allHome) events.push_back({GameEventType::AllPenned, dog_.position});
    events.push_back({GameEventType::DayEnded, dog_.position, Species::Sheep, result_.passed ? 1 : 0});
}

int GameSession::pennedCount(Species s) const {
    return static_cast<int>(std::count_if(animals_.begin(), animals_.end(), [s](const Animal& a) {
        return a.species == s && a.state == AnimalState::Penned;
    }));
}

int GameSession::totalCount(Species s) const {
    return static_cast<int>(
        std::count_if(animals_.begin(), animals_.end(), [s](const Animal& a) { return a.species == s; }));
}

int GameSession::savedCount() const {
    return static_cast<int>(std::count_if(animals_.begin(), animals_.end(),
                                          [](const Animal& a) { return a.state == AnimalState::Penned; }));
}

int GameSession::requiredCount() const {
    return static_cast<int>(std::ceil(config_.quota * static_cast<float>(animalCount())));
}

}  // namespace hm
