#pragma once

#include <array>
#include <deque>
#include <optional>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "core/Input.h"
#include "game/Events.h"
#include "game/Farm.h"
#include "game/GameSession.h"
#include "game/Theme.h"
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

struct UiRect {
    glm::vec2 pos{0.0f};
    glm::vec2 size{0.0f};
    bool contains(glm::vec2 p) const {
        return p.x >= pos.x && p.y >= pos.y && p.x <= pos.x + size.x && p.y <= pos.y + size.y;
    }
};

/// Start-menu choices (title screen).
struct MenuState {
    enum Row { Village, TimeOfDay, Graphics, Start, RowCount };
    int row = Start;
    ThemeId theme = ThemeId::Classic;
    bool night = false;
    bool rayTracing = true;
};

/// Clickable / tappable regions of the start menu, in virtual UI pixels.
struct MenuLayout {
    std::array<UiRect, MenuState::RowCount> rows;
    std::array<UiRect, MenuState::RowCount> left;   // "<" arrows (unused for Start)
    std::array<UiRect, MenuState::RowCount> right;  // ">" arrows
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
    void drawTitle(UiRenderer& ui, float time, int bestScore, const MenuState& menu, bool touch) const;
    void drawPaused(UiRenderer& ui, bool touch) const;
    void drawDayResult(UiRenderer& ui, const GameSession& session, int bestScore, float time, bool touch) const;
    void drawTouchControls(UiRenderer& ui, const Input& input) const;
    void setTouchMode(bool touch) { touch_ = touch; }

    static MenuLayout menuLayout(glm::vec2 screen);
    /// Resume and quit buttons on the pause screen.
    static std::array<UiRect, 2> pauseButtons(glm::vec2 screen);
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

    bool touch_ = false;
    std::deque<Banner> banners_;
    std::vector<Popup> popups_;
};

}  // namespace hm
