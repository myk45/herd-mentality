#include "game/Hud.h"

#include <algorithm>
#include <cmath>
#include <format>

#include "core/MathUtil.h"
#include "game/Dog.h"

namespace hm {
namespace {

const glm::vec4 kWhite{1.0f, 1.0f, 1.0f, 1.0f};
const glm::vec4 kGold{1.0f, 0.84f, 0.3f, 1.0f};
const glm::vec4 kRed{1.0f, 0.35f, 0.3f, 1.0f};
const glm::vec4 kGreen{0.5f, 0.95f, 0.45f, 1.0f};
const glm::vec4 kPanel{0.08f, 0.07f, 0.06f, 0.55f};
const glm::vec4 kFoxColor{1.0f, 0.5f, 0.15f, 1.0f};

void frame(UiRenderer& ui, glm::vec2 pos, glm::vec2 size, const glm::vec4& fill) {
    ui.rect(pos, size, fill);
    const glm::vec4 edge{1.0f, 1.0f, 1.0f, 0.12f};
    ui.rect(pos, {size.x, 2.0f}, edge);
    ui.rect(pos + glm::vec2(0.0f, size.y - 2.0f), {size.x, 2.0f}, edge);
}

void bar(UiRenderer& ui, glm::vec2 pos, glm::vec2 size, float fraction, const glm::vec4& color) {
    ui.rect(pos - glm::vec2(2.0f), size + glm::vec2(4.0f), {0.0f, 0.0f, 0.0f, 0.5f});
    ui.rect(pos, {size.x * std::clamp(fraction, 0.0f, 1.0f), size.y}, color);
}

std::string clockText(float seconds) {
    const int s = static_cast<int>(std::ceil(seconds));
    return std::format("{}:{:02}", s / 60, s % 60);
}

}  // namespace

std::optional<glm::vec2> Hud::project(const Camera& camera, const glm::vec3& world, glm::vec2 screen) {
    const glm::vec4 clip = camera.viewProjection() * glm::vec4(world, 1.0f);
    if (clip.w <= 0.1f) return std::nullopt;
    const glm::vec3 ndc = glm::vec3(clip) / clip.w;
    return glm::vec2((ndc.x * 0.5f + 0.5f) * screen.x, (0.5f - ndc.y * 0.5f) * screen.y);
}

void Hud::banner(std::string title, std::string subtitle, const glm::vec4& color, float seconds) {
    if (banners_.size() > 3) banners_.pop_front();
    banners_.push_back({std::move(title), std::move(subtitle), color, seconds, seconds});
}

void Hud::clearTransient() {
    banners_.clear();
    popups_.clear();
}

void Hud::onEvents(const EventQueue& events, const GameSession& session, const Farm& farm) {
    for (const GameEvent& e : events) {
        switch (e.type) {
            case GameEventType::AnimalPenned: {
                const int combo = session.combo();
                std::string text = std::format("+{}", e.value);
                if (combo > 1) text += std::format(" x{}", combo);
                const glm::vec3 world = farm.terrain().surface(e.position, 2.2f);
                popups_.push_back({text, world, combo > 1 ? kGold : kWhite, 1.6f});
                const Species s = e.species;
                if (session.pennedCount(s) == session.totalCount(s)) {
                    banner(std::format("ALL {} HOME!", traits(s).name), "", traits(s).uiColor, 2.2f);
                }
                break;
            }
            case GameEventType::FoxAppeared:
                banner("A FOX!", "Bark or chase it away from the chickens", kFoxColor, 3.0f);
                break;
            case GameEventType::FoxGrabbed: banner("THE FOX GRABBED A CHICKEN!", "Catch it!", kRed, 2.5f); break;
            case GameEventType::FoxScared: banner("FOX SCARED OFF", "", kGreen, 1.6f); break;
            case GameEventType::AnimalLost: banner("A CHICKEN WAS LOST...", "", kRed, 2.5f); break;
            case GameEventType::DayStarted:
                banner(std::format("DAY {}", session.config().day),
                       std::format("Pen {} of {} animals before the storm!", session.requiredCount(),
                                   session.animalCount()),
                       kGold, 3.5f);
                break;
            default: break;
        }
    }
}

void Hud::update(float dt) {
    for (Banner& b : banners_) b.timer -= dt;
    while (!banners_.empty() && banners_.front().timer <= 0.0f) banners_.pop_front();
    for (Popup& p : popups_) {
        p.timer -= dt;
        p.world.y += dt * 1.2f;
    }
    std::erase_if(popups_, [](const Popup& p) { return p.timer <= 0.0f; });
}

void Hud::drawClock(UiRenderer& ui, const GameSession& session) const {
    const glm::vec2 pos{24.0f, 22.0f};
    frame(ui, pos, {300.0f, 74.0f}, kPanel);
    ui.text(pos + glm::vec2(14.0f, 10.0f), std::format("DAY {}", session.config().day), 3.0f, kGold);
    const float storm = session.storm();
    const float remaining = session.remaining();
    const bool urgent = remaining < session.config().stormDuration;
    const std::string label = urgent ? "STORM! " + clockText(remaining) : "STORM IN " + clockText(remaining);
    ui.text(pos + glm::vec2(120.0f, 14.0f), label, 2.0f, urgent ? kRed : kWhite);
    const glm::vec4 barColor = glm::mix(glm::vec4(1.0f, 0.85f, 0.35f, 1.0f), glm::vec4(0.5f, 0.55f, 0.75f, 1.0f), storm);
    bar(ui, pos + glm::vec2(14.0f, 50.0f), {272.0f, 10.0f}, 1.0f - session.progress(), barColor);
}

void Hud::drawCounters(UiRenderer& ui, const GameSession& session) const {
    const glm::vec2 screen = ui.screenSize();
    const float rowH = 30.0f;
    const glm::vec2 pos{24.0f, screen.y - 24.0f - rowH * static_cast<float>(kSpeciesCount) - 44.0f};
    frame(ui, pos, {250.0f, rowH * static_cast<float>(kSpeciesCount) + 44.0f}, kPanel);
    const int saved = session.savedCount();
    const int required = session.requiredCount();
    ui.text(pos + glm::vec2(14.0f, 10.0f), std::format("HOME {}/{}  (NEED {})", saved, session.animalCount(), required),
            2.0f, saved >= required ? kGreen : kWhite);
    for (std::size_t i = 0; i < kSpeciesCount; ++i) {
        const auto s = static_cast<Species>(i);
        const SpeciesTraits& t = traits(s);
        const glm::vec2 row = pos + glm::vec2(14.0f, 40.0f + rowH * static_cast<float>(i));
        ui.rect(row + glm::vec2(0.0f, 2.0f), {16.0f, 16.0f}, t.uiColor);
        const int penned = session.pennedCount(s), total = session.totalCount(s);
        ui.text(row + glm::vec2(26.0f, 1.0f), t.name, 2.0f, kWhite);
        ui.text(row + glm::vec2(220.0f, 1.0f), std::format("{}/{}", penned, total), 2.0f,
                penned == total ? kGreen : kWhite, Align::Right);
    }
}

void Hud::drawStamina(UiRenderer& ui, const GameSession& session) const {
    const glm::vec2 screen = ui.screenSize();
    const Dog& dog = session.dog();
    const float w = 260.0f;
    const glm::vec2 pos{screen.x * 0.5f - w * 0.5f, screen.y - 70.0f};
    ui.text(pos + glm::vec2(0.0f, -20.0f), "STAMINA", 1.6f, {1, 1, 1, 0.8f});
    bar(ui, pos, {w, 10.0f}, dog.stamina, dog.exhausted ? kRed : glm::vec4(0.45f, 0.85f, 1.0f, 1.0f));
    const float barkReady = 1.0f - dog.barkCooldown / dog_tuning::kBarkCooldown;
    ui.text(pos + glm::vec2(0.0f, 22.0f), barkReady >= 1.0f ? "BARK READY [SPACE]" : "BARK", 1.6f,
            barkReady >= 1.0f ? kGold : glm::vec4(1, 1, 1, 0.6f));
    bar(ui, pos + glm::vec2(0.0f, 42.0f), {w, 5.0f}, barkReady, kGold);
}

void Hud::drawMinimap(UiRenderer& ui, const GameSession& session, const Farm& farm, const Camera& camera) const {
    const glm::vec2 screen = ui.screenSize();
    const float size = std::min(220.0f, screen.y * 0.26f);
    const glm::vec2 origin{screen.x - size - 24.0f, screen.y - size - 24.0f};
    const float half = farm.fieldHalfSize() + 2.0f;
    const auto toMap = [&](glm::vec2 p) { return origin + (p + half) / (2.0f * half) * size; };

    ui.rect(origin - glm::vec2(4.0f), glm::vec2(size + 8.0f), {0.05f, 0.05f, 0.04f, 0.6f});
    ui.rect(origin, glm::vec2(size), {0.32f, 0.5f, 0.24f, 0.75f});
    for (const Pen& pen : farm.pens()) {
        const glm::vec2 a = toMap(pen.center - pen.halfExtents), b = toMap(pen.center + pen.halfExtents);
        glm::vec4 c = traits(pen.species).uiColor;
        c.a = 0.45f;
        ui.rect(a, b - a, c);
        const glm::vec2 g = toMap(pen.gateCenter());
        ui.rect(g - glm::vec2(3.0f), glm::vec2(6.0f), {1.0f, 1.0f, 1.0f, 0.8f});
    }
    const Circle& pond = farm.pond();
    const glm::vec2 pa = toMap(pond.center - pond.radius), pb = toMap(pond.center + pond.radius);
    ui.rect(pa, pb - pa, {0.25f, 0.5f, 0.75f, 0.85f});
    const glm::vec2 barnA = toMap(farm.barnCenter() - farm.barnHalfExtents());
    const glm::vec2 barnB = toMap(farm.barnCenter() + farm.barnHalfExtents());
    ui.rect(barnA, barnB - barnA, {0.7f, 0.22f, 0.18f, 0.9f});

    for (const Animal& a : session.animals()) {
        if (!a.isActive()) continue;
        glm::vec4 c = traits(a.species).uiColor;
        if (a.state == AnimalState::Penned) c.a = 0.55f;
        ui.rect(toMap(a.position) - glm::vec2(2.5f), glm::vec2(5.0f), c);
    }
    const Fox& fox = session.fox();
    if (fox.visible() && std::abs(fox.position.x) < half && std::abs(fox.position.y) < half) {
        ui.rect(toMap(fox.position) - glm::vec2(4.0f), glm::vec2(8.0f), kFoxColor);
    }
    const Dog& dog = session.dog();
    const glm::vec2 d = toMap(dog.position);
    ui.rect(d - glm::vec2(4.0f), glm::vec2(8.0f), kWhite);
    const glm::vec3 f = camera.forward();
    const glm::vec2 look = glm::normalize(glm::vec2(f.x, f.z) + 1e-5f);
    for (int i = 1; i <= 3; ++i) ui.rect(d + look * (5.0f * static_cast<float>(i)) - glm::vec2(1.0f), glm::vec2(2.0f), kWhite);
}

void Hud::drawFoxTracker(UiRenderer& ui, const GameSession& session, const Farm& farm, const Camera& camera) const {
    const Fox& fox = session.fox();
    if (!fox.visible()) return;
    const glm::vec2 screen = ui.screenSize();
    const glm::vec3 head = farm.terrain().surface(fox.position, 1.4f);
    const auto onScreen = project(camera, head, screen);
    const float margin = 40.0f;
    glm::vec2 p;
    bool inside = false;
    if (onScreen && onScreen->x > margin && onScreen->x < screen.x - margin && onScreen->y > margin &&
        onScreen->y < screen.y - margin) {
        p = *onScreen;
        inside = true;
    } else {
        // Direction to the fox relative to the camera, pinned to the screen edge.
        const glm::vec3 to = head - camera.position();
        glm::vec2 dir{glm::dot(to, camera.right()), -glm::dot(to, camera.up())};
        if (glm::dot(to, camera.forward()) < 0.0f && std::abs(dir.x) < 1e-3f) dir.x = 1.0f;
        dir = safeNormalize(dir);
        const glm::vec2 c = screen * 0.5f;
        const glm::vec2 extent = c - margin;
        const float t = std::min(extent.x / std::max(std::abs(dir.x), 1e-4f), extent.y / std::max(std::abs(dir.y), 1e-4f));
        p = c + dir * t;
    }
    const glm::vec4 c = fox.state == FoxState::Carrying ? kRed : kFoxColor;
    ui.rect(p - glm::vec2(16.0f), glm::vec2(32.0f), {0.0f, 0.0f, 0.0f, 0.5f});
    ui.rect(p - glm::vec2(13.0f), glm::vec2(26.0f), c);
    ui.text(p + glm::vec2(0.0f, -9.0f), "!", 2.6f, kWhite, Align::Center, false);
    ui.text(p + glm::vec2(0.0f, 20.0f), inside ? "FOX" : "FOX!", 1.8f, c, Align::Center);
}

void Hud::drawPopups(UiRenderer& ui, const Camera& camera) const {
    const glm::vec2 screen = ui.screenSize();
    for (const Popup& p : popups_) {
        const auto s = project(camera, p.world, screen);
        if (!s) continue;
        glm::vec4 c = p.color;
        c.a = std::min(1.0f, p.timer * 1.5f);
        ui.text(*s, p.text, 3.0f, c, Align::Center);
    }
}

void Hud::drawBanner(UiRenderer& ui) const {
    if (banners_.empty()) return;
    const Banner& b = banners_.back();
    const glm::vec2 screen = ui.screenSize();
    const float elapsed = b.duration - b.timer;
    const float alpha = std::min({1.0f, elapsed * 4.0f, b.timer * 2.0f});
    const float y = screen.y * 0.2f;
    glm::vec4 c = b.color;
    c.a = alpha;
    ui.rect({0.0f, y - 14.0f}, {screen.x, b.subtitle.empty() ? 60.0f : 90.0f}, {0.0f, 0.0f, 0.0f, 0.35f * alpha});
    ui.text({screen.x * 0.5f, y}, b.title, 4.0f, c, Align::Center);
    if (!b.subtitle.empty()) ui.text({screen.x * 0.5f, y + 44.0f}, b.subtitle, 2.2f, {1, 1, 1, alpha}, Align::Center);
}

void Hud::drawGame(UiRenderer& ui, const GameSession& session, const Farm& farm, const Camera& camera) const {
    drawPopups(ui, camera);
    drawFoxTracker(ui, session, farm, camera);
    drawClock(ui, session);
    drawCounters(ui, session);
    drawStamina(ui, session);
    drawMinimap(ui, session, farm, camera);

    const glm::vec2 screen = ui.screenSize();
    frame(ui, {screen.x - 244.0f, 22.0f}, {220.0f, 74.0f}, kPanel);
    ui.text({screen.x - 38.0f, 32.0f}, "SCORE", 1.8f, {1, 1, 1, 0.75f}, Align::Right);
    ui.text({screen.x - 38.0f, 54.0f}, std::format("{}", session.score()), 3.2f, kGold, Align::Right);
    if (session.combo() > 1) {
        ui.text({screen.x - 134.0f, 108.0f}, std::format("COMBO x{}", session.combo()), 2.4f, kGold, Align::Center);
    }
    drawBanner(ui);
}

void Hud::drawStats(UiRenderer& ui, const FrameStats& stats, bool detailed) const {
    const glm::vec2 screen = ui.screenSize();
    const glm::vec4 color = stats.fps >= 55.0f   ? glm::vec4(0.6f, 1.0f, 0.6f, 0.95f)
                            : stats.fps >= 30.0f ? glm::vec4(1.0f, 0.9f, 0.4f, 0.95f)
                                                 : glm::vec4(1.0f, 0.4f, 0.35f, 0.95f);
    const std::string fps = std::format("{:.0f} FPS", stats.fps);
    const float w = ui.textWidth(fps, 2.4f);
    ui.rect({screen.x * 0.5f - w * 0.5f - 10.0f, 6.0f}, {w + 20.0f, 30.0f}, {0.0f, 0.0f, 0.0f, 0.45f});
    ui.text({screen.x * 0.5f, 10.0f}, fps, 2.4f, color, Align::Center);
    if (!detailed) return;
    const std::string line = std::format("{:.2f} ms  {} draws  {} instances  {} particles", stats.frameMs,
                                         stats.drawCalls, stats.instances, stats.particles);
    ui.text({screen.x * 0.5f, 42.0f}, line, 1.6f, {0.8f, 1.0f, 0.8f, 0.9f}, Align::Center);
}

void Hud::drawTitle(UiRenderer& ui, float time, int bestScore) const {
    const glm::vec2 screen = ui.screenSize();
    ui.rect({0.0f, 0.0f}, screen, {0.0f, 0.0f, 0.0f, 0.18f});
    const float cx = screen.x * 0.5f;
    const float y = screen.y * 0.18f;
    const float wobble = std::sin(time * 1.5f) * 4.0f;
    ui.text({cx, y + wobble}, "HERD MENTALITY", 10.0f, kGold, Align::Center);
    ui.text({cx, y + 100.0f}, "A corgi's race against the storm", 3.0f, kWhite, Align::Center);

    const float panelW = 640.0f;
    const glm::vec2 panel{cx - panelW * 0.5f, y + 160.0f};
    frame(ui, panel, {panelW, 300.0f}, {0.05f, 0.05f, 0.04f, 0.6f});
    const char* lines[] = {
        "Herd every animal into its matching pen before the storm hits.",
        "Sheep flock together. Pigs wander. Cows are stubborn. Chickens panic!",
        "Watch out for the fox -- it comes for your chickens.",
        "",
        "WASD / LEFT STICK ........ run",
        "SHIFT .................... sprint (uses stamina)",
        "CTRL ..................... sneak (animals stay calmer)",
        "SPACE .................... bark (scatters animals, scares the fox)",
        "MOUSE / Q E .............. orbit camera     WHEEL .. zoom",
        "ESC ...................... pause     F11 .. fullscreen     F3 .. detailed stats",
    };
    float ly = panel.y + 20.0f;
    for (const char* line : lines) {
        ui.text({panel.x + 26.0f, ly}, line, 2.0f, kWhite);
        ly += 26.0f;
    }
    const float pulse = 0.6f + 0.4f * std::sin(time * 4.0f);
    ui.text({cx, panel.y + 330.0f}, "PRESS ENTER TO START", 3.5f, {1.0f, 1.0f, 1.0f, pulse}, Align::Center);
    if (bestScore > 0) ui.text({cx, panel.y + 380.0f}, std::format("BEST SCORE {}", bestScore), 2.4f, kGold, Align::Center);
}

void Hud::drawPaused(UiRenderer& ui) const {
    const glm::vec2 screen = ui.screenSize();
    ui.rect({0.0f, 0.0f}, screen, {0.0f, 0.0f, 0.0f, 0.5f});
    ui.text(screen * 0.5f - glm::vec2(0.0f, 60.0f), "PAUSED", 8.0f, kWhite, Align::Center);
    ui.text(screen * 0.5f + glm::vec2(0.0f, 30.0f), "ESC - resume      ENTER - quit to title", 2.5f, kWhite,
            Align::Center);
}

void Hud::drawDayResult(UiRenderer& ui, const GameSession& session, int bestScore, float time) const {
    const DayResult& r = session.result();
    const glm::vec2 screen = ui.screenSize();
    ui.rect({0.0f, 0.0f}, screen, {0.0f, 0.0f, 0.0f, 0.45f});
    const float w = 560.0f, h = 470.0f;
    const glm::vec2 pos{screen.x * 0.5f - w * 0.5f, screen.y * 0.5f - h * 0.5f};
    frame(ui, pos, {w, h}, {0.06f, 0.05f, 0.04f, 0.85f});
    const float cx = screen.x * 0.5f;

    const char* headline = r.perfect ? "PERFECT ROUNDUP!" : (r.passed ? "SAFE AND SOUND" : "CAUGHT IN THE STORM");
    ui.text({cx, pos.y + 24.0f}, std::format("DAY {} COMPLETE", r.day), 2.4f, {1, 1, 1, 0.8f}, Align::Center);
    ui.text({cx, pos.y + 56.0f}, headline, 4.5f, r.passed ? kGold : kRed, Align::Center);

    float y = pos.y + 120.0f;
    for (std::size_t i = 0; i < kSpeciesCount; ++i) {
        const SpeciesTraits& t = traits(static_cast<Species>(i));
        ui.rect({pos.x + 60.0f, y + 2.0f}, {16.0f, 16.0f}, t.uiColor);
        ui.text({pos.x + 90.0f, y}, t.name, 2.2f, kWhite);
        ui.text({pos.x + w - 60.0f, y}, std::format("{} / {}", r.penned[i], r.total[i]), 2.2f,
                r.penned[i] == r.total[i] ? kGreen : kWhite, Align::Right);
        y += 30.0f;
    }
    y += 10.0f;
    const auto line = [&](const std::string& label, const std::string& value, const glm::vec4& color) {
        ui.text({pos.x + 60.0f, y}, label, 2.2f, {1, 1, 1, 0.85f});
        ui.text({pos.x + w - 60.0f, y}, value, 2.2f, color, Align::Right);
        y += 28.0f;
    };
    if (r.lost > 0) line("Taken by the fox", std::format("{}", r.lost), kRed);
    line("Animal points", std::format("{}", r.animalPoints), kWhite);
    if (r.timeBonus > 0) line("Time bonus", std::format("+{}", r.timeBonus), kGold);
    if (r.perfectBonus > 0) line("Perfect bonus", std::format("+{}", r.perfectBonus), kGold);
    line("Total score", std::format("{}", session.score()), kGold);

    const float pulse = 0.6f + 0.4f * std::sin(time * 4.0f);
    const char* prompt = r.passed ? "ENTER - next day" : "ENTER - back to title";
    ui.text({cx, pos.y + h - 44.0f}, prompt, 2.8f, {1, 1, 1, pulse}, Align::Center);
    if (!r.passed) {
        ui.text({cx, pos.y + h + 16.0f},
                std::format("Needed {} animals home.  Best score {}", session.requiredCount(), bestScore), 2.2f,
                kWhite, Align::Center);
    }
}

}  // namespace hm
