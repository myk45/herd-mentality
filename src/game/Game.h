#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "audio/AudioEngine.h"
#include "core/Input.h"
#include "core/Window.h"
#include "game/Autopilot.h"
#include "game/CameraRig.h"
#include "game/Events.h"
#include "game/Farm.h"
#include "game/Feedback.h"
#include "game/GameSession.h"
#include "game/Hud.h"
#include "game/WorldView.h"
#include "gfx/Camera.h"
#include "gfx/Model.h"
#include "gfx/ParticleSystem.h"
#include "gfx/Renderer.h"
#include "gfx/UiRenderer.h"

namespace hm {

struct GameOptions {
    WindowConfig window;
    bool skipTitle = false;
    int startDay = 1;
    float startProgress = 0.0f;   // jump into the day (0..1)
    bool autopilot = false;       // let the AI play
    float benchmarkSeconds = 0.0f;
    std::string screenshotPath;   // capture once after `screenshotDelay` and exit
    float screenshotDelay = 4.0f;
    bool mute = false;
    std::uint64_t seed = 0;       // 0 = random
    float timeScale = 1.0f;       // simulation speed multiplier (testing)
    ThemeId theme = ThemeId::Classic;
    bool night = false;
    bool rayTracing = true;       // false = "fast" graphics preset
    float uiScale = 0.0f;         // 0 = automatic
};

/// Top-level application: owns every subsystem, runs the fixed-timestep loop and the
/// screen flow (title -> playing <-> paused -> day results -> ...).
class Game {
public:
    explicit Game(GameOptions options);
    ~Game();
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    int run();

private:
    enum class Screen { Title, Playing, Paused, DayResult };

    void pollEvents();
    void handleScreenInput();
    void fixedUpdate(float dt);
    void renderFrame(float frameDt);
    void drawUi();
    void dispatchEvents();

    void startAttractMode();
    void buildWorld();
    void applyMenuChoice(const MenuState& before);
    void handleTitleInput();
    GraphicsSettings graphicsSettings() const;
    float uiScale() const;
    glm::vec2 tapInUi() const;
    void startDay(int day);
    void setScreen(Screen screen);
    bool automated() const { return options_.benchmarkSeconds > 0.0f || !options_.screenshotPath.empty(); }
    DogIntent playerIntent();

    void recordFrame(float frameDt);
    bool finishAutomation(float frameDt);
    void reportBenchmark() const;

    GameOptions options_;
    // Declaration order matters: the window (GL context) must outlive every GL resource.
    std::unique_ptr<Window> window_;
    std::unique_ptr<Input> input_;
    std::unique_ptr<AudioEngine> audio_;
    std::unique_ptr<ModelLibrary> models_;
    std::unique_ptr<Renderer> renderer_;
    std::unique_ptr<ParticleSystem> particles_;
    std::unique_ptr<UiRenderer> ui_;
    std::unique_ptr<Farm> farm_;
    std::unique_ptr<GameSession> session_;
    std::unique_ptr<WorldView> worldView_;
    std::unique_ptr<Feedback> feedback_;

    Hud hud_;
    CameraRig cameraRig_;
    Camera camera_;
    Autopilot autopilot_;
    EventQueue events_;

    Screen screen_ = Screen::Title;
    bool running_ = true;
    bool showStatsDetail_ = false;  // F3
    bool barkQueued_ = false;
    bool jumpQueued_ = false;
    bool fireQueued_ = false;
    MenuState menu_;
    std::optional<glm::vec2> uiTap_;
    float time_ = 0.0f;
    float attractTimer_ = 0.0f;
    int bestScore_ = 0;

    FrameStats frameStats_;
    float statsAccumulator_ = 0.0f;
    int statsFrames_ = 0;
    float runTime_ = 0.0f;
    std::vector<float> benchmarkFrames_;
    bool screenshotRequested_ = false;
    int screenshotIndex_ = 0;
};

}  // namespace hm
