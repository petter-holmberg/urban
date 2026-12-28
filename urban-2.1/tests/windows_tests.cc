#include "config.h"
#include "datfile.h"
#include "frame_pacer.h"
#include "game.h"
#include "gamepad.h"
#include "object2.h"
#include "editor.h"
#include "urbfont.h"
#include "paths.h"
#include "text.h"

#include <Windows.h>
#include <ShlObj.h>
#include <SFML/OpenGL.hpp>
#include <algorithm>
#include <array>
#include <cstring>
#include <iostream>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <vector>
#pragma comment(lib, "opengl32.lib")
#ifdef _DEBUG
#include <crtdbg.h>
#endif

extern Config* config;
extern sf::RenderWindow* window;
void close_gfx();

static void require(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

static sf::Image capture_screen()
{
    sf::Texture capture;
    require(capture.create(window->getSize().x, window->getSize().y), "Cannot capture game output");
    require(window->setActive(), "Cannot activate the game's OpenGL context");
    // After display() swaps buffers, only the front buffer contains the presented frame.
    glReadBuffer(GL_FRONT);
    capture.update(*window);
    glReadBuffer(GL_BACK);
    return capture.copyToImage();
}

static void test_user_files()
{
    PWSTR folder = nullptr;
    require(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &folder)), "Known Folder lookup");
    const auto expected = std::filesystem::path(folder) / L"Urban";
    CoTaskMemFree(folder);
    require(urban::user_directory() == expected, "User files must live under LocalAppData\\Urban");
    require(urban::user_directory() != urban::asset_directory(), "Writable data must be separate from assets");

    const auto name = "port-test-" + std::to_string(GetCurrentProcessId()) + ".dat";
    const auto path = urban::user_directory() / name;
    require(!std::filesystem::exists(path), "Test must not overwrite an existing file");
    try {
        std::array<unsigned char, sizeof(SaveGameData) * 5> input {}, output {};
        for (size_t i = 0; i < input.size(); ++i) {
            input[i] = static_cast<unsigned char>(i);
        }
        require(!urban::read_user_file(name.c_str(), output.data(), output.size()), "Missing config must retain defaults");
        urban::write_user_file(name.c_str(), input.data(), input.size());
        require(urban::read_user_file(name.c_str(), output.data(), output.size()) && input == output,
            "Binary saves must round-trip without text-mode translation");
        bool rejected = false;
        try {
            urban::read_user_file(name.c_str(), output.data(), output.size() - 1);
        } catch (const std::runtime_error&) {
            rejected = true;
        }
        require(rejected, "Incorrect user file sizes must be reported");
        std::filesystem::resize_file(path, 1);
        rejected = false;
        try {
            urban::read_user_file(name.c_str(), output.data(), output.size());
        } catch (const std::runtime_error&) {
            rejected = true;
        }
        require(rejected, "Truncated user files must be reported");
    } catch (...) {
        std::filesystem::remove(path);
        throw;
    }
    std::filesystem::remove(path);
}

struct EditorTestDirectory {
    std::filesystem::path path = urban::user_directory() / ("editor-test-" + std::to_string(GetCurrentProcessId()));
    EditorTestDirectory() { require(std::filesystem::create_directory(path), "Editor test directory already exists"); }
    ~EditorTestDirectory()
    {
        std::error_code error;
        std::filesystem::remove_all(path, error);
        if (error) std::cerr << "Cannot clean up editor test directory: " << error.message() << '\n';
    }
};

static std::string read_text_file(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    require(input.good(), "Cannot read test map");
    return { std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>() };
}

static void write_text_file(const std::filesystem::path& path, const std::string& contents)
{
    std::ofstream output(path, std::ios::binary);
    output.exceptions(std::ios::badbit | std::ios::failbit);
    output << contents;
    output.close();
}

static void test_control_settings()
{
    EditorTestDirectory directory;
    Config settings(directory.path);
    require(settings.ctrl_type == CONTROLLER_KEYBOARD, "Old/missing settings must default to keyboard");
    settings.keyconf.key_fire = scan_code::KEY_C;
    settings.Save();
    const auto legacy = urban::read_binary_file(directory.path / L"ctrl.dat");
    require(legacy.size() == 32, "The legacy keyboard record must remain 32 bytes");
    std::filesystem::remove(directory.path / L"control-mode.dat");
    Config old(directory.path);
    require(old.ctrl_type == CONTROLLER_KEYBOARD && old.keyconf.key_fire == scan_code::KEY_C,
        "Legacy keyboard settings without a mode file must still load");
    old.ctrl_type = CONTROLLER_GAMEPAD;
    old.Save();
    Config gamepad(directory.path);
    require(gamepad.ctrl_type == CONTROLLER_GAMEPAD && gamepad.keyconf.key_fire == scan_code::KEY_C &&
        urban::read_binary_file(directory.path / L"ctrl.dat") == legacy,
        "Selected gamepad mode must persist without changing keyboard bindings");
    gamepad.ctrl_type = CONTROLLER_KEYBOARD;
    gamepad.Save();
    require(Config(directory.path).ctrl_type == CONTROLLER_KEYBOARD, "Switching back to keyboard must persist");
    write_text_file(directory.path / L"control-mode.dat", "bad");
    bool rejected = false;
    try { Config invalid(directory.path); } catch (const std::exception&) { rejected = true; }
    require(rejected, "Truncated mode settings must be reported");
    write_text_file(directory.path / L"control-mode.dat", "oops");
    rejected = false;
    try { Config invalid(directory.path); } catch (const std::exception&) { rejected = true; }
    require(rejected, "Unknown control modes must be reported");
}

static void test_gamepad_input()
{
    using namespace std::chrono_literals;
    urban::GamepadInput input;
    urban::GamepadSnapshot sample;
    auto now = urban::GamepadInput::Clock::time_point {};
    const auto update = [&] { input.update(sample, true, now += 16ms); };
    sample.controller = 0;
    update();
    sample.x = 8999;
    sample.y = -8999;
    sample.trigger = 30;
    update();
    require(!input.controls().right && !input.controls().down && !input.controls().fire,
        "Stick drift and trigger noise must stay inside the dead zones");
    sample.x = 10000;
    sample.y = -10000;
    sample.trigger = 31;
    update();
    require(input.controls().right && input.controls().down && input.controls().fire,
        "Stick diagonals and right-trigger fire must be held actions");
    sample.x = 8000;
    sample.y = -8000;
    sample.trigger = 21;
    update();
    require(input.controls().right && input.controls().down && input.controls().fire,
        "Analog controls must retain their hysteresis");
    sample.x = 6999;
    sample.y = -6999;
    sample.trigger = 20;
    update();
    require(!input.controls().right && !input.controls().down && !input.controls().fire,
        "Returning inside the release dead zones must stop movement/fire");

    sample = {.controller = 0, .up = true, .left = true, .a = true, .fire = true, .next = true};
    update();
    require(input.controls().up && input.controls().left && input.controls().jump && input.controls().fire,
        "D-pad, A and X mappings must work");
    require(input.next_weapon() && !input.next_weapon(), "A bumper press must select just one weapon");
    require(input.take_menu_key() == scan_code::KEY_ENTER, "A must confirm menus");
    update();
    require(!input.next_weapon() && input.controls().jump && input.controls().fire,
        "Holding a bumper must not cycle weapons, but jump/fire must remain held");
    sample.next = false;
    sample.previous = true;
    update();
    require(input.previous_weapon() && !input.previous_weapon(), "LB must select the previous weapon once");

    sample = {.controller = 0};
    update();
    input.clear_events();
    sample.down = true;
    update();
    require(input.take_menu_key() == scan_code::KEY_DOWN, "D-pad must navigate immediately");
    const auto started = now;
    input.update(sample, true, started + 349ms);
    require(input.take_menu_key() == scan_code::NONE, "Menu repeat must wait for its initial delay");
    input.update(sample, true, started + 350ms);
    require(input.take_menu_key() == scan_code::KEY_DOWN, "Held menu direction must repeat after 350 ms");
    input.update(sample, true, started + 469ms);
    require(input.take_menu_key() == scan_code::NONE, "Subsequent menu repeats must wait 120 ms");
    input.update(sample, true, started + 470ms);
    require(input.take_menu_key() == scan_code::KEY_DOWN, "Held menu direction must keep repeating");
    now = started + 470ms;
    input.clear_events();
    update();
    require(input.take_menu_key() == scan_code::NONE, "Entering a new screen must suppress held controls");
    sample = {.controller = 0};
    update();
    sample.start = true;
    update();
    require(input.pause() && !input.pause() && input.take_menu_key() == scan_code::KEY_ENTER,
        "Start must pause once, or confirm a menu");
    update();
    require(!input.pause() && input.take_menu_key() == scan_code::NONE, "Held Start must not resume immediately");
    sample = {.controller = 0, .b = true};
    update();
    require(input.take_menu_key() == scan_code::KEY_ESC && !input.back(), "B must back out of menus, not quit a level");
    sample = {.controller = 0, .back = true};
    update();
    require(input.back() && !input.back(), "View must leave a level once per press");

    sample = {.controller = 0, .right = true, .a = true, .fire = true, .next = true};
    update();
    input.update(sample, false, now += 16ms);
    require(!input.controls().right && !input.controls().fire && !input.next_weapon(),
        "Focus loss must clear held and queued gameplay controls");
    update();
    require(!input.controls().jump && input.take_menu_key() == scan_code::NONE,
        "Regaining focus must not activate held buttons");
    sample = {.controller = 0};
    update();
    sample.a = true;
    update();
    require(input.controls().jump, "A fresh press after focus returns must work");
    sample = {};
    update();
    require(!input.connected() && !input.controls().jump && input.take_menu_key() == scan_code::NONE,
        "Disconnect must clear held controls and queued menu events");
    sample = {.controller = 2, .a = true, .next = true};
    update();
    require(input.connected() && !input.controls().jump && !input.next_weapon(),
        "Reconnect on another slot must suppress held buttons");
    sample = {.controller = 2};
    update();
    sample.next = true;
    update();
    require(input.next_weapon(), "Controls must recover after reconnect and release");

    EditorTestDirectory directory;
    Config settings(directory.path);
    settings.keyconf.key_fire = scan_code::KEY_C;
    struct ResetInput {
        ~ResetInput() { config = nullptr; keyboard_reset(); urban::gamepad() = urban::GamepadInput(); }
    } reset;
    config = &settings;
    urban::gamepad() = urban::GamepadInput();
    sample = {.controller = 0};
    urban::gamepad().update(sample, true, now);
    sample.right = sample.fire = true;
    urban::gamepad().update(sample, true, now += 16ms);
    Keyboard_ctrl keyboard;
    Gamepad_ctrl pad;
    require(pad.right() && pad.fire() && !keyboard.right() && !keyboard.fire(),
        "Gamepad selection must add pad input without changing keyboard-only controls");
    urban::gamepad().update({}, true, now += 16ms);
    key[static_cast<size_t>(scan_code::KEY_C)] = true;
    key[static_cast<size_t>(scan_code::KEY_LEFT)] = true;
    key[static_cast<size_t>(scan_code::KEY_2)] = true;
    require(pad.fire() && pad.left() && pad.weapon2(),
        "Configured keyboard controls and direct weapon selection must work without a controller");
    std::cout << "Simulated Xbox mappings, dead zones, edge/repeat behavior, focus, hotplug and keyboard fallback passed.\n";
}

static urban::GamepadInput::Clock::time_point menu_script_start;
static const char* menu_screenshot = nullptr;
static urban::GamepadSnapshot menu_script()
{
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        urban::GamepadInput::Clock::now() - menu_script_start).count();
    if (ms > 9000) throw std::runtime_error("Simulated controller menu navigation timed out (check window focus)");
    if (menu_screenshot && ms >= 3750 && ms < 3900) {
        const auto capture_start = urban::GamepadInput::Clock::now();
        require(capture_screen().saveToFile(menu_screenshot), "Cannot capture the controller options menu");
        // Encoding a PNG must not skip the next scripted button press.
        menu_script_start += urban::GamepadInput::Clock::now() - capture_start;
        menu_screenshot = nullptr;
    }
    urban::GamepadSnapshot sample {.controller = 0};
    sample.a = (ms >= 1200 && ms < 1350) || (ms >= 2600 && ms < 2750);
    sample.down = ms >= 2400 && ms < 2500;
    sample.b = (ms >= 3900 && ms < 4050) || (ms >= 5300 && ms < 5450);
    return sample;
}

static urban::GamepadSnapshot binding_script()
{
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        urban::GamepadInput::Clock::now() - menu_script_start).count();
    if (ms > 2000) throw std::runtime_error("Gamepad could not cancel the keyboard binding prompt");
    urban::GamepadSnapshot sample {.controller = 0};
    sample.a = ms >= 100 && ms < 200;
    sample.b = ms >= 300;
    return sample;
}

static void test_gamepad_menus(const char* screenshot)
{
    EditorTestDirectory directory;
    Config settings(directory.path);
    struct Cleanup {
        ~Cleanup() { config = nullptr; urban::gamepad() = urban::GamepadInput(); close_gfx(); }
    } cleanup;
    config = &settings;
    set_gfx_mode(GFX_WINDOWED, 320, 240, 0, 0);
    menu_script_start = urban::GamepadInput::Clock::now();
    menu_screenshot = screenshot;
    urban::gamepad() = urban::GamepadInput(menu_script);
    settings.Start();
    require(settings.ctrl_type == CONTROLLER_GAMEPAD &&
        Config(directory.path).ctrl_type == CONTROLLER_GAMEPAD,
        "Controller-only config navigation must select and persist gamepad mode");
    require(!menu_screenshot, "Controller options menu screenshot was not captured");
    menu_script_start = urban::GamepadInput::Clock::now();
    urban::gamepad() = urban::GamepadInput(binding_script);
    clear_keybuf();
    require(readkey(false) == scan_code::KEY_ESC,
        "Gamepad confirmation must not become a key binding, but B must cancel");
    std::cout << "Simulated controller CONFIG/CONTROLS selection, confirm, back and saved mode passed." << std::endl;
}

struct GameplayInputScript {
    urban::GamepadInput::Clock::time_point start {};
    int start_x = 0, pause_x = 0;
    bool moved = false, jumped = false, selected_next = false, fired = false, selected_previous = false;
    bool paused = false, resumed = false;
};
static GameplayInputScript gameplay_script;

static urban::GamepadSnapshot game_script()
{
    urban::GamepadSnapshot sample {.controller = 0};
    if (!engine || !engine->player) return sample;
    auto& script = gameplay_script;
    const auto now = urban::GamepadInput::Clock::now();
    const auto* player = dynamic_cast<player_o*>(engine->player);
    if (script.start == urban::GamepadInput::Clock::time_point {}) {
        script.start = now;
        script.start_x = player->GetX();
    }
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - script.start).count();
    if (ms > 9000) throw std::runtime_error("Simulated controller gameplay timed out (check window focus)");
    sample.x = ms >= 1300 && ms < 1900 ? 16000 : 0;
    sample.a = (ms >= 100 && ms < 250) || (ms >= 1450 && ms < 1600);
    sample.next = ms >= 2100 && ms < 2400;
    sample.trigger = ms >= 2600 && ms < 3100 ? 180 : 0;
    sample.previous = ms >= 3300 && ms < 3500;
    sample.left = ms >= 3500 && ms < 4000;
    sample.start = (ms >= 3700 && ms < 3850) || (ms >= 4600 && ms < 4750);
    sample.back = ms >= 5500;
    if (ms >= 1400 && ms < 2000) {
        script.moved |= player->GetX() > script.start_x;
        script.jumped |= player->GetSpeedY() < 0;
    }
    if (ms >= 2200 && ms < 2500) {
        require(player->GetWeapon() == SHOTGUN, "Holding RB must not skip through available weapons");
        script.selected_next = true;
    }
    if (ms >= 2800 && ms < 3200) script.fired |= player->GetAmmo(SHOTGUN) < 200;
    if (ms >= 3400 && ms < 3600) script.selected_previous |= player->GetWeapon() == ICEMAKER;
    if (ms >= 4050 && ms < 4550) {
        if (!script.paused) {
            script.pause_x = player->GetX();
            require(player->GetSpeedX() != 0, "Pause test must freeze a moving player");
            script.paused = true;
        }
        require(player->GetX() == script.pause_x && player->GetSpeedX() != 0,
            "The player must stay frozen until Start is pressed again");
    }
    if (ms >= 4900 && ms < 5200) script.resumed |= player->GetX() != script.pause_x;
    return sample;
}

static void test_gamepad_gameplay()
{
    EditorTestDirectory directory;
    Config settings(directory.path);
    settings.ctrl_type = CONTROLLER_GAMEPAD;
    config = &settings;
    struct Cleanup {
        ~Cleanup() { engine = nullptr; config = nullptr; urban::gamepad() = urban::GamepadInput(); close_gfx(); }
    } cleanup;
    auto game = std::make_unique<Engine>();
    engine = game.get();
    set_gfx_mode(GFX_WINDOWED, 320, 240, 0, 0);
    gameplay_script = {};
    urban::gamepad() = urban::GamepadInput(game_script);
    PlayerData player = DefaultPData;
    player.weapon_avail[FLAME_THROWER] = player.weapon_avail[ICEMAKER] = 1;
    player.weapon_ammo[SHOTGUN] = 200;
    player.weapon_ammo[FLAME_THROWER] = player.weapon_ammo[ICEMAKER] = 200;
    require(game->play_level("gamemaps/level11.map", &player) == 0, "View must return from gameplay");
    const auto& result = gameplay_script;
    require(result.moved, "Left stick did not move the player");
    require(result.jumped, "A did not make the player jump");
    require(result.selected_next && result.selected_previous, "Bumpers did not change weapons");
    require(result.fired, "Right trigger did not fire");
    require(result.paused && result.resumed, "Start did not pause and resume the player");
    std::cout << "Simulated controller movement, jump, firing, single weapon changes, pause/resume and View exit passed." << std::endl;
}

struct EngineTestAccess {
    template <typename T>
    static size_t owned(const Engine& game)
    {
        return std::count_if(game.owned_objects.begin(), game.owned_objects.end(),
            [](const auto& entry) { return dynamic_cast<T*>(entry.first) != nullptr; });
    }
    template <typename T>
    static size_t decorations(const Engine& game, const UrbanBitmap* excluded_image = nullptr)
    {
        return std::count_if(game.dekorations.begin(), game.dekorations.end(),
            [=](const Object* object) { return dynamic_cast<const T*>(object) != nullptr
                && (!excluded_image || object->GetImage() != excluded_image); });
    }
};

static void make_corpse_scene(Map& scene)
{
    scene.NewLevel(24, 12);
    for (int layer = 0; layer < 3; ++layer) {
        for (int y = 7; y < scene.GetHeight(); ++y) {
            for (int x = 0; x < scene.GetWidth(); ++x) scene.SetBG(x, y, layer, 1);
        }
    }
    scene.SetObj(0, 7, 2, TYPE_PLAYER);
}

class DeathTestHit : public Object {
public:
    DeathTestHit(int kind, int damage) : Object(175, 168, 40)
    {
        me = kind;
        friends = FRIEND_PLAYER;
        enemies = ~FRIEND_PLAYER;
        strength = damage;
    }
};

static void test_death_paths()
{
    EditorTestDirectory directory;
    Config settings(directory.path);
    config = &settings;
    struct Cleanup { ~Cleanup() { engine = nullptr; config = nullptr; } } cleanup;
    auto game = std::make_unique<Engine>();
    engine = game.get();
    make_corpse_scene(game->map);
    const auto reset = [&] {
        game->NewGame();
        game->player = game->create_object(std::make_unique<Object>(0, 168, 40));
        srandom(12345);
    };
    const auto verify_remains = [&](Object& enemy, Object& hit) {
        enemy.Collision(&hit);
        require(EngineTestAccess::owned<bodyparts_o>(*game) > 0,
            "Lethal hit removed an enemy without spawning body parts");
        require(enemy.update() == DELETE_ME, "Dismembered enemy must leave the active list");
    };
    DeathTestHit explosion(FRIEND_EXPLOSION, 100);
    const auto explosion_case = [&]<typename Enemy>() {
        reset();
        Enemy enemy(175, 168, 40);
        verify_remains(enemy, explosion);
        const auto count = EngineTestAccess::owned<bodyparts_o>(*game);
        enemy.Collision(&explosion);
        require(EngineTestAccess::owned<bodyparts_o>(*game) == count,
            "Repeated collision with a dead enemy must not duplicate remains");
    };
    explosion_case.operator()<Crycheck_o>();
    explosion_case.operator()<DrGreen_o>();
    explosion_case.operator()<Einstein_o>();
    explosion_case.operator()<scientist_o>();

    for (const int kind : {FRIEND_HS_BULLET, FRIEND_PLASMA}) {
        reset();
        Crycheck_o enemy(175, 168, 40);
        DeathTestHit hit(kind, 1);
        enemy.Collision(&hit);
        require(EngineTestAccess::owned<bodyparts_o>(*game) == 0,
            "First inspector hit must start collapse, not dismemberment");
        verify_remains(enemy, hit);
    }
    reset();
    DrGreen_o doctor(175, 168, 40);
    DeathTestHit bullet(FRIEND_HS_BULLET, 1);
    doctor.Collision(&bullet);
    verify_remains(doctor, bullet);
    reset();
    DrGreen_o plasma_doctor(175, 168, 40);
    DeathTestHit plasma(FRIEND_PLASMA, 100);
    verify_remains(plasma_doctor, plasma);

    reset();
    auto corpse = std::make_unique<Crycheck_o>(175, 168, 40);
    auto* inspector = corpse.get();
    game->create_object(std::move(corpse));
    inspector->Collision(&bullet);
    for (int frame = 0; frame < 40; ++frame)
        require(inspector->update() == 0, "A collapsed inspector must wait for the finishing hit");
    inspector->Collision(&bullet);
    int result = 0;
    for (int frame = 0; frame < 80 && result == 0; ++frame) result = inspector->update();
    require(result == REMOVE_ME && EngineTestAccess::decorations<Crycheck_o>(*game) == 1
            && EngineTestAccess::owned<Crycheck_o>(*game) == 1
            && EngineTestAccess::owned<bodyparts_o>(*game) == 0,
        "A delayed finishing shot must preserve the ordinary intact corpse");

    for (const int kind : {FRIEND_FIREBALL, FRIEND_BEAM, FRIEND_ICEBALL}) {
        reset();
        Crycheck_o enemy(175, 168, 40);
        DeathTestHit hit(kind, 100);
        enemy.Collision(&hit);
        require(EngineTestAccess::owned<bodyparts_o>(*game) == 0,
            "Fire and ice deaths must not also create dismemberment");
        require(kind == FRIEND_ICEBALL ? EngineTestAccess::owned<FrosenBody_o>(*game) == 1
                                      : EngineTestAccess::owned<BurningBody_o>(*game) == 1,
            "Fire and ice deaths must keep their intended replacement body");
    }
    std::cout << "Death paths passed: four explosion victims, rapid bullet/plasma hits, "
                 "doctor plasma, intact inspector corpse, fire/beam/ice replacements." << std::endl;
}

struct CorpseRecording {
    std::ofstream pixels, events;
    urban::GamepadInput::Clock::time_point start {};
    int hits = 0, frames = 0;
    size_t remains = 0;
    UrbanBitmap* shell_image = nullptr;
    bool spawned = false, removed = false;
};
static CorpseRecording* corpse_recording = nullptr;

class StationaryInspector : public Crycheck_o {
public:
    StationaryInspector(int x, int y, int z) : Crycheck_o(x, y, z)
    {
        // Keep only the pre-hit AI idle; death/collision/rendering use the real implementation.
        state = 1;
        counter = 100000;
    }
    void Collision(Object* other) override
    {
        if (other->GetWho() == FRIEND_HS_BULLET) {
            ++corpse_recording->hits;
            corpse_recording->events << "bullet " << corpse_recording->hits << " state_before=" << state;
        }
        Crycheck_o::Collision(other);
        if (other->GetWho() == FRIEND_HS_BULLET) {
            corpse_recording->events << " state_after=" << state << '\n';
        }
    }
    int update() override
    {
        const auto result = Crycheck_o::update();
        if (result < 0 && !corpse_recording->removed) {
            corpse_recording->removed = true;
            corpse_recording->events << "removed=" << result << " state=" << state << '\n';
        }
        return result;
    }
};

static urban::GamepadSnapshot corpse_script()
{
    auto& recording = *corpse_recording;
    urban::GamepadSnapshot input {.controller = 0};
    if (!engine || !engine->player) return input;
    if (!recording.spawned) {
        srandom(12345);
        engine->create_object(std::make_unique<StationaryInspector>(175, 7 * TILE_SIDE_HEIGHT, 40));
        PALETTE palette;
        // Shell casings share the bodyparts_o class but are not enemy remains.
        recording.shell_image = icache.GetImage("soldier/hylsa1.pcx", palette);
        recording.spawned = true;
        recording.start = urban::GamepadInput::Clock::now();
    }
    const auto elapsed = urban::GamepadInput::Clock::now() - recording.start;
    input.fire = elapsed >= std::chrono::seconds(2) && recording.hits < 2;
    input.back = elapsed >= std::chrono::seconds(8);
    if (elapsed >= std::chrono::seconds(7))
        recording.remains = EngineTestAccess::decorations<bodyparts_o>(*engine, recording.shell_image);
    if (elapsed >= std::chrono::seconds(1) && elapsed < std::chrono::seconds(8)) {
        std::array<unsigned char, SCREEN_WIDTH * SCREEN_HEIGHT * 3> rgb;
        for (int y = 0; y < SCREEN_HEIGHT; ++y) {
            for (int x = 0; x < SCREEN_WIDTH; ++x) {
                const auto color = screen->pal[static_cast<unsigned char>(screen->line[y][x])];
                const auto offset = (y * SCREEN_WIDTH + x) * 3;
                rgb[offset] = color.r;
                rgb[offset + 1] = color.g;
                rgb[offset + 2] = color.b;
            }
        }
        recording.pixels.write(reinterpret_cast<const char*>(rgb.data()), rgb.size());
        ++recording.frames;
    }
    return input;
}

static void record_corpse_repro(const std::filesystem::path& output)
{
    require(!output.empty(), "Corpse recording requires an output prefix");
    EditorTestDirectory directory;
    Map scene;
    make_corpse_scene(scene);
    const auto map = directory.path / L"corpse-repro.map";
    scene.SaveMap(map);
    Config settings(directory.path);
    settings.ctrl_type = CONTROLLER_GAMEPAD;
    config = &settings;
    CorpseRecording recording;
    recording.pixels.exceptions(std::ios::badbit | std::ios::failbit);
    recording.events.exceptions(std::ios::badbit | std::ios::failbit);
    recording.pixels.open(output.wstring() + L".rgb", std::ios::binary);
    recording.events.open(output.wstring() + L".txt");
    corpse_recording = &recording;
    struct Cleanup {
        ~Cleanup() { engine = nullptr; config = nullptr; corpse_recording = nullptr;
            urban::gamepad() = urban::GamepadInput(); close_gfx(); }
    } cleanup;
    auto game = std::make_unique<Engine>();
    engine = game.get();
    set_gfx_mode(GFX_WINDOWED, 320, 240, 0, 0);
    urban::gamepad() = urban::GamepadInput(corpse_script);
    PlayerData player = DefaultPData;
    require(game->play_level(map, &player) == 0, "Corpse reproduction did not finish normally");
    recording.events << "frames=" << recording.frames << " width=320 height=240 format=rgb24 fps=60\n";
    recording.events << "persistent_body_parts=" << recording.remains << '\n';
    require(recording.hits >= 2 && recording.removed, "Reproduction must hit and remove the inspector");
    require(recording.remains > 0, "Dismembered inspector must leave persistent body parts");
    recording.pixels.close();
    recording.events.close();
    std::cout << "Recorded real game framebuffer: " << recording.frames
        << " frames. Deterministic flat test map, idle inspector, two player-fired bullets; no hardware input or audio capture."
        << std::endl;
}

static void test_editor_maps()
{
    EditorTestDirectory directory;
    const auto path = directory.path / L"map-\u00E5\u6D4B.map";
    const auto copy = directory.path / L"copy.map";
    Map map;
    map.NewLevel(16, 12);
    map.SetBG(1, 2, 0, 3);
    map.SetObj(3, 4, 2, TYPE_SCIENTIST);
    map.SetBackGround(2, 3, 2);
    for (int i = 0; i < MAX_OPTIONS; ++i) {
        map.SetOption(("OPTION" + std::to_string(i) + "=value with spaces").c_str());
    }
    map.SaveMap(path);
    Map loaded;
    loaded.LoadMap(path);
    require(loaded.GetWidth() == 16 && loaded.GetHeight() == 12 &&
        loaded.GetBG(1, 2, 0) == 3 && loaded.GetObj(3, 4, 2) == TYPE_SCIENTIST &&
        loaded.GetBackGround(2, 3) == 2, "Editor map data did not round-trip");
    loaded.SaveMap(copy);
    require(read_text_file(path) == read_text_file(copy), "Saving a map lost data or options");

    auto custom = read_text_file(path);
    custom.insert(custom.find("<SECTION_0>"),
        "<TILES>\n1234 tiles/bricks.pcx\n</TILES>\n<BGTILES>\n42 bakg/1.pcx\n</BGTILES>\n");
    std::ostringstream decoration;
    decoration << "<DEKOR_0>\n";
    for (int y = 0; y < 12; ++y) {
        for (int x = 0; x < 16; ++x) decoration << "1,";
        decoration << '\n';
    }
    decoration << "</DEKOR_0>\n";
    custom.insert(custom.find("<OPTIONS>"), decoration.str());
    write_text_file(path, custom);
    loaded.LoadMap(path);
    require(loaded.GetNumTiles() == map.GetNumTiles() + 1 &&
        loaded.GetTileInfo(loaded.GetNumTiles() - 1) == 0x1234, "Custom tile definitions were not loaded");
    loaded.SaveMap(copy);
    const auto saved = read_text_file(copy);
    require(saved.find("<DEKOR_0>") != std::string::npos && saved.find("42 bakg/1.pcx") != std::string::npos,
        "Saving must preserve inactive layers and custom background definitions");
    loaded.LoadMap(copy);
    loaded.SaveMap(path);
    require(read_text_file(path) == saved, "Custom map definitions did not round-trip");

    for (int kind = 0; kind < 4; ++kind) {
        auto broken = saved;
        if (kind == 0) broken.replace(broken.find("X_SIZE 16"), 9, "X_SIZE -1");
        if (kind == 1) broken.erase(broken.find("END"));
        if (kind == 2) broken.insert(broken.find("<SECTION_0>") + std::strlen("<SECTION_0>\n"), "1,");
        if (kind == 3) broken.insert(broken.find("</OPTIONS>"), "EXCESS=value\n");
        write_text_file(path, broken);
        bool rejected = false;
        try { loaded.LoadMap(path); } catch (const std::runtime_error&) { rejected = true; }
        require(rejected, "Malformed maps must be rejected without overrunning storage");
    }
    write_text_file(path, saved);
    require(SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_READONLY) != 0, "Cannot protect test map");
    bool failed = false;
    try { map.SaveMap(path); } catch (const std::exception&) { failed = true; }
    SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
    require(failed && read_text_file(path) == saved, "Failed save replaced the previous map");
    require(map.GetBackGround(4, 0) == 0 && map.GetBackGround(0, 4) == 0, "Background edge must be clipped");
    std::cout << "Editor map creation, Unicode paths, custom data, malformed input and safe saves passed.\n";
}

static void test_editor_drawing()
{
    UrbanFont labels(SMALL_FONT2);
    std::unique_ptr<UrbanBitmap, decltype(&destroy_bitmap)> label(labels.print("X"), destroy_bitmap);
    const std::string label_text = "XYZ";
    std::unique_ptr<UrbanBitmap, decltype(&destroy_bitmap)> bounded_label(
        labels.print(std::string_view(label_text).substr(0, 1)), destroy_bitmap);
    require(label->w == bounded_label->w && label->h == bounded_label->h &&
        std::equal(label->dat, label->dat + label->stride * label->h, bounded_label->dat),
        "Font rendering must respect the end of a non-null-terminated view");
    require(std::any_of(label->dat, label->dat + label->stride * label->h, [](char pixel) { return pixel != 0; }),
        "Editor font must render letter labels, not only digits");
    std::unique_ptr<UrbanBitmap, decltype(&destroy_bitmap)> bitmap(create_bitmap(4, 4), destroy_bitmap);
    std::unique_ptr<UrbanBitmap, decltype(&destroy_bitmap)> sprite(create_bitmap(2, 2), destroy_bitmap);
    clear_to_color(bitmap.get(), 9);
    xor_mode(1);
    rect(bitmap.get(), 0, 0, 3, 3, 5);
    require(bitmap->dat[0] == 12 && bitmap->dat[5] == 9, "Editor XOR cursor outline did not render");
    rect(bitmap.get(), 0, 0, 3, 3, 5);
    require(std::all_of(bitmap->dat, bitmap->dat + 16, [](char pixel) { return pixel == 9; }),
        "Drawing an XOR cursor twice must restore the image");
    xor_mode(0);
    line(bitmap.get(), -1, -1, 4, 4, 7);
    require(bitmap->dat[0] == 7 && bitmap->dat[5] == 7 && bitmap->dat[15] == 7 && bitmap->dat[1] == 9,
        "Clipped editor line did not render");
    sprite->dat[0] = 0; sprite->dat[1] = 2; sprite->dat[2] = 3; sprite->dat[3] = 4;
    stretch_sprite(bitmap.get(), sprite.get(), -2, -2, 8, 8);
    require(bitmap->dat[0] == 7 && bitmap->dat[2] == 2 && bitmap->dat[8] == 3 && bitmap->dat[10] == 4,
        "Clipped scaled sprites must preserve transparency and nearest-neighbor sampling");
}

static void test_text()
{
    Map map;
    map.SetOption("NAME=first value=ignored\n");
    map.SetOption("NAME=second value");
    map.SetOption("===TIME==\n +12seconds\n");
    map.SetOption("EMPTY==\n");
    map.SetOption("EMPTY=later value");
    map.SetOption("NO_VALUE");
    map.SetOption("===\n");
    map.SetOption(" SPACED = unchanged ");
    const auto first = map.GetOption("NAME");
    require(first == "first value", "Map options must retain first-match and token boundaries");
    for (int i = 0; i < 1000; ++i) {
        const auto repeated = map.GetOption("NAME");
        require(repeated == first && repeated->data() == first->data(),
            "Repeated option lookup must borrow unchanged map storage");
    }
    require(!map.GetOption("missing") && !map.GetOption("EMPTY") && !map.GetOption("NO_VALUE"),
        "Missing option values must remain distinguishable from populated values");
    require(map.GetOption(" SPACED ") == " unchanged " && !map.GetOption("SPACED"),
        "Option lookup must preserve spaces in names and values");
    require(urban::parse_decimal_prefix(*map.GetOption("TIME")) == 12 &&
        urban::parse_decimal_prefix(" \t-42tail") == -42 &&
        urban::parse_decimal_prefix("+-1") == 0 && urban::parse_decimal_prefix("none") == 0 &&
        urban::parse_decimal_prefix("") == 0, "Map TIME must retain legacy decimal-prefix semantics");
    bool rejected = false;
    try { urban::parse_decimal_prefix("99999999999999999"); }
    catch (const std::runtime_error&) { rejected = true; }
    require(rejected, "Out-of-range map integers must be reported");

    std::string text;
    urban::format_to(text, "Score:{:>6}", 42L);
    require(text == "Score:    42", "Score alignment must retain the original field width");
    urban::format_to(text, " {:<10}{:>6}   {}:{}", "Urban", 123, 2, 3);
    require(text == " Urban        123   2:3", "High-score alignment must remain unchanged");
    urban::format_to(text, "Loading {}%", 99);
    require(text == "Loading 99%", "Formatting must replace previous text and retain literal percent signs");
    std::cout << "Map option views, decimal prefixes, bounded font text and display formatting passed.\n";
}

static void test_archive_io()
{
    EditorTestDirectory directory;
    const auto path = directory.path / L"archive-\u00E5\u6D4B.dat";
    header archive_header { 0x5552424E, sizeof(header), 1 };
    dat_entry entry {};
    std::copy_n("item", 5, entry.filename);
    entry.offset = sizeof(header) + sizeof(dat_entry);
    entry.size = 4;
    std::string bytes(reinterpret_cast<const char*>(&archive_header), sizeof(archive_header));
    bytes.append(reinterpret_cast<const char*>(&entry), sizeof(entry));
    bytes.append("A\0\r\n", 4);
    write_text_file(path, bytes);
    {
        datfile archive(path);
        require(archive.load_file_to_memory("item") == std::vector<char>({ 'A', '\0', '\r', '\n' }),
            "Archive streams must preserve binary data and Unicode paths");
        bool rejected = false;
        try { archive.load_file_to_memory("missing"); } catch (const std::runtime_error&) { rejected = true; }
        require(rejected && archive.load_file_to_memory("item").size() == 4,
            "Missing archive entries must report errors without breaking subsequent reads");
    }
    bytes.pop_back();
    write_text_file(path, bytes);
    bool rejected = false;
    try { datfile truncated(path); } catch (const std::runtime_error&) { rejected = true; }
    require(rejected, "Archive entries cannot extend beyond the file");
    rejected = false;
    try { play_memory_fli(std::span<const char>{}, nullptr, 0, nullptr); }
    catch (const std::runtime_error&) { rejected = true; }
    require(rejected, "FLC memory input must carry and enforce its length");
}

static void test_assets()
{
    size_t images = 0, animations = 0;
    for (const char* filename : { "urban.dat", "levels.dat", "intro.dat" }) {
        std::cout << "Checking " << filename << std::endl;
        datfile archive(filename);
        require(archive.GetNumEntries() > 0, "Empty archive");
        for (int i = 0; i < archive.GetNumEntries(); ++i) {
            const auto* entry = &archive.GetEntries()[i];
            const std::string name = entry->filename;
            if (name.ends_with(".pcx")) {
                PALETTE palette;
                auto* image = archive.load_pcx(name, palette);
                require(image && image->w > 0 && image->h > 0, "PCX decode failed");
                destroy_bitmap(image);
                ++images;
            } else if (name.ends_with(".flc")) {
                const auto bytes = archive.load_file_to_memory(name);
                require(bytes.size() >= 128, "FLC data missing");
                const auto* p = reinterpret_cast<const unsigned char*>(bytes.data());
                require(p[4] == 0x12 && p[5] == 0xaf, "FLC signature changed");
                ++animations;
            }
        }
    }
    Map map;
    std::cout << "Loading maps..." << std::endl;
    for (int episode = 1; episode <= 6; ++episode) {
        for (int level = 1; level <= 3; ++level) {
            const auto name = "gamemaps/level" + std::to_string(episode) + std::to_string(level) + ".map";
            require(map.LoadMap(name.c_str()) != 0, "Level decode failed");
            require(map.GetWidth() > 0 && map.GetHeight() > 0, "Level dimensions lost");
        }
    }
    std::cout << "Decoded " << images << " PCX images, checked " << animations << " FLC entries and loaded all 18 levels.\n";
}

static void test_screen_uploads()
{
    PALETTE palette {};
    for (int i = 0; i < 256; ++i) {
        palette[i].r = i % 64;
        palette[i].g = (i / 64) * 16;
        palette[i].b = (i * 5) % 64;
    }
    set_palette(palette);
    std::unique_ptr<UrbanBitmap, decltype(&destroy_bitmap)> source(create_bitmap(327, 245), destroy_bitmap);
    for (int y = 0; y < source->h; ++y) {
        for (int x = 0; x < source->w; ++x) {
            source->dat[y * source->stride + x] = static_cast<char>((x * 7 + y * 13) % 256);
        }
    }
    std::vector<unsigned char> expected(screen->w * screen->h, 197);
    auto verify = [&] {
        const auto image = screen->texture.copyToImage();
        for (int y = 0; y < screen->h; ++y) {
            for (int x = 0; x < screen->w; ++x) {
                const auto index = expected[y * screen->w + x];
                require(static_cast<unsigned char>(screen->dat[y * screen->stride + x]) == index,
                    "Screen blit changed the wrong indexed pixels");
                const auto color = palette[index];
                require(image.getPixel(x, y) == sf::Color(color.r << 2, color.g << 2, color.b << 2),
                    "Batched upload differs from the expected indexed image");
            }
        }
    };
    struct Region { int sx, sy, dx, dy, w, h; };
    for (const bool masked : { false, true }) {
        for (const auto r : { Region { 3, 2, 0, 0, 320, 240 }, Region { 4, 1, 37, 51, 83, 57 },
                 Region { 0, 0, -1, -1, 320, 240 }, Region { 0, 0, 1, 1, 320, 240 } }) {
            clear_to_color(screen, 197);
            std::fill(expected.begin(), expected.end(), 197);
            for (int y = 0; y < screen->h; ++y) {
                for (int x = 0; x < screen->w; ++x) {
                    if (x >= r.dx && x < r.dx + r.w && y >= r.dy && y < r.dy + r.h) {
                        const auto value = static_cast<unsigned char>(
                            source->dat[(r.sy + y - r.dy) * source->stride + r.sx + x - r.dx]);
                        if (!masked || value != 0) {
                            expected[y * screen->w + x] = value;
                        }
                    }
                }
            }
            const auto copy = masked ? masked_blit : blit;
            copy(source.get(), screen, r.sx, r.sy, r.dx, r.dy, r.w, r.h);
            verify();
        }
    }
    // Reusing the buffer must still reconvert every pixel after a palette change.
    for (auto& color : palette) {
        std::swap(color.r, color.g);
    }
    set_palette(palette);
    blit(screen, screen, 0, 0, 0, 0, screen->w, screen->h);
    verify();
    rectfill(screen, 17, 23, 35, 48, 231);
    for (int y = 23; y <= 48; ++y) {
        for (int x = 17; x <= 35; ++x) {
            expected[y * screen->w + x] = 231;
        }
    }
    blit(source.get(), screen, 0, 0, screen->w, screen->h, 3, 3);
    masked_blit(source.get(), screen, 0, 0, -3, -3, 3, 3);
    verify();
}

static void test_graphics(bool windowed = false)
{
    const auto desktop = sf::VideoMode::getDesktopMode();
    const auto size = windowed ? sf::Vector2u(1280, 960) : sf::Vector2u(desktop.width, desktop.height);
    set_gfx_mode(windowed ? GFX_WINDOWED : GFX_MODEX, 320, 240, 0, 0);
    PALETTE palette {};
    palette[1].r = 63;
    set_palette(palette);
    clear_to_color(screen, 1);
    clear_to_color(screen, 1);
    const auto pixel = screen->texture.copyToImage().getPixel(100, 100);
    require(pixel.r == 252 && pixel.g == 0 && pixel.b == 0, "Palette-to-texture conversion failed");
    require(window->isOpen() && window->getSize() == size, "Incorrect display mode dimensions");
    const auto style = GetWindowLongPtrW(window->getSystemHandle(), GWL_STYLE);
    if (windowed) {
        require((style & WS_CAPTION) == WS_CAPTION && (style & WS_SYSMENU) != 0 && (style & WS_THICKFRAME) == 0,
            "Windowed mode must restore the original fixed-size decorated window");
    } else {
        require((style & WS_POPUP) != 0 && (style & WS_CAPTION) == 0, "Fullscreen must not have a title bar");
    }
    const auto bounds = screen->vis.getGlobalBounds();
    require(std::abs(bounds.width / bounds.height - 4.F / 3.F) < .001F, "Display must preserve the 4:3 aspect ratio");
    require(std::abs(bounds.left * 2 + bounds.width - size.x) < 1.F &&
        std::abs(bounds.top * 2 + bounds.height - size.y) < 1.F, "Game image must be centered");
    if (windowed) {
        require(bounds == sf::FloatRect(0, 0, 1280, 960), "Original image must fill the window at 4x scale");
    }
    auto image = capture_screen();
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    // Fullscreen activation is asynchronous; pump events until a frame is presented.
    while (image.getPixel(size.x / 2, size.y / 2) != sf::Color(252, 0, 0) &&
        std::chrono::steady_clock::now() < deadline) {
        keyboard_update();
        rest(10);
        clear_to_color(screen, 1);
        image = capture_screen();
    }
    if (image.getPixel(size.x / 2, size.y / 2) != sf::Color(252, 0, 0)) {
        const auto center = image.getPixel(size.x / 2, size.y / 2);
        std::cerr << "Presentation state: focus=" << window->hasFocus()
                  << ", minimized=" << IsIconic(window->getSystemHandle())
                  << ", foreground=" << (GetForegroundWindow() == window->getSystemHandle())
                  << ", pixel=" << int(center.r) << ',' << int(center.g) << ',' << int(center.b) << '\n';
    }
    require(image.getPixel(size.x / 2, size.y / 2) == sf::Color(252, 0, 0), "Display must present the game image");
    if (bounds.left >= 1.F) {
        require(image.getPixel(0, size.y / 2) == sf::Color::Black, "Side bars must be black");
    }
    if (bounds.top >= 1.F) {
        require(image.getPixel(size.x / 2, 0) == sf::Color::Black, "Top/bottom bars must be black");
    }
    test_screen_uploads();
    datfile intro("intro.dat");
    size_t animations = 0;
    for (int i = 0; i < intro.GetNumEntries(); ++i) {
        const std::string name = intro.GetEntries()[i].filename;
        if (name.ends_with(".flc")) {
            const auto bytes = intro.load_file_to_memory(name);
            require(play_memory_fli(bytes, screen, 0, nullptr) == 0, "FLC playback failed");
            ++animations;
        }
    }
    require(PostMessageW(window->getSystemHandle(), WM_CLOSE, 0, 0) != 0, "Cannot post close event");
    bool closed = false;
    for (int i = 0; i < 100 && !closed; ++i) {
        try {
            keyboard_update();
        } catch (const urban::WindowClosed&) {
            closed = true;
        }
        rest(1);
    }
    require(closed, "Window close must unwind gameplay");
    close_gfx();
    require(sf::VideoMode::getDesktopMode() == desktop, "Exiting the game must preserve the desktop mode");
    std::cout << (windowed ? "Windowed " : "Fullscreen ") << size.x << 'x' << size.y
              << ", aspect ratio, black bars, palette rendering, " << animations << " FLC animations and native close passed.\n";
}

static void test_frame_pacing()
{
    using Clock = std::chrono::steady_clock;
    urban::FramePacer pacer;
    auto start = Clock::now();
    constexpr int frames = 120;
    for (int i = 0; i < frames; ++i) {
        // Simulate CPU work so a relative sleep after every frame cannot pass.
        const auto work_until = Clock::now() + std::chrono::milliseconds(3);
        while (Clock::now() < work_until) {
            std::this_thread::yield();
        }
        pacer.wait();
    }
    const double elapsed = std::chrono::duration<double>(Clock::now() - start).count();
    require(elapsed >= 1.95 && elapsed <= 2.20, "Frame pacing drifted away from 60 Hz");

    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    pacer.wait();
    start = Clock::now();
    for (int i = 0; i < 6; ++i) {
        pacer.wait();
    }
    const double resumed = std::chrono::duration<double>(Clock::now() - start).count();
    require(resumed >= .09 && resumed <= .20, "A long stall must not cause a catch-up burst");
    std::cout << "Deadline pacing: " << frames / elapsed << " FPS with simulated work; stall recovery passed.\n";
}

class LifetimeProbe : public Object {
public:
    explicit LifetimeProbe(int& destroyed) : Object(0, 0, 0), destroyed(destroyed) {}
    ~LifetimeProbe() override { ++destroyed; }
private:
    int& destroyed;
};

static void test_entity_ownership(Engine& game)
{
    int destroyed = 0;
    struct ResetEntities {
        Engine& game;
        ~ResetEntities() { game.NewGame(); }
    } reset {game};
    auto* overlap = game.create_object(std::make_unique<LifetimeProbe>(destroyed));
    game.register_dekoration(overlap);
    game.register_alwaysupdate(overlap);
    require(destroyed == 0, "Registering another list must not replace an entity's owner");
    game.NewGame();
    require(destroyed == 1, "Overlapping update/render lists must destroy each entity exactly once");

    destroyed = 0;
    overlap = game.create_object(std::make_unique<LifetimeProbe>(destroyed));
    game.register_dekoration(overlap);
    for (int i = 0; i < MAX_DEKORATION_OBJECTS; ++i)
        game.create_dekoration(std::make_unique<LifetimeProbe>(destroyed));
    require(destroyed == 1, "Decoration wrap must destroy the evicted overlapping entity");
    Object query(0, 0, 0);
    game.check_collision(&query);
    game.NewGame();
    require(destroyed == MAX_DEKORATION_OBJECTS + 1, "Ring eviction must remove stale aliases");

    destroyed = 0;
    for (int i = 0; i < MAX_OBJECTS; ++i) game.create_object(std::make_unique<LifetimeProbe>(destroyed));
    bool rejected = false;
    try { game.create_object(std::make_unique<LifetimeProbe>(destroyed)); }
    catch (const std::runtime_error&) { rejected = true; }
    require(rejected && destroyed == 1, "A full object list must reject and release its incoming owner");
    game.NewGame();
    require(destroyed == MAX_OBJECTS + 1, "Reset must release every accepted object");

    destroyed = 0;
    for (int i = 0; i <= MAX_EFFECTS_OBJECTS; ++i)
        game.create_effect(std::make_unique<LifetimeProbe>(destroyed));
    require(destroyed == 1, "A discarded effect must not leak");
    game.NewGame();
    require(destroyed == MAX_EFFECTS_OBJECTS + 1, "Effects must each have one owner");
    destroyed = 0;
    for (int i = 0; i <= MAX_OBJECTS; ++i)
        game.create_alwaysupdate(std::make_unique<LifetimeProbe>(destroyed));
    require(destroyed == 1, "A discarded always-update entity must not leak");
    game.NewGame();
    require(destroyed == MAX_OBJECTS + 1, "Always-update reset must release all owners");
    destroyed = 0;
    for (int i = 0; i <= MAX_SHELL_OBJECTS; ++i)
        game.create_shell(std::make_unique<LifetimeProbe>(destroyed));
    require(destroyed == 1, "Shell ring wrap must release its previous occupant");
    game.NewGame();
    require(destroyed == MAX_SHELL_OBJECTS + 1, "Reset must also release shell owners");
    rejected = false;
    try { game.register_dekoration(&query); }
    catch (const std::logic_error&) { rejected = true; }
    require(rejected, "Transfers must not silently adopt borrowed objects");
    std::cout << "Entity overlap, ring eviction, capacity rejection and reset lifetimes passed.\n";
}

static void test_gameplay(const char* screenshot, const std::filesystem::path& level = "gamemaps/level11.map")
{
    Config settings;
    config = &settings;
    auto game = std::make_unique<Engine>();
    engine = game.get();
    test_entity_ownership(*game);
    set_gfx_mode(GFX_MODEX, 320, 240, 0, 0);
    {
        player_o inventory(0, 66, 0);
        inventory.GiveCard(CardType::green);
        inventory.GiveCard(CardType::red);
        require(inventory.HaveCard(CardType::green) && inventory.HaveCard(CardType::red) &&
            !inventory.HaveCard(CardType::blue) && !inventory.HaveCard(CardType::none),
            "Scoped access-card flags must combine without granting unrelated access");
        inventory.MoveTo(0, 66, 0);
        require(!inventory.HaveCard(CardType::green | CardType::red),
            "Moving a player to a new level must clear collected card flags");
    }
    const HWND handle = window->getSystemHandle();
    std::jthread input([handle](std::stop_token stop) {
        for (int tick = 0; tick < 800 && !stop.stop_requested(); ++tick) {
            rest(20);
            if (tick == 350) {
                PostMessageW(handle, WM_KEYDOWN, VK_RIGHT, 1 | (MapVirtualKeyW(VK_RIGHT, MAPVK_VK_TO_VSC) << 16) | (1 << 24));
            }
            if (tick == 400) {
                PostMessageW(handle, WM_KEYUP, VK_RIGHT, 1 | (MapVirtualKeyW(VK_RIGHT, MAPVK_VK_TO_VSC) << 16) | (1 << 24) | (3LL << 30));
            }
            if (tick == 450) {
                PostMessageW(handle, WM_KEYDOWN, VK_ESCAPE, 1 | (MapVirtualKeyW(VK_ESCAPE, MAPVK_VK_TO_VSC) << 16));
            }
        }
        if (!stop.stop_requested()) {
            PostMessageW(handle, WM_CLOSE, 0, 0);
        }
    });
    PlayerData player = DefaultPData;
    require(game->play_level(level, &player) == 0, "Gameplay did not exit through Escape");
    input.request_stop();
    input.join();
    if (screenshot) {
        require(capture_screen().saveToFile(screenshot), "Cannot save gameplay screenshot");
    }
    int destroyed = 0;
    auto* overlap = game->create_object(std::make_unique<LifetimeProbe>(destroyed));
    game->register_dekoration(overlap);
    game->register_alwaysupdate(overlap);
    game.reset();
    require(destroyed == 1, "Shutdown must release an overlapping entity only once");
    engine = nullptr;
    config = nullptr;
    close_gfx();
    std::cout << "First-level gameplay, posted movement/Escape input and audio shutdown passed.\n";
}

static void test_audio()
{
    Config settings;
    config = &settings;
    for (int cycle = 0; cycle < 2; ++cycle) {
        Sound sound;
        require(sound.IsAvailable(), "No WinMM audio device available (audio test cannot pass)");
        size_t modules = 0, samples = 0;
        for (const auto& file : std::filesystem::directory_iterator(urban::asset_directory() / L"snd" / L"modules")) {
            const auto name = "snd/modules/" + file.path().filename().string();
            sound.PlayMusic(name.c_str());
            rest(25);
            sound.StopMusic();
            ++modules;
        }
        for (const auto& file : std::filesystem::directory_iterator(urban::asset_directory() / L"snd" / L"samples")) {
            const auto name = "samples/" + file.path().filename().string();
            sound.LoadSFX(name.c_str());
            sound.PlaySFX(name.c_str());
            rest(10);
            ++samples;
        }
        sound.PlayMusic("snd/modules/nole.xm");
        for (int attempt = 0; attempt < 2; ++attempt) {
            bool rejected = false;
            try { sound.LoadSFX("samples/ownership-test-missing.wav"); }
            catch (const std::exception&) { rejected = true; }
            require(rejected, "A failed sample load must not leave a successful-looking cache entry");
        }
        rest(500);
        std::cout << "WinMM lifecycle " << cycle + 1 << ": loaded/played " << modules
                  << " modules and " << samples << " samples.\n";
    } // Joins the update thread, frees samples/modules, and closes the device.
    config = nullptr;
}

static void test_credits()
{
    extern void showcredits();
    extern UrbanBitmap* _buffer_;
    Config settings;
    config = &settings;
    auto game = std::make_unique<Engine>();
    engine = game.get();
    set_gfx_mode(GFX_WINDOWED, 320, 240, 0, 0);
    const auto handle = window->getSystemHandle();
    for (const int delay : {100, 5000}) {
        clear_keybuf();
        keyboard_reset();
        std::atomic<bool> posted {};
        std::jthread input([&](std::stop_token stop) {
            for (int elapsed = 0; elapsed < delay && !stop.stop_requested(); elapsed += 10) rest(10);
            if (!stop.stop_requested()) {
                posted = PostMessageW(handle, WM_KEYDOWN, VK_ESCAPE,
                    1 | (MapVirtualKeyW(VK_ESCAPE, MAPVK_VK_TO_VSC) << 16)) != 0;
            }
        });
        showcredits();
        input.request_stop();
        input.join();
        require(posted && _buffer_ == nullptr, "Credits early exits must release and clear their frame buffer");
    }
    game.reset();
    engine = nullptr;
    config = nullptr;
    close_gfx();
    std::cout << "Repeated credits entry and early-exit cleanup passed.\n";
}

static void test_editor(const char* screenshot)
{
    EditorTestDirectory directory;
    const auto path = directory.path / L"edited-\u00E5\u6D4B.map";
    Map original;
    original.LoadMap("gamemaps/level11.map");
    original.SaveMap(path);
    set_gfx_mode(GFX_WINDOWED, 320, 240, 0, 0);
    {
        Editor editor;
        const auto handle = window->getSystemHandle();
        std::atomic<int> dialogs_handled {};
        std::jthread input([handle, &dialogs_handled](std::stop_token stop) {
            auto wait = [&](int ms) {
                for (int i = 0; i < ms / 10 && !stop.stop_requested(); ++i) rest(10);
            };
            auto tap = [&](WPARAM key) {
                if (stop.stop_requested()) return;
                const auto scan = MapVirtualKeyW(static_cast<UINT>(key), MAPVK_VK_TO_VSC);
                const auto extended = key == VK_RIGHT || key == VK_DOWN || key == VK_NEXT;
                const LPARAM bits = 1 | (static_cast<LPARAM>(scan) << 16) | (extended ? (1 << 24) : 0);
                PostMessageW(handle, WM_KEYDOWN, key, bits);
                wait(150);
                PostMessageW(handle, WM_KEYUP, key, bits | (3LL << 30));
                wait(150);
            };
            auto cancel_dialog = [&] {
                for (int i = 0; i < 200 && !stop.stop_requested(); ++i) {
                    const auto popup = GetLastActivePopup(handle);
                    if (popup != handle && IsWindowVisible(popup)) {
                        PostMessageW(popup, WM_COMMAND, IDCANCEL, 0);
                        ++dialogs_handled;
                        wait(300);
                        return;
                    }
                    wait(10);
                }
            };
            wait(500);
            for (const WPARAM key : { VK_F1, VK_RIGHT, VK_SPACE, VK_SPACE, VK_NEXT, VK_RIGHT, VK_SPACE,
                     VK_F3, VK_DOWN, VK_SPACE, VK_SPACE, VK_F2, VK_RIGHT, VK_SPACE, VK_SPACE,
                     VK_F6, VK_ADD, VK_F6, VK_F8, VK_ESCAPE }) {
                tap(key);
            }
            tap(VK_ESCAPE);
            cancel_dialog();
            tap(VK_F11);
            cancel_dialog();
            tap(VK_F12);
            tap(VK_F10);
            cancel_dialog();
            tap(VK_ESCAPE);
            wait(5000);
            if (!stop.stop_requested()) PostMessageW(handle, WM_CLOSE, 0, 0);
        });
        editor.EditLevel(path);
        input.request_stop();
        input.join();
        require(dialogs_handled == 3, "Editor close confirmation or file dialogs were not exercised");
        if (screenshot) require(capture_screen().saveToFile(screenshot), "Cannot capture level editor");
    }
    close_gfx();
    Map edited;
    edited.LoadMap(path);
    require(edited.GetBG(0, 0, 0) == 2 && edited.GetBG(1, 0, 1) == 2,
        "Editor tile selection, placement or layer switching failed");
    require(edited.GetObj(1, 0, 1) == TYPE_SCIENTIST && edited.GetBackGround(0, 0) == 2,
        "Editor object/background selection or saving failed");
    std::cout << "Editor selectors, painting, layers, zoom, status, dialog cancellation and F12 save/reload passed.\n";
    test_gameplay(nullptr, path);
}

int main(int argc, char** argv)
{
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    _set_error_mode(_OUT_TO_STDERR);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
#ifdef _DEBUG
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _CrtSetReportHookW2(_CRT_RPTHOOK_INSTALL, [](int, wchar_t* message, int*) -> int {
        std::fwprintf(stderr, L"%ls", message);
        return FALSE;
    });
#endif
    try {
        const std::string mode = argc > 1 ? argv[1] : "--data";
        if (mode == "--data") {
            test_user_files();
            std::cout << "User-file checks passed." << std::endl;
            test_assets();
            test_editor_maps();
            test_editor_drawing();
            test_text();
            test_archive_io();
        } else if (mode == "--graphics") {
            test_graphics();
        } else if (mode == "--windowed-graphics") {
            test_graphics(true);
        } else if (mode == "--audio") {
            test_audio();
        } else if (mode == "--gameplay") {
            test_gameplay(argc > 2 ? argv[2] : nullptr);
        } else if (mode == "--timing") {
            test_frame_pacing();
        } else if (mode == "--editor") {
            test_editor(argc > 2 ? argv[2] : nullptr);
        } else if (mode == "--credits") {
            test_credits();
        } else if (mode == "--input") {
            test_control_settings();
            test_gamepad_input();
            const auto pad = urban::read_gamepad();
            std::cout << "Physical XInput controller: " << (pad.controller >= 0 ? "detected" : "not connected") << '\n';
        } else if (mode == "--gamepad-menus") {
            test_gamepad_menus(argc > 2 ? argv[2] : nullptr);
        } else if (mode == "--gamepad-gameplay") {
            test_gamepad_gameplay();
        } else if (mode == "--corpse-repro") {
            require(argc > 2, "Use --corpse-repro output-prefix");
            record_corpse_repro(argv[2]);
        } else if (mode == "--death-paths") {
            test_death_paths();
        } else {
            throw std::runtime_error("Use --data, --input, --gamepad-menus, --gamepad-gameplay, --death-paths, --corpse-repro output-prefix, --graphics, --windowed-graphics, --audio, --timing, --credits, --editor [screenshot.png] or --gameplay [screenshot.png]");
        }
        std::cout << "PASS " << mode << std::endl;
        return 0;
    } catch (const urban::WindowClosed&) {
        std::cerr << "FAIL: Gameplay timed out or the window was closed during a test.\n";
        close_gfx();
        return 1;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        close_gfx();
        return 1;
    }
}
