#pragma once

#include <deque>
#include <optional>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "game/Events.h"
#include "game/Farm.h"
#include "game/GameSession.h"
#include "gfx/Camera.h"
#include "gfx/UiRenderer.h"

namespace hm {

struct FrameStats {
    float fps = 0.0f;
    float frameMs = 0.0f;
    int drawCalls = 0;
    int instances = 0;
    int particles = 0;
};

/// All 2D overlay screens: in-game HUD (clock, score, counters, minimap, fox tracker,
/// popups, banners), title, pause and end-of-day panels.
class Hud {
public:
    void onEvents(const EventQueue& events, const GameSession& session, const Farm& farm);
    void update(float dt);
    void clearTransient();

    void drawGame(UiRenderer& ui, const GameSession& session, const Farm& farm, const Camera& camera) const;
    /// Always-on FPS counter; `detailed` adds frame time, draw calls and counts.
    void drawStats(UiRenderer& ui, const FrameStats& stats, bool detailed) const;
    void drawTitle(UiRenderer& ui, float time, int bestScore) const;
    void drawPaused(UiRenderer& ui) const;
    void drawDayResult(UiRenderer& ui, const GameSession& session, int bestScore, float time) const;
    void banner(std::string title, std::string subtitle, const glm::vec4& color, float seconds = 3.0f);

private:
    struct Banner {
        std::string title;
        std::string subtitle;
        glm::vec4 color;
        float timer;
        float duration;
    };
    struct Popup {
        std::string text;
        glm::vec3 world;
        glm::vec4 color;
        float timer;
    };

    void drawClock(UiRenderer& ui, const GameSession& session) const;
    void drawCounters(UiRenderer& ui, const GameSession& session) const;
    void drawStamina(UiRenderer& ui, const GameSession& session) const;
    void drawMinimap(UiRenderer& ui, const GameSession& session, const Farm& farm, const Camera& camera) const;
    void drawFoxTracker(UiRenderer& ui, const GameSession& session, const Farm& farm, const Camera& camera) const;
    void drawPopups(UiRenderer& ui, const Camera& camera) const;
    void drawBanner(UiRenderer& ui) const;
    static std::optional<glm::vec2> project(const Camera& camera, const glm::vec3& world, glm::vec2 screen);

    std::deque<Banner> banners_;
    std::vector<Popup> popups_;
};

}  // namespace hm
