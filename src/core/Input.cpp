#include "core/Input.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

#include <SDL.h>
#include <glm/common.hpp>

namespace hm {
namespace {

struct Binding {
    Action action;
    std::initializer_list<SDL_Scancode> keys;
    std::initializer_list<SDL_GameControllerButton> buttons;
};

const Binding kBindings[] = {
    {Action::MoveForward, {SDL_SCANCODE_W, SDL_SCANCODE_UP}, {SDL_CONTROLLER_BUTTON_DPAD_UP}},
    {Action::MoveBack, {SDL_SCANCODE_S, SDL_SCANCODE_DOWN}, {SDL_CONTROLLER_BUTTON_DPAD_DOWN}},
    {Action::MoveLeft, {SDL_SCANCODE_A, SDL_SCANCODE_LEFT}, {SDL_CONTROLLER_BUTTON_DPAD_LEFT}},
    {Action::MoveRight, {SDL_SCANCODE_D, SDL_SCANCODE_RIGHT}, {SDL_CONTROLLER_BUTTON_DPAD_RIGHT}},
    {Action::Sprint, {SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RSHIFT}, {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER}},
    {Action::Sneak, {SDL_SCANCODE_LCTRL, SDL_SCANCODE_C}, {SDL_CONTROLLER_BUTTON_LEFTSHOULDER}},
    {Action::Bark, {SDL_SCANCODE_SPACE}, {SDL_CONTROLLER_BUTTON_A}},
    {Action::CameraLeft, {SDL_SCANCODE_Q}, {}},
    {Action::CameraRight, {SDL_SCANCODE_E}, {}},
    {Action::Confirm, {SDL_SCANCODE_RETURN, SDL_SCANCODE_KP_ENTER}, {SDL_CONTROLLER_BUTTON_START}},
    {Action::Pause, {SDL_SCANCODE_ESCAPE, SDL_SCANCODE_P}, {SDL_CONTROLLER_BUTTON_BACK}},
    {Action::ToggleFullscreen, {SDL_SCANCODE_F11}, {}},
    {Action::ToggleStats, {SDL_SCANCODE_F3}, {}},
    {Action::Screenshot, {SDL_SCANCODE_F12}, {}},
};

float stickAxis(SDL_GameController* pad, SDL_GameControllerAxis axis) {
    if (!pad) return 0.0f;
    const float v = static_cast<float>(SDL_GameControllerGetAxis(pad, axis)) / 32767.0f;
    constexpr float kDeadZone = 0.2f;
    if (std::abs(v) < kDeadZone) return 0.0f;
    return std::copysign((std::abs(v) - kDeadZone) / (1.0f - kDeadZone), v);
}

}  // namespace

Input::Input() {
    SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER);
    for (int i = 0; i < SDL_NumJoysticks() && !gamepad_; ++i) openGamepad(i);
}

Input::~Input() {
    if (gamepad_) SDL_GameControllerClose(static_cast<SDL_GameController*>(gamepad_));
    SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
}

void Input::openGamepad(int index) {
    if (SDL_IsGameController(index)) gamepad_ = SDL_GameControllerOpen(index);
}

void Input::beginFrame() {
    mouseDelta_ = {0.0f, 0.0f};
    wheel_ = 0.0f;
    pressed_.fill(false);
}

void Input::handleEvent(const SDL_Event& event) {
    switch (event.type) {
        case SDL_QUIT: quit_ = true; break;
        case SDL_KEYDOWN:
        case SDL_KEYUP:
            if (!event.key.repeat) keys_[event.key.keysym.scancode] = event.type == SDL_KEYDOWN;
            break;
        case SDL_MOUSEMOTION:
            mouseDelta_ += glm::vec2(static_cast<float>(event.motion.xrel), static_cast<float>(event.motion.yrel));
            break;
        case SDL_MOUSEWHEEL: wheel_ += event.wheel.preciseY; break;
        case SDL_CONTROLLERDEVICEADDED:
            if (!gamepad_) openGamepad(event.cdevice.which);
            break;
        default: break;
    }

    // Recompute logical actions; edges are detected against the previous held state.
    auto* pad = static_cast<SDL_GameController*>(gamepad_);
    for (const Binding& b : kBindings) {
        bool down = std::any_of(b.keys.begin(), b.keys.end(), [&](SDL_Scancode k) { return keys_[k]; });
        if (pad) {
            down = down || std::any_of(b.buttons.begin(), b.buttons.end(), [&](SDL_GameControllerButton btn) {
                       return SDL_GameControllerGetButton(pad, btn) != 0;
                   });
        }
        const auto i = static_cast<size_t>(b.action);
        if (down && !held_[i]) pressed_[i] = true;
        held_[i] = down;
    }
}

bool Input::held(Action a) const { return held_[static_cast<size_t>(a)]; }
bool Input::pressed(Action a) const { return pressed_[static_cast<size_t>(a)]; }

glm::vec2 Input::moveAxis() const {
    glm::vec2 axis{0.0f};
    if (held(Action::MoveForward)) axis.y += 1.0f;
    if (held(Action::MoveBack)) axis.y -= 1.0f;
    if (held(Action::MoveRight)) axis.x += 1.0f;
    if (held(Action::MoveLeft)) axis.x -= 1.0f;
    auto* pad = static_cast<SDL_GameController*>(gamepad_);
    axis.x += stickAxis(pad, SDL_CONTROLLER_AXIS_LEFTX);
    axis.y -= stickAxis(pad, SDL_CONTROLLER_AXIS_LEFTY);
    const float len = std::sqrt(axis.x * axis.x + axis.y * axis.y);
    return len > 1.0f ? axis / len : axis;
}

glm::vec2 Input::lookRate() const {
    auto* pad = static_cast<SDL_GameController*>(gamepad_);
    glm::vec2 r{stickAxis(pad, SDL_CONTROLLER_AXIS_RIGHTX), stickAxis(pad, SDL_CONTROLLER_AXIS_RIGHTY)};
    if (held(Action::CameraLeft)) r.x -= 1.0f;
    if (held(Action::CameraRight)) r.x += 1.0f;
    return glm::clamp(r, glm::vec2(-1.0f), glm::vec2(1.0f));
}

}  // namespace hm
