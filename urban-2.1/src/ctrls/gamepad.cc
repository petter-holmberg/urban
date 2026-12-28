#include "ctrls.h"
#include "gamepad.h"

bool Gamepad_ctrl::up() { return Keyboard_ctrl::up() || urban::gamepad().controls().up; }
bool Gamepad_ctrl::down() { return Keyboard_ctrl::down() || urban::gamepad().controls().down; }
bool Gamepad_ctrl::left() { return Keyboard_ctrl::left() || urban::gamepad().controls().left; }
bool Gamepad_ctrl::right() { return Keyboard_ctrl::right() || urban::gamepad().controls().right; }
bool Gamepad_ctrl::jump() { return Keyboard_ctrl::jump() || urban::gamepad().controls().jump; }
bool Gamepad_ctrl::fire() { return Keyboard_ctrl::fire() || urban::gamepad().controls().fire; }
bool Gamepad_ctrl::next_weapon()
{
    const bool pressed = urban::gamepad().next_weapon();
    return Keyboard_ctrl::next_weapon() || pressed;
}
bool Gamepad_ctrl::prev_weapon()
{
    const bool pressed = urban::gamepad().previous_weapon();
    return Keyboard_ctrl::prev_weapon() || pressed;
}
