#pragma once

#include <array>

#include <SDL_scancode.h>
#include <glm/vec2.hpp>

union SDL_Event;

namespace hm {

/// Logical actions, so game code never hard-codes keys.
enum class Action {
    MoveForward, MoveBack, MoveLeft, MoveRight,
    Sprint, Sneak, Bark, CameraLeft, CameraRight,
    Confirm, Pause, ToggleFullscreen, ToggleStats, Screenshot,
    Count
};

/// Per-frame keyboard/mouse/gamepad state with edge detection.
class Input {
public:
    Input();
    ~Input();
    Input(const Input&) = delete;
    Input& operator=(const Input&) = delete;

    /// Call once per frame before polling events.
    void beginFrame();
    void handleEvent(const SDL_Event& event);

    bool held(Action a) const;
    bool pressed(Action a) const;

    /// Movement intent in [-1,1]^2: x = right, y = forward (keyboard or left stick).
    glm::vec2 moveAxis() const;
    /// Mouse movement this frame, in pixels.
    glm::vec2 lookDelta() const { return mouseDelta_; }
    /// Continuous camera orbit intent in [-1,1]^2 (right stick, Q/E keys); scale by dt.
    glm::vec2 lookRate() const;
    float wheelDelta() const { return wheel_; }
    bool quitRequested() const { return quit_; }

private:
    void openGamepad(int index);

    std::array<bool, static_cast<size_t>(Action::Count)> held_{};
    std::array<bool, static_cast<size_t>(Action::Count)> pressed_{};
    std::array<bool, SDL_NUM_SCANCODES> keys_{};
    glm::vec2 mouseDelta_{0.0f};
    float wheel_ = 0.0f;
    bool quit_ = false;
    void* gamepad_ = nullptr;  // SDL_GameController*
};

}  // namespace hm
