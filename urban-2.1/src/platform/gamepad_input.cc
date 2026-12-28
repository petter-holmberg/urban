#include "gamepad.h"
#include <Windows.h>
#include <Xinput.h>
#include <cstdio>
#include <system_error>
#include <utility>

namespace urban {
namespace {
constexpr unsigned int up = 1 << 0, down = 1 << 1, left = 1 << 2, right = 1 << 3;
constexpr unsigned int jump = 1 << 4, fire = 1 << 5, previous_weapon = 1 << 6, next_weapon = 1 << 7;
constexpr unsigned int pause = 1 << 8, back = 1 << 9, cancel = 1 << 10;

unsigned int buttons(const GamepadSnapshot& sample, unsigned int last)
{
    // Hysteresis prevents stick/trigger noise near the dead zone from repeating actions.
    const auto threshold = [last](unsigned int button) { return (last & button) ? 7000 : 9000; };
    unsigned int result = 0;
    if (sample.up || sample.y > threshold(up)) result |= up;
    if (sample.down || sample.y < -threshold(down)) result |= down;
    if (sample.left || sample.x < -threshold(left)) result |= left;
    if (sample.right || sample.x > threshold(right)) result |= right;
    if (sample.a) result |= jump;
    if (sample.fire || sample.trigger > ((last & fire) ? 20 : 30)) result |= fire;
    if (sample.previous) result |= previous_weapon;
    if (sample.next) result |= next_weapon;
    if (sample.start) result |= pause;
    if (sample.back) result |= back;
    if (sample.b) result |= cancel;
    return result;
}

scan_code navigation(unsigned int buttons)
{
    if (buttons & up) return scan_code::KEY_UP;
    if (buttons & down) return scan_code::KEY_DOWN;
    if (buttons & left) return scan_code::KEY_LEFT;
    if (buttons & right) return scan_code::KEY_RIGHT;
    return scan_code::NONE;
}
}

GamepadSnapshot read_gamepad()
{
    static int active = -1;
    static GamepadInput::Clock::time_point retry_at {};
    const auto now = GamepadInput::Clock::now();
    if (active < 0 && now < retry_at) return {};

    XINPUT_STATE state {};
    const auto read = [&state](int slot) {
        const auto result = XInputGetState(slot, &state);
        if (result != ERROR_SUCCESS && result != ERROR_DEVICE_NOT_CONNECTED) {
            throw std::system_error(result, std::system_category(), "Cannot read Xbox controller");
        }
        return result == ERROR_SUCCESS;
    };
    if (active >= 0 && !read(active)) {
        std::fprintf(stderr, "Gamepad disconnected; keyboard controls remain available.\n");
        active = -1;
        retry_at = now + std::chrono::milliseconds(500);
        return {};
    }
    if (active < 0) {
        for (int slot = 0; slot < XUSER_MAX_COUNT; ++slot) {
            if (read(slot)) {
                active = slot;
                std::fprintf(stderr, "Gamepad connected (Xbox slot %d).\n", slot + 1);
                break;
            }
        }
        if (active < 0) {
            retry_at = now + std::chrono::milliseconds(500);
            return {};
        }
    }

    const auto& pad = state.Gamepad;
    const auto held = [&pad](WORD button) { return (pad.wButtons & button) != 0; };
    return {active, pad.sThumbLX, pad.sThumbLY, pad.bRightTrigger,
        held(XINPUT_GAMEPAD_DPAD_UP), held(XINPUT_GAMEPAD_DPAD_DOWN),
        held(XINPUT_GAMEPAD_DPAD_LEFT), held(XINPUT_GAMEPAD_DPAD_RIGHT),
        held(XINPUT_GAMEPAD_A), held(XINPUT_GAMEPAD_B), held(XINPUT_GAMEPAD_X),
        held(XINPUT_GAMEPAD_LEFT_SHOULDER), held(XINPUT_GAMEPAD_RIGHT_SHOULDER),
        held(XINPUT_GAMEPAD_START), held(XINPUT_GAMEPAD_BACK)};
}

void GamepadInput::poll(bool focused)
{
    const auto now = Clock::now();
    if (now >= poll_at) {
        update(reader(), focused, now);
        poll_at = now + std::chrono::milliseconds(8);
    } else if (!focused) {
        clear_events();
    }
}

void GamepadInput::update(const GamepadSnapshot& sample, bool focused, Clock::time_point now)
{
    const bool changed = controller != sample.controller;
    controller = sample.controller;
    raw = controller >= 0 ? buttons(sample, changed ? 0 : raw) : 0;
    if (!focused || changed || controller < 0) {
        clear_events();
        return;
    }
    blocked &= raw;
    const auto current = raw & ~blocked;
    const auto edges = current & ~previous;
    previous = current;
    pressed |= edges & (urban::previous_weapon | urban::next_weapon | urban::pause | urban::back);
    held = {bool(current & up), bool(current & down), bool(current & left), bool(current & right),
        bool(current & jump), bool(current & fire)};

    const auto next_direction = navigation(current);
    if (edges & (cancel | urban::back)) menu = scan_code::KEY_ESC;
    else if (edges & (jump | urban::pause)) menu = scan_code::KEY_ENTER;
    else if (next_direction != scan_code::NONE &&
        (next_direction != direction || now >= repeat_at)) {
        menu = next_direction;
        repeat_at = now + std::chrono::milliseconds(next_direction != direction ? 350 : 120);
    }
    direction = next_direction;
}

void GamepadInput::clear_events()
{
    held = {};
    pressed = previous = 0;
    blocked = raw;
    menu = direction = scan_code::NONE;
}

bool GamepadInput::take(unsigned int button)
{
    const bool result = (pressed & button) != 0;
    pressed &= ~button;
    return result;
}

bool GamepadInput::next_weapon() { return take(urban::next_weapon); }
bool GamepadInput::previous_weapon() { return take(urban::previous_weapon); }
bool GamepadInput::pause() { return take(urban::pause); }
bool GamepadInput::back() { return take(urban::back); }
scan_code GamepadInput::take_menu_key() { return std::exchange(menu, scan_code::NONE); }

GamepadInput& gamepad()
{
    static GamepadInput input;
    return input;
}
}
