#pragma once

#include "keyinfo.h"
#include <chrono>
#include <cstdint>

namespace urban {
struct GamepadSnapshot {
    int controller = -1;
    std::int16_t x = 0, y = 0;
    std::uint8_t trigger = 0;
    bool up = false, down = false, left = false, right = false;
    bool a = false, b = false, fire = false;
    bool previous = false, next = false, start = false, back = false;
};

struct GamepadControls {
    bool up = false, down = false, left = false, right = false;
    bool jump = false, fire = false;
};

GamepadSnapshot read_gamepad();

class GamepadInput {
public:
    using Clock = std::chrono::steady_clock;
    using Reader = GamepadSnapshot (*)();
    explicit GamepadInput(Reader reader = read_gamepad) : reader(reader) {}

    void poll(bool focused);
    void update(const GamepadSnapshot& sample, bool focused, Clock::time_point now);
    void clear_events();
    const GamepadControls& controls() const { return held; }
    bool connected() const { return controller >= 0; }
    bool next_weapon();
    bool previous_weapon();
    bool pause();
    bool back();
    scan_code menu_key() const { return menu; }
    scan_code take_menu_key();

private:
    bool take(unsigned int button);
    Reader reader;
    GamepadControls held;
    int controller = -1;
    unsigned int raw = 0, previous = 0, blocked = 0, pressed = 0;
    scan_code menu = scan_code::NONE, direction = scan_code::NONE;
    Clock::time_point repeat_at {}, poll_at {};
};

GamepadInput& gamepad();
}
