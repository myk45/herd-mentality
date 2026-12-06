#include "game/Game.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <numeric>

#include <SDL.h>

#include "core/Log.h"
#include "core/MathUtil.h"
#include "game/Atmosphere.h"
#include "gfx/GL.h"
#include "gfx/Screenshot.h"

namespace hm {
namespace {
constexpr float kFixedStep = 1.0f / 60.0f;
constexpr int kMaxStepsPerFrame = 5;
constexpr float kAttractRestart = 75.0f;
constexpr float kBenchmarkWarmup = 2.0f;

std::uint64_t randomSeed() {
    return static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count()) | 1u;
}
}  // namespace

Game::Game(GameOptions options) : options_(std::move(options)) {
    if (options_.benchmarkSeconds > 0.0f) options_.window.vsync = false;
    window_ = std::make_unique<Window>(options_.window);
    input_ = std::make_unique<Input>();
    audio_ = std::make_unique<AudioEngine>();
    if (options_.mute) audio_->setMasterVolume(0.0f);
    models_ = std::make_unique<ModelLibrary>();
    renderer_ = std::make_unique<Renderer>();
    particles_ = std::make_unique<ParticleSystem>();
    ui_ = std::make_unique<UiRenderer>();

    const std::uint64_t seed = options_.seed ? options_.seed : randomSeed();
    farm_ = std::make_unique<Farm>(0xFA12u);  // fixed layout: players learn the farm
    session_ = std::make_unique<GameSession>(*farm_, seed);
    worldView_ = std::make_unique<WorldView>(*renderer_, *models_, *farm_);
    feedback_ = std::make_unique<Feedback>(*audio_, *particles_, *farm_);

    if (options_.skipTitle || options_.benchmarkSeconds > 0.0f) {
        startDay(options_.startDay);
        if (options_.startProgress > 0.0f) session_->fastForward(options_.startProgress);
    } else {
        startAttractMode();
    }
}

Game::~Game() = default;

void Game::startAttractMode() {
    setScreen(Screen::Title);
    session_->startDay(1);
    attractTimer_ = 0.0f;
    particles_->clear();
    hud_.clearTransient();
    cameraRig_.reset(glm::vec3(0.0f), kPi);
}

void Game::startDay(int day) {
    if (day == 1) {
        session_ = std::make_unique<GameSession>(*farm_, options_.seed ? options_.seed : randomSeed());
    }
    session_->startDay(day);
    particles_->clear();
    hud_.clearTransient();
    events_.push_back({GameEventType::DayStarted, session_->dog().position});
    const Dog& dog = session_->dog();
    cameraRig_.reset(farm_->terrain().surface(dog.position, 1.0f), dog.heading);
    setScreen(Screen::Playing);
}

void Game::setScreen(Screen screen) {
    screen_ = screen;
    window_->setRelativeMouse(screen == Screen::Playing && !automated());
}

int Game::run() {
    using Clock = std::chrono::steady_clock;
    auto last = Clock::now();
    float accumulator = 0.0f;

    while (running_) {
        const auto now = Clock::now();
        const float frameDt = std::min(std::chrono::duration<float>(now - last).count(), 0.25f);
        last = now;

        pollEvents();
        handleScreenInput();

        accumulator += frameDt * options_.timeScale;
        const int maxSteps = static_cast<int>(static_cast<float>(kMaxStepsPerFrame) * std::max(1.0f, options_.timeScale));
        int steps = 0;
        while (accumulator >= kFixedStep && steps < maxSteps) {
            fixedUpdate(kFixedStep);
            accumulator -= kFixedStep;
            ++steps;
        }
        if (steps == maxSteps) accumulator = 0.0f;  // don't spiral after a hitch

        renderFrame(frameDt);
        recordFrame(frameDt);
        if (finishAutomation(frameDt)) break;
        window_->swapBuffers();
    }
    if (options_.benchmarkSeconds > 0.0f) reportBenchmark();
    return 0;
}

void Game::pollEvents() {
    input_->beginFrame();
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        input_->handleEvent(event);
        if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_FOCUS_LOST &&
            screen_ == Screen::Playing && !automated()) {
            setScreen(Screen::Paused);
        }
    }
    if (input_->quitRequested()) running_ = false;
}

void Game::handleScreenInput() {
    if (input_->pressed(Action::ToggleFullscreen)) window_->toggleFullscreen();
    if (input_->pressed(Action::ToggleStats)) showStatsDetail_ = !showStatsDetail_;
    if (input_->pressed(Action::Screenshot)) screenshotRequested_ = true;

    switch (screen_) {
        case Screen::Title:
            if (input_->pressed(Action::Confirm)) startDay(1);
            if (input_->pressed(Action::Pause)) running_ = false;
            break;
        case Screen::Playing:
            if (input_->pressed(Action::Bark)) barkQueued_ = true;
            if (input_->pressed(Action::Pause)) setScreen(Screen::Paused);
            break;
        case Screen::Paused:
            if (input_->pressed(Action::Pause)) setScreen(Screen::Playing);
            if (input_->pressed(Action::Confirm)) startAttractMode();
            break;
        case Screen::DayResult:
            if (input_->pressed(Action::Confirm)) {
                if (session_->result().passed) {
                    startDay(session_->config().day + 1);
                } else {
                    startAttractMode();
                }
            }
            break;
    }
}

DogIntent Game::playerIntent() {
    DogIntent intent;
    const glm::vec2 axis = input_->moveAxis();
    const glm::vec2 forward = cameraRig_.planarForward();
    const glm::vec2 right{-forward.y, forward.x};
    intent.move = clampLength(right * axis.x + forward * axis.y, 1.0f);
    intent.sprint = input_->held(Action::Sprint);
    intent.sneak = input_->held(Action::Sneak);
    intent.bark = barkQueued_;
    barkQueued_ = false;
    return intent;
}

void Game::fixedUpdate(float dt) {
    switch (screen_) {
        case Screen::Title:
            attractTimer_ += dt;
            if (attractTimer_ > kAttractRestart || session_->phase() == SessionPhase::DayOver) startAttractMode();
            session_->update(dt, autopilot_.think(*session_, *farm_, dt), events_);
            events_.erase(std::remove_if(events_.begin(), events_.end(),
                                         [](const GameEvent& e) { return e.type != GameEventType::AnimalVocal &&
                                                                         e.type != GameEventType::Bark; }),
                          events_.end());
            break;
        case Screen::Playing: {
            const DogIntent intent = options_.autopilot || options_.benchmarkSeconds > 0.0f
                                         ? autopilot_.think(*session_, *farm_, dt)
                                         : playerIntent();
            session_->update(dt, intent, events_);
            if (session_->phase() == SessionPhase::DayOver) {
                bestScore_ = std::max(bestScore_, session_->score());
                const DayResult& r = session_->result();
                log::info("day {} over: {} of {} home (needed {}), lost {}, score {} -> {}", r.day,
                          session_->savedCount(), session_->animalCount(), session_->requiredCount(), r.lost,
                          session_->score(), r.passed ? "passed" : "failed");
                setScreen(Screen::DayResult);
            }
            break;
        }
        case Screen::DayResult: session_->update(dt, DogIntent{}, events_); break;
        case Screen::Paused: break;
    }
    dispatchEvents();
}

void Game::dispatchEvents() {
    if (events_.empty()) return;
    feedback_->handle(events_, *session_);
    hud_.onEvents(events_, *session_, *farm_);
    events_.clear();
}

void Game::renderFrame(float frameDt) {
    const bool paused = screen_ == Screen::Paused;
    if (!paused) time_ += frameDt;

    const glm::ivec2 drawable = window_->drawableSize();
    const Dog& dog = session_->dog();
    const glm::vec3 dogPos = farm_->terrain().surface(dog.position);
    if (screen_ == Screen::Title) {
        cameraRig_.orbit(frameDt, glm::vec3(0.0f, 1.0f, -2.0f), 52.0f, 24.0f, 0.06f);
    } else if (!paused) {
        cameraRig_.follow(frameDt, dogPos + glm::vec3(0.0f, 1.0f, 0.0f), *input_, screen_ == Screen::Playing,
                          farm_->terrain());
    }
    cameraRig_.apply(camera_, window_->aspect());

    const bool title = screen_ == Screen::Title;
    const float progress = title ? 0.5f : session_->progress();
    const float storm = title ? 0.0f : session_->storm();
    const Environment env = computeEnvironment(progress, storm, session_->flash(), time_);

    renderer_->beginFrame(camera_, env, drawable, title ? glm::vec3(0.0f) : dogPos);
    worldView_->submit(*session_, time_, storm);
    renderer_->render();

    if (!paused) {
        feedback_->update(frameDt, *session_, camera_, !title);
        particles_->update(frameDt);
        hud_.update(frameDt);
    }
    particles_->render(camera_, 1.0f - 0.45f * storm + 0.5f * session_->flash());

    ui_->begin(drawable);
    drawUi();
    ui_->end();

    if (screenshotRequested_) {
        screenshotRequested_ = false;
        saveScreenshot(std::format("screenshots/herd_{:03}.png", screenshotIndex_++), drawable);
    }
}

void Game::drawUi() {
    switch (screen_) {
        case Screen::Title: hud_.drawTitle(*ui_, time_, bestScore_); break;
        case Screen::Playing: hud_.drawGame(*ui_, *session_, *farm_, camera_); break;
        case Screen::Paused:
            hud_.drawGame(*ui_, *session_, *farm_, camera_);
            hud_.drawPaused(*ui_);
            break;
        case Screen::DayResult: hud_.drawDayResult(*ui_, *session_, bestScore_, time_); break;
    }
    hud_.drawStats(*ui_, frameStats_, showStatsDetail_ || options_.benchmarkSeconds > 0.0f);
}

void Game::recordFrame(float frameDt) {
    runTime_ += frameDt;
    statsAccumulator_ += frameDt;
    ++statsFrames_;
    if (statsAccumulator_ >= 0.5f) {
        frameStats_.fps = static_cast<float>(statsFrames_) / statsAccumulator_;
        frameStats_.frameMs = 1000.0f * statsAccumulator_ / static_cast<float>(statsFrames_);
        statsAccumulator_ = 0.0f;
        statsFrames_ = 0;
    }
    frameStats_.drawCalls = renderer_->stats().drawCalls;
    frameStats_.instances = renderer_->stats().instances;
    frameStats_.particles = static_cast<int>(particles_->count());
    if (options_.benchmarkSeconds > 0.0f && runTime_ > kBenchmarkWarmup) benchmarkFrames_.push_back(frameDt);
}

bool Game::finishAutomation(float /*frameDt*/) {
    if (!options_.screenshotPath.empty() && runTime_ >= options_.screenshotDelay) {
        saveScreenshot(options_.screenshotPath, window_->drawableSize());
        if (options_.benchmarkSeconds <= 0.0f) return true;
        options_.screenshotPath.clear();
    }
    return options_.benchmarkSeconds > 0.0f && runTime_ >= options_.benchmarkSeconds + kBenchmarkWarmup;
}

void Game::reportBenchmark() const {
    if (benchmarkFrames_.empty()) return;
    std::vector<float> sorted = benchmarkFrames_;
    std::sort(sorted.begin(), sorted.end());
    const float total = std::accumulate(sorted.begin(), sorted.end(), 0.0f);
    const float avgFps = static_cast<float>(sorted.size()) / total;
    const std::size_t p99Index = std::min(sorted.size() - 1, static_cast<std::size_t>(sorted.size() * 0.99));
    const float worst = sorted.back();
    log::info("benchmark: {} frames over {:.1f}s | avg {:.1f} FPS | 1% low {:.1f} FPS | worst frame {:.2f} ms",
              sorted.size(), total, avgFps, 1.0f / sorted[p99Index], worst * 1000.0f);
}

}  // namespace hm
