/******************************************************************************
    URBAN 2.0
    Copyright (C) 2021  Petter Holmberg (petter.holmberg@usa.net)

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
*****************************************************************************/
/******************************************************************************

    URBAN
    Copyright (C) 1999  Thomas Nyberg and Jonas Borgström

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA

    Contact the authors:
    Snailmail:
    Thomas Nyberg                                       Jonas Borgström
    Brännbergsvägen 21b                                 Bondevägen 6
    92136 Lycksele                                      92332 Storuman
    Sweden                                              Sweden

    or email:

    thomas.nyberg@usa.net                               jonas_b@bitsmart.com
*****************************************************************************/
#include "engine.h"
#include "gamepad.h"
#include "text.h"
#include "allegro.h"
#include "cheat.h"
#include "config.h"
#include "ctrls.h"
#include "frame_pacer.h"
#include "game.h"
#include "icache.h"
#include "object.h"
#include "object2.h"
#include "otypes.h"
#include "sort.h"
#include "urbfont.h"
#include <algorithm>
#include <array>
#include <string>
#include <string_view>

inline constexpr auto LIGHTENING_MAX = 58;
inline constexpr auto LIGHTENING_STEP = 5;

inline constexpr auto FRAMESPERSEC = urban::FramePacer::frames_per_second;
inline constexpr auto SCORE_BOARD_HEIGHT = 61 - (2 * TILE_SIDE_HEIGHT);
inline constexpr auto TRANSPARENT_TILE = 4096;
inline constexpr auto FAKE_TILE = 8192;

inline auto IS_TRANSPARENT(const Map& map, int n)
{
    return map.GetTileInfo((n)-1) & TRANSPARENT_TILE;
}

inline auto IS_FAKE(const Map& map, int n)
{
    return n != 0 && (map.GetTileInfo(n - 1) & FAKE_TILE) != 0;
}

inline constexpr auto SHAKE_DELAY = 50;
inline constexpr auto MSG_FRAME_DELAY = 120;

inline constexpr auto SECONDS_TO_FRAMES(int x)
{
    return x * FRAMESPERSEC;
}

inline constexpr auto FRAMES_TO_SECONDS(int x)
{
    return x / FRAMESPERSEC;
}

inline constexpr bool ALLOW_Fx_LAYER_OFF = false;

inline constexpr auto PLAYER_N_WEAPONS = 7; //OBS!! change in player.cc

constexpr auto OBJ_ON_LEFT(int map_x)
{
    return map_x - 500;
}

constexpr auto OBJ_ON_RIGHT(int map_x, int max_update_area_x)
{
    return map_x + max_update_area_x;
}

constexpr auto OBJ_ON_TOP(int map_y)
{
    return map_y - 500;
}

constexpr auto OBJ_ON_BOTTOM(int map_y)
{
    return map_y + 500;
}

char lock_frame_count_to_60hz = 0;
Object* s_obj[MAX_OBJECTS];
extern class Config* config;
std::array<char, 64> cheat_code_letters;
size_t cheat_cl_p = 0;
unsigned long cheat_codes_active = 0;

Letter Letters[] = {
    { scan_code::KEY_A, 'A' },
    { scan_code::KEY_B, 'B' },
    { scan_code::KEY_C, 'C' },
    { scan_code::KEY_D, 'D' },
    { scan_code::KEY_E, 'E' },
    { scan_code::KEY_F, 'F' },
    { scan_code::KEY_G, 'G' },
    { scan_code::KEY_H, 'H' },
    { scan_code::KEY_I, 'I' },
    { scan_code::KEY_J, 'J' },
    { scan_code::KEY_K, 'K' },
    { scan_code::KEY_L, 'L' },
    { scan_code::KEY_M, 'M' },
    { scan_code::KEY_N, 'N' },
    { scan_code::KEY_O, 'O' },
    { scan_code::KEY_P, 'P' },
    { scan_code::KEY_Q, 'Q' },
    { scan_code::KEY_R, 'R' },
    { scan_code::KEY_S, 'S' },
    { scan_code::KEY_T, 'T' },
    { scan_code::KEY_U, 'U' },
    { scan_code::KEY_V, 'V' },
    { scan_code::KEY_W, 'W' },
    { scan_code::KEY_X, 'X' },
    { scan_code::KEY_Y, 'Y' },
    { scan_code::KEY_Z, 'Z' }
};

inline constexpr auto NUM_LETTERS = sizeof(Letters) / sizeof(Letters[0]);

CheatCode cheat_codes[] = {
    { "LINUSISGOD", CHEAT_MK_PLAYER_IMMORTAL },
    { "LINUXRULES", CHEAT_GIVE_PLAYER_HEALTH },
    { "VOLATILE", CHEAT_GIVE_PLAYER_FIRE },
    { "ILIKETOSKATE", CHEAT_GIVE_PLAYER_ICE },
    { "KABLAM", CHEAT_GIVE_PLAYER_GRENADE },
    { "STARTREKFOREVER", CHEAT_GIVE_PLAYER_PLASMA },
    { "LETSROCK", CHEAT_GIVE_PLAYER_MINIGUN },
    { "SITINTHECHAIR", CHEAT_GIVE_PLAYER_ELECTRIC },
    { "FIREAWAY", CHEAT_GIVE_PLAYER_1K_OF_AMMO },
    { "TALKINGTODEATH", CHEAT_GIVE_PLAYER_1K_AMMO_2_ALL },
    { "THENIDIE", CHEAT_GIVE_PLAYER_MAX_AMMO },
    { "NVTRULES", CHEAT_GIVE_PLAYER_ALL_WEAPONS },
    { "LETMEIN", CHEAT_GIVE_PLAYER_CARDS },
    { "THERECANBEONLYONE", CHEAT_CLEAR_LEVEL },
    { "TIMETODIE", CHEAT_SET_PLAYER_DEADLY },
    { "MICROSOFT", CHEAT_KILL_PLAYER },
    { "RETURNOFMRA", CHEAT_AIRSTRIKE },
};

inline constexpr auto NUM_CHEATCODES = sizeof(cheat_codes) / sizeof(cheat_codes[0]);

Engine::Engine()
{
    player = nullptr;
    num_objects = 0;
    num_alwaysupdate = 0;
    num_innerlayer = 0;
    num_dekorations = 0;
    num_effects = 0;
    num_pre_dekor = 0;
    num_pre_effect = 0;
    ringbuffer = ringbuffer2 = 0;
    num_messages = 0;
    always_shake = 0;
    max_time = -1;
    max_update_area_x = 500;
    max_update_area_y = 500;
    min_update_area_x = 500;
    min_update_area_y = 500;

    // Init framebuffer
    framebuffer.reset(create_bitmap(SCREEN_WIDTH, SCREEN_HEIGHT));
    buffer = framebuffer.get();
}
/**************************************************************************/
void Engine::EnableEarthquake()
{
    do_shake = SHAKE_DELAY;
    EnableLightening();
}
/**************************************************************************/
void Engine::EnableLightening()
{
    if (lightening < LIGHTENING_MAX) {
        lightening += 10;
    }

    if (lightening > LIGHTENING_MAX) {
        lightening = LIGHTENING_MAX;
    }
}
/**************************************************************************/
void Engine::UpdateLightening()
{
    PALETTE out;
    PALETTE white;
    for (auto& color : white) {
        color.r = color.g = color.b = 63;
    }

    if (lightening != 0) {
        // Update Palette
        if (((lightening % LIGHTENING_STEP) == 0) || lightening == LIGHTENING_MAX) {

            fade_interpolate(map.GetPal(), white, out, lightening, 0, 255);

            set_palette(out);
        }
        lightening -= 4;

        if (lightening <= 0) {

            lightening = 0;
            set_palette(map.GetPal());
        }
    }
}
/**************************************************************************/
Engine::~Engine() = default;
/**************************************************************************/
void Engine::create_objects()
{
    int i = 0;
    int j = 0;
    int k = 0;
    int procent = 0;
    PALETTE pal;
    UrbanBitmap* ibild = icache.GetImage("ibild.pcx", pal);
    UrbanFont fnt(SMALL_FONT2);
    std::string buffer;
    const auto episode = map.GetOption("EPISODE_NAME");
    const auto level = map.GetOption("LEVEL_NAME");

    set_palette(pal);

    blit(ibild, screen, 0, 0, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);

    for (k = 0; k < 3; k++) {
        for (i = 0; i < map.GetWidth(); i++) {
            procent = (100 * (k * map.GetWidth() + i)) / (3 * map.GetWidth());

            urban::format_to(buffer, "Loading {}%", procent);
            Bitmap bmp(fnt.print(buffer));
            blit(ibild, screen, 160 - bmp->w / 2, SCREEN_HEIGHT - bmp->h, 160 - bmp->w / 2, SCREEN_HEIGHT - bmp->h,
                bmp->w, bmp->h);
            masked_blit(bmp.get(), screen, 0, 0, 160 - bmp->w / 2, SCREEN_HEIGHT - bmp->h,
                bmp->w, bmp->h);
            bmp.reset();
            if (level) {
                bmp.reset(fnt.print(*level));
                masked_blit(bmp.get(), screen, 0, 0, 160 - bmp->w / 2, SCREEN_HEIGHT / 2 - bmp->h,
                    bmp->w, bmp->h);
                bmp.reset();
            }
            if (episode) {
                bmp.reset(fnt.print(*episode));
                masked_blit(bmp.get(), screen, 0, 0, 160 - bmp->w / 2, SCREEN_HEIGHT / 2 - 2 * bmp->h,
                    bmp->w, bmp->h);
                bmp.reset();
            }

            for (j = 0; j < map.GetHeight(); j++) {
                switch (map.GetDekor(i, j, k)) {
                case TYPE_PLAYER:
                    append_object(map_dekor, num_pre_dekor, std::make_unique<player_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));

                    break;
                };
                switch (map.GetEffect(i, j, k)) {
                case TYPE_PLAYER:
                    append_object(map_effect, num_pre_effect, std::make_unique<player_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                };

                switch (map.GetObj(i, j, k)) {
                case TYPE_PLAYER:
                    if (player == nullptr) {
                        append_object(objects, num_objects, std::make_unique<player_o>(i * (TILE_WIDTH - 1),
                            j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), control_type));
                        player = objects[num_objects - 1];
                    } else {
                        (dynamic_cast<player_o*>(player))->MoveTo(i * (TILE_WIDTH - 1), j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1));
                    }
                    break;
                case TYPE_SCIENTIST:
                    append_object(objects, num_objects, std::make_unique<scientist_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_SOLDIER:
                    append_object(objects, num_objects, std::make_unique<soldier_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_SOLDIER2:
                    append_object(objects, num_objects, std::make_unique<soldier2_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_VAKTM:
                    append_object(objects, num_objects, std::make_unique<Vaktm_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_POWERUP_ENERGY:
                    append_object(objects, num_objects, std::make_unique<powerup_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), POWERUP_ENERGY));
                    break;
                case TYPE_EXTRA_LIFE:
                    append_object(objects, num_objects, std::make_unique<powerup_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), POWERUP_EXTRA_LIFE));
                    break;
                case TYPE_CHECKPOINT:
                    append_object(objects, num_objects, std::make_unique<checkpoint_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_WEAPON_FLAME_THROWER:
                    append_object(objects, num_objects, std::make_unique<powerup_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), POWERUP_WEAPON_FLAME_THROWER));
                    break;
                case TYPE_WEAPON_ICEMAKER:
                    append_object(objects, num_objects, std::make_unique<powerup_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), POWERUP_WEAPON_ICEMAKER));
                    break;
                case TYPE_WEAPON_GRENADE_LAUNCHER:
                    append_object(objects, num_objects, std::make_unique<powerup_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), POWERUP_WEAPON_GRENADE_LAUNCHER));
                    break;
                case TYPE_WEAPON_PLASMA:
                    append_object(objects, num_objects, std::make_unique<powerup_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), POWERUP_WEAPON_PLASMA));
                    break;
                case TYPE_AMMO_PLASMA:
                    append_object(objects, num_objects, std::make_unique<powerup_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), POWERUP_AMMO_PLASMA));
                    break;
                case TYPE_WEAPON_ELECTRIC:
                    append_object(objects, num_objects, std::make_unique<powerup_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), POWERUP_WEAPON_ELECTRIC));
                    break;
                case TYPE_AMMO_ELECTRIC:
                    append_object(objects, num_objects, std::make_unique<powerup_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), POWERUP_AMMO_ELECTRIC));
                    break;
                case TYPE_AMMO_FLAME_THROWER:
                    append_object(objects, num_objects, std::make_unique<powerup_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), POWERUP_AMMO_FLAME_THROWER));
                    break;
                case TYPE_AMMO_ICEMAKER:
                    append_object(objects, num_objects, std::make_unique<powerup_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), POWERUP_AMMO_ICEMAKER));
                    break;
                case TYPE_AMMO_GRENADE_LAUNCHER:
                    append_object(objects, num_objects, std::make_unique<powerup_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), POWERUP_AMMO_GRENADE_LAUNCHER));
                    break;
                case TYPE_AMMO_GRENADE_LAUNCHER6:
                    append_object(objects, num_objects, std::make_unique<powerup_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), POWERUP_AMMO_GRENADE_LAUNCHER6));
                    break;
                case TYPE_BOSS_SCIENTIST:
                    append_object(objects, num_objects, std::make_unique<Boss_scientist_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_BOSS_SOLDIER:
                    append_object(objects, num_objects, std::make_unique<Boss_soldier_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_MINE:
                    append_object(objects, num_objects, std::make_unique<mine_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_FLOORGUN:
                    append_object(objects, num_objects, std::make_unique<FloorGun_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_RAMBO:
                    append_object(objects, num_objects, std::make_unique<Rambo_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_BOSS_RAMBO:
                    append_object(objects, num_objects, std::make_unique<Boss_Rambo_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_ARNOLD:
                    append_object(objects, num_objects, std::make_unique<Arnold_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_BOSS_ARNOLD:
                    append_object(objects, num_objects, std::make_unique<Boss_Arnold_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_DOOR: //OBS!!!
                case TYPE_GREEN_DOOR: //OBS!!!
                    append_object(innerlayer, num_innerlayer, std::make_unique<Door_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT, CardType::green));
                    break;
                case TYPE_RED_DOOR: //OBS!!!
                    append_object(innerlayer, num_innerlayer, std::make_unique<Door_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT, CardType::red));
                    break;
                case TYPE_BLUE_DOOR: //OBS!!!
                    append_object(innerlayer, num_innerlayer, std::make_unique<Door_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT, CardType::blue));
                    break;
                case TYPE_BARREL:
                    append_object(objects, num_objects, std::make_unique<Barrel_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT));
                    break;
                case TYPE_DOLPH:
                    append_object(objects, num_objects, std::make_unique<Dolph_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_BOSS_DOLPH:
                    append_object(objects, num_objects, std::make_unique<Boss_Dolph_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_EINSTEIN:
                    append_object(objects, num_objects, std::make_unique<Einstein_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_BOSS_EINSTEIN:
                    append_object(objects, num_objects, std::make_unique<Boss_Einstein_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));

                    break;
                case TYPE_CRYCHECK:
                    append_object(objects, num_objects, std::make_unique<Crycheck_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_BOSS_CRYCHECK:
                    append_object(objects, num_objects, std::make_unique<Boss_Crycheck_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));

                    break;
                case TYPE_LEFT_COMPUTER_SCREEN:
                    append_object(objects, num_objects, std::make_unique<ComputerScreen_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), 0));
                    break;
                case TYPE_RIGHT_COMPUTER_SCREEN:
                    append_object(objects, num_objects, std::make_unique<ComputerScreen_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), 1));
                    break;
                case TYPE_DR_GREEN:
                    append_object(objects, num_objects, std::make_unique<DrGreen_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_BOSS_DR_GREEN:
                    append_object(objects, num_objects, std::make_unique<Boss_DrGreen_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_DEKOR_ROBOT1:
                    append_object(objects, num_objects, std::make_unique<Dekor_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT,
                        "dekor/robot1.pcx"));
                    break;
                case TYPE_DEKOR_ROBOT2:
                    append_object(objects, num_objects, std::make_unique<Dekor_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT,
                        "dekor/robot2.pcx"));
                    break;
                case TYPE_DEKOR_ROBOT3:
                    append_object(objects, num_objects, std::make_unique<Dekor_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT,
                        "dekor/robot3.pcx"));
                    break;
                case TYPE_DEKOR_STOL1:
                    append_object(objects, num_objects, std::make_unique<Dekor_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT,
                        "dekor/stol1.pcx"));
                    break;
                case TYPE_DEKOR_STOL2:
                    append_object(objects, num_objects, std::make_unique<Dekor_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT,
                        "dekor/stol2.pcx"));
                    break;
                case TYPE_DEKOR_RITNING1:
                    append_object(objects, num_objects, std::make_unique<Dekor_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT,
                        "dekor/ritning1.pcx"));
                    break;
                case TYPE_DEKOR_RITNING2:
                    append_object(objects, num_objects, std::make_unique<Dekor_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT,
                        "dekor/ritning2.pcx"));
                    break;
                case TYPE_DEKOR_WEAPON1:
                    append_object(objects, num_objects, std::make_unique<Dekor_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT,
                        "dekor/vapen.pcx"));
                    break;
                case TYPE_DEKOR_HELMET1:
                    append_object(objects, num_objects, std::make_unique<Dekor_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT,
                        "dekor/hjalm.pcx"));
                    break;
                case TYPE_DEKOR_ROCKETPART1:
                    append_object(objects, num_objects, std::make_unique<Dekor_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT,
                        "dekor/rockpart.pcx"));
                    break;
                case TYPE_DEKOR_ROCKETPART2:
                    append_object(objects, num_objects, std::make_unique<Dekor_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT,
                        "dekor/warhead.pcx"));
                    break;
                case TYPE_DEKOR_ROCKETPART3:
                    append_object(objects, num_objects, std::make_unique<Dekor_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT,
                        "dekor/rockp2.pcx"));
                    break;
                case TYPE_SEAGAL:
                    append_object(objects, num_objects, std::make_unique<Seagal_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_BOSS_SEAGAL:
                    append_object(objects, num_objects, std::make_unique<Boss_Seagal_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_DEKOR_FLAG:
                    append_object(objects, num_objects, std::make_unique<Dekor_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT,
                        "dekor/flagga.pcx"));
                    break;
                case TYPE_DOOR_EXTRA_LEVEL:
                    append_object(innerlayer, num_innerlayer, std::make_unique<Door_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT, CardType::extra_level));
                    break;
                case TYPE_ELEVATOR:
                    append_object(innerlayer, num_innerlayer, std::make_unique<Elevator_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_ELEVUP:
                    append_object(innerlayer, num_innerlayer, std::make_unique<ElevatorStation_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1),
                        Direction::up, CardType::none));
                    break;
                case TYPE_ELEVDOWN:
                    append_object(innerlayer, num_innerlayer, std::make_unique<ElevatorStation_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1),
                        Direction::down, CardType::none));
                    break;
                case TYPE_ELEVUP_GREEN:
                    append_object(innerlayer, num_innerlayer, std::make_unique<ElevatorStation_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1),
                        Direction::up, CardType::green));
                    break;
                case TYPE_ELEVDOWN_GREEN:
                    append_object(innerlayer, num_innerlayer, std::make_unique<ElevatorStation_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1),
                        Direction::down, CardType::green));
                    break;
                case TYPE_ELEVWIRE:
                    append_object(innerlayer, num_innerlayer, std::make_unique<ElevatorWire_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_SOLDIER4:
                    append_object(objects, num_objects, std::make_unique<soldier4_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_SOLDIER3:
                    append_object(objects, num_objects, std::make_unique<soldier3_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_WATER:
                    append_object(objects, num_objects, std::make_unique<Water_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT - 2 + k, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_BUBBLEMAKER:
                    append_object(objects, num_objects, std::make_unique<BubbleMaker_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_WEAPON_MINIGUN:
                    append_object(objects, num_objects, std::make_unique<powerup_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), POWERUP_WEAPON_MINIGUN));
                    break;
                case TYPE_AMMO_MINIGUN:
                    append_object(objects, num_objects, std::make_unique<powerup_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), POWERUP_AMMO_MINIGUN));
                    break;
                case TYPE_AIRSTRIKER:
                    append_object(alwaysupdate, num_alwaysupdate, std::make_unique<Airstrike_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1)));
                    break;
                case TYPE_RED_CARD:
                    append_object(objects, num_objects, std::make_unique<card_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), CardType::red));
                    break;
                case TYPE_BLUE_CARD:
                    append_object(objects, num_objects, std::make_unique<card_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), CardType::blue));
                    break;
                case TYPE_GREEN_CARD:
                    append_object(objects, num_objects, std::make_unique<card_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT + (TILE_TOP_HEIGHT >> 1), CardType::green));
                    break;
                case TYPE_TANK:
                    append_object(objects, num_objects, std::make_unique<Tank_o>(i * (TILE_WIDTH - 1),
                        j * TILE_SIDE_HEIGHT, k * TILE_TOP_HEIGHT));
                    break;
                };
            }
        }
    }
    /* Move the elevators to the end of the list */
    j = num_innerlayer - 1;
    for (i = 0; i < j; i++) {
        if (innerlayer[i]->GetWho() == FRIEND_ELEVATOR) {
            while (j > i) {
                if (innerlayer[j]->GetWho() != FRIEND_ELEVATOR) {

                    Object* tmp = innerlayer[i];
                    innerlayer[i] = innerlayer[j];
                    innerlayer[j] = tmp;
                    j--;
                    break;
                }
                j--;
            }
        }
    }

    i = j = sound.GetMusicVolume();
    for (; i > 0; i--) {
        sound.SetMusicVolume(i);
        rest(10);
    }
    /*
Behandla level-options
always_shake
*/
    auto opt = map.GetOption("ALWAYS_SHAKE");

    if (opt && *opt == "ON") {
        always_shake = 1;
    } else {
        always_shake = 0;
    }

    opt = map.GetOption("TIME");
    if (opt) {
        max_time = SECONDS_TO_FRAMES(urban::parse_decimal_prefix(*opt));
        if (max_time == 0) {
            max_time = -1;
        }
    } else {
        max_time = -1;
    }

    if (always_shake != 0) {
        do_shake = 1;
    }

    constexpr const char* music[] = {
        "snd/modules/blazer.xm", "snd/modules/looser.xm", "snd/modules/madness2.xm",
        "snd/modules/fett.xm", "snd/modules/basesolo.xm", "snd/modules/nole.xm",
        "snd/modules/demise.xm", "snd/modules/slayers.xm"
    };
    auto song = map.GetOption("MUSIC");
    if (!song) {
        song = music[random() % std::size(music)];
    }
    if (is_sound_on()) {
        sound.PlayMusic(*song);
    }
    for (; i < j; i++) {
        sound.SetMusicVolume(i);
        rest(10);
    }

    blit(ibild, screen, 0, 0, 0, 0, ibild->w, ibild->h);
    int w123 = 0;

    if (level) {
        Bitmap bmp(fnt.print(*level));
        masked_blit(bmp.get(), screen, 0, 0, 160 - bmp->w / 2, SCREEN_HEIGHT / 2 - bmp->h,
            bmp->w, bmp->h);
        bmp.reset();
        w123 = 1;
    }
    if (episode) {
        Bitmap bmp(fnt.print(*episode));
        masked_blit(bmp.get(), screen, 0, 0, 160 - bmp->w / 2, SCREEN_HEIGHT / 2 - 2 * bmp->h,
            bmp->w, bmp->h);
        bmp.reset();
        w123 = 1;
    }
    if (w123 != 0) {
        for (int i = 0; i < 100; i++) {
            rest(50);
            if (keypressed() != 0) {
                break;
            }
        }
    }
}
/**************************************************************************/
void Engine::NewGame()
{
    reset_objects(false);

    num_dekorations = 0;
    num_objects = 0;
    num_alwaysupdate = 0;
    num_effects = 0;
    num_innerlayer = 0;
    do_shake = 0;
    ringbuffer = ringbuffer2 = 0;
    map_x = 0;
    map_y = 0;
    level_complete = 0;
    lightening = 0;

    score.ResetScore();
}

/**************************************************************************/
auto Engine::play_level(const std::filesystem::path& map_name, PlayerData* p_dat, int controls) -> int
{
    int i = 0;

    srandom(time(nullptr));

    control_type = controls;

    map.LoadMap(map_name);
    // Black background
    auto& pal = map.GetPal();
    pal[0].r = 0;
    pal[0].g = 0;
    pal[0].b = 0;

    reset_objects(true);
    do_shake = 0;
    ringbuffer = ringbuffer2 = 0;
    map_x = 0;
    map_y = 0;
    level_complete = 0;
    lightening = 0;

    create_objects();
    for (i = 0; i < num_messages; i++) {
        PopMessage();
    }

    if (p_dat != nullptr) {
        score.SetScore(p_dat->score);
        (dynamic_cast<player_o*>(player))->SetEnergy(p_dat->health);
        (dynamic_cast<player_o*>(player))->SetLife(p_dat->num_lives);
        for (i = 0; i < PLAYER_N_WEAPONS; i++) {
            (dynamic_cast<player_o*>(player))->SetAmmo(i, p_dat->weapon_ammo[i]);
            if (p_dat->weapon_avail[i] != 0) {
                (dynamic_cast<player_o*>(player))->EnableWeapon(i);
            } else {
                (dynamic_cast<player_o*>(player))->DisableWeapon(i);
            }
        }
    }

    clear_keybuf();

    cheat_code_letters.fill(0);
    cheat_cl_p = 0;

    int return_code = play_loop();

    clear_keybuf();

    if (p_dat != nullptr) {
        p_dat->health = (dynamic_cast<player_o*>(player))->GetEnergy();
        p_dat->num_lives = (dynamic_cast<player_o*>(player))->GetLives();
        for (i = 0; i < PLAYER_N_WEAPONS; i++) {
            p_dat->weapon_ammo[i] = (dynamic_cast<player_o*>(player))->GetAmmo(i);
            p_dat->weapon_avail[i] = (dynamic_cast<player_o*>(player))->HaveWeapon(i);
        }
        p_dat->score = score.GetScore();
    }

    clear_keybuf();
    return return_code;
}
/**************************************************************************/
auto Engine::display_map(urban::FramePacer& frame_pacer) -> int
{
    int startx = (map_x / (TILE_WIDTH - 1));
    int starty = (map_y / (TILE_SIDE_HEIGHT));
    int offsetx = (startx * TILE_WIDTH) - map_x;
    int offsety = (starty * TILE_SIDE_HEIGHT) - map_y;
    int bgstartx = map_x / BG_TILE_WIDTH;
    int bgstarty = (map_y / BG_TILE_HEIGHT) - 1;
    int bgoffsetx = (bgstartx * BG_TILE_WIDTH) - map_x;
    int bgoffsety = (bgstarty * BG_TILE_HEIGHT) - map_y;
    static int background_availible = 0;
    int kalle3 = 0;
    int temp = 0;
    int ki = 0;
    int numosc = 0;
    static UrbanFont status_font(SMALL_FONT);
    auto& buff = time_text;
    int draw_player = 0;


    map.UpdatePal();
    UpdateLightening();

    keyboard_update(); // Update Keyboard for *NIX

    if (background_availible == 0) {
        clear_to_color(buffer, 1);
    }
    check_collision();

    if ((do_shake != 0) && always_shake == 0) {
        do_shake--;
    }
    for (int i = bgstartx; i < (bgstartx + 4); i++) {
        for (int j = (bgstarty + 3); j >= bgstarty; j--) {
            if (j < 0) { //<- OBS!!! HACK
                continue;
            }
            if ((kalle3 = map.GetBackGround(i, j)) != 0) {
                blit(map.GetBGTile(kalle3 - 1), buffer,
                    0, 0, (i - bgstartx) * BG_TILE_WIDTH + bgoffsetx,
                    (j - bgstarty) * BG_TILE_HEIGHT + bgoffsety + SCORE_BOARD_HEIGHT,
                    BG_TILE_WIDTH, BG_TILE_HEIGHT);
                background_availible = 1;
            }
        }
    }
    for (int k = 0; k < 3; k++) {
        if constexpr (ALLOW_Fx_LAYER_OFF) {
            if (key[static_cast<size_t>(scan_code::KEY_F1)] && k == 0) {
                continue;
            }
            if (key[static_cast<size_t>(scan_code::KEY_F2)] && k == 1) {
                continue;
            }
            if (key[static_cast<size_t>(scan_code::KEY_F3)] && k == 2) {
                continue;
            }
        }
        ki = (TILE_TOP_HEIGHT * k) - k;
        draw_player = 0;
        for (int i = startx; i < (startx + 14); i++) {
            for (int j = (starty + 10); j >= starty; j--) {
                if ((kalle3 = map.GetBG(i, j, k)) != 0) {
                    if (IS_TRANSPARENT(map, kalle3) != 0) {
                        masked_blit(map.GetTile(kalle3 - 1), buffer,
                            0, 0, (i - startx) * TILE_WIDTH + offsetx - i,
                            (j - starty) * TILE_SIDE_HEIGHT + offsety + ki + SCORE_BOARD_HEIGHT,
                            TILE_WIDTH, TILE_HEIGHT);
                    } else {
                        blit(map.GetTile(kalle3 - 1), buffer,
                            0, 0, (i - startx) * TILE_WIDTH + offsetx - i,
                            (j - starty) * TILE_SIDE_HEIGHT + offsety + ki + SCORE_BOARD_HEIGHT,
                            TILE_WIDTH, TILE_HEIGHT);
                    }
                }
            }
        }

        for (int i = 0; i < num_innerlayer; i++) {
            if ((innerlayer[i] != nullptr) && innerlayer[i]->GetLayer() == k) {
                if ((temp = innerlayer[i]->update()) < 0) {
                    detach_object(innerlayer[i], temp == DELETE_ME);
                    std::move(std::begin(innerlayer) + i + 1, std::begin(innerlayer) + num_innerlayer, std::begin(innerlayer) + i);
                    i--;
                    num_innerlayer--;
                    innerlayer[num_innerlayer] = nullptr;
                } else {
                    masked_blit(innerlayer[i]->GetImage(), buffer, 0, 0,
                        innerlayer[i]->GetX() - map_x, //(k - 1)
                        innerlayer[i]->GetY() - map_y + innerlayer[i]->GetZ() - k + SCORE_BOARD_HEIGHT,
                        innerlayer[i]->GetImage()->w, innerlayer[i]->GetImage()->h);
                }
            }
        }

        for (int i = 0; i < num_pre_dekor; i++) {
            if ((map_dekor[i] != nullptr) && map_dekor[i]->GetLayer() == k) {
                masked_blit(map_dekor[i]->GetImage(), buffer, 0, 0,
                    map_dekor[i]->GetX() - map_x, //(k - 1)
                    map_dekor[i]->GetY() - map_y + map_dekor[i]->GetZ() - k + SCORE_BOARD_HEIGHT,
                    map_dekor[i]->GetImage()->w, map_dekor[i]->GetImage()->h);
            }
        }

        for (int i = 0; i < num_pre_effect; i++) {
            if ((map_effect[i] != nullptr) && map_effect[i]->GetLayer() == k) {
                if ((temp = map_effect[i]->update()) < 0) {
                    detach_object(map_effect[i], temp == DELETE_ME);
                    std::move(std::begin(map_effect) + i + 1, std::begin(map_effect) + num_pre_effect, std::begin(map_effect) + i);
                    i--;
                    num_pre_effect--;
                    map_effect[num_pre_effect] = nullptr;
                } else {
                    masked_blit(map_effect[i]->GetImage(), buffer, 0, 0,
                        map_effect[i]->GetX() - map_x, //(k - 1)
                        map_effect[i]->GetY() - map_y + map_effect[i]->GetZ() - k + SCORE_BOARD_HEIGHT,
                        map_effect[i]->GetImage()->w, map_effect[i]->GetImage()->h);
                }
            }
        }

        for (int i = 0; i < (ringbuffer != 0 ? MAX_DEKORATION_OBJECTS : num_dekorations); i++) {
            if ((dekorations[i] != nullptr) && dekorations[i]->GetLayer() == k) {
                masked_blit(dekorations[i]->GetImage(), buffer, 0, 0,
                    dekorations[i]->GetX() - map_x, //(k - 1)
                    dekorations[i]->GetY() - map_y + dekorations[i]->GetZ() - k + SCORE_BOARD_HEIGHT,
                    dekorations[i]->GetImage()->w, dekorations[i]->GetImage()->h);
            }
        }
        //Ny GETZ
        for (int i = 0; i < num_effects; i++) {
            if ((effects[i] != nullptr) && effects[i]->GetLayer() == k) {
                if ((temp = effects[i]->update()) < 0) {
                    detach_object(effects[i], temp == DELETE_ME);
                    std::move(std::begin(effects) + i + 1, std::begin(effects) + num_effects, std::begin(effects) + i);
                    i--;
                    num_effects--;
                    effects[num_effects] = nullptr;
                } else {
                    masked_blit(effects[i]->GetImage(), buffer, 0, 0,
                        effects[i]->GetX() - map_x, //(k - 1)
                        effects[i]->GetY() - map_y + effects[i]->GetZ() - k + SCORE_BOARD_HEIGHT,
                        effects[i]->GetImage()->w, effects[i]->GetImage()->h);
                }
            }
        }
        for (int i = 0; i < num_alwaysupdate; i++) {
            if ((alwaysupdate[i] != nullptr) && alwaysupdate[i]->GetLayer() == k) {
                numosc++;
                if ((temp = alwaysupdate[i]->update()) < 0) {
                    score.AddScore(alwaysupdate[i]->GetScore());
                    if (alwaysupdate[i]->GetScore() != 0) {
                        create_effect(std::make_unique<Points_o>(alwaysupdate[i]->GetX(), alwaysupdate[i]->GetY(), alwaysupdate[i]->GetZ(),
                            alwaysupdate[i]->GetScore()));
                    }
                    // Delete object from list
                    detach_object(alwaysupdate[i], temp == DELETE_ME);
                    std::move(std::begin(alwaysupdate) + i + 1, std::begin(alwaysupdate) + num_alwaysupdate, std::begin(alwaysupdate) + i);
                    i--;
                    num_alwaysupdate--;
                    alwaysupdate[num_alwaysupdate] = nullptr;
                } else {
                    masked_blit(alwaysupdate[i]->GetImage(), buffer, 0, 0,
                        (kalle3 = alwaysupdate[i]->GetX()) - map_x, //(k - 1)
                        alwaysupdate[i]->GetY() - map_y + alwaysupdate[i]->GetZ() - k + SCORE_BOARD_HEIGHT,
                        alwaysupdate[i]->GetImage()->w, alwaysupdate[i]->GetImage()->h);
                }
            }
        }
        for (int i = 0; i < num_objects; i++) {
            if ((objects[i] != nullptr) && objects[i]->GetLayer() == k && objects[i]->GetX() > OBJ_ON_LEFT(map_x) && objects[i]->GetX() < OBJ_ON_RIGHT(map_x, max_update_area_x) && objects[i]->GetY() > OBJ_ON_TOP(map_y) && objects[i]->GetY() < OBJ_ON_BOTTOM(map_y)) {
                numosc++;
                if ((temp = objects[i]->update()) < 0) {
                    score.AddScore(objects[i]->GetScore());
                    if (objects[i]->GetScore() != 0) {
                        create_effect(std::make_unique<Points_o>(objects[i]->GetX(), objects[i]->GetY(), objects[i]->GetZ(),
                            objects[i]->GetScore()));
                    }
                    // Delete object from list
                    if (objects[i] == player) {

                        return -1;
                    }
                    detach_object(objects[i], temp == DELETE_ME);
                    std::move(std::begin(objects) + i + 1, std::begin(objects) + num_objects, std::begin(objects) + i);
                    i--;
                    num_objects--;
                    objects[num_objects] = nullptr;

                } else {
                    if (objects[i] == player) {
                        draw_player = 1;
                    } else {
                        masked_blit(objects[i]->GetImage(), buffer, 0, 0,
                            (kalle3 = objects[i]->GetX()) - map_x, //(k - 1)
                            objects[i]->GetY() - map_y + objects[i]->GetZ() - k + SCORE_BOARD_HEIGHT,
                            objects[i]->GetImage()->w, objects[i]->GetImage()->h);
                    }
                }
            }
        }
        if (draw_player != 0) {
            masked_blit(player->GetImage(), buffer, 0, 0,
                (kalle3 = player->GetX()) - map_x, //(k - 1)
                player->GetY() - map_y + player->GetZ() - k + SCORE_BOARD_HEIGHT,
                player->GetImage()->w, player->GetImage()->h);
            draw_player = 0;
        }
    }
    score.Display(buffer);

    /* Pause */
    if (key[static_cast<size_t>(scan_code::KEY_P)] ||
        (config->ctrl_type == CONTROLLER_GAMEPAD && urban::gamepad().pause())) {
        Bitmap buf_owner(create_bitmap(SCREEN_WIDTH, SCREEN_HEIGHT));
        auto* buf = buf_owner.get();

        clear_keybuf();

        blit(screen, buf, 0, 0, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
        // Draw a grid

        for (int x = 0; x < 320; x += 2) {
            for (int y = 0; y < 240; y += 2) {

                putpixel(buf, x, y, 0);
                putpixel(buf, x + 1, y + 1, 0);
            }
        }
        status_font.print_centre("PAUSE", SCREEN_WIDTH / 2, SCREEN_HEIGHT / 2, buf);

        blit(buf, screen, 0, 0, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);

        buf_owner.reset();

        while (keypressed() == 0) {
            rest(10);
        }

        clear_keybuf();
    }

    if (key[static_cast<size_t>(scan_code::KEY_F11)]) {
        long int n = 0;
        textprintf(buffer, font, 0, 0, 36, "Frames/s %ld", n);
    }

    if (num_messages > 0) {
        masked_blit(messages[0].msg.get(), buffer, 0, 0,
            (SCREEN_WIDTH - messages[0].msg->w) / 2, 60,
            messages[0].msg->w, messages[0].msg->h);
        messages[0].delay++;
        if (messages[0].delay > MSG_FRAME_DELAY) {
            PopMessage();
        }
    }

    if (max_time != -1) {
        max_time--;
        urban::format_to(buff, "Time left: {}", FRAMES_TO_SECONDS(max_time)); //OBS!! HACK
        status_font.print(buff, 10, 60, buffer);
    }
    if (max_time == 0) {
        (dynamic_cast<player_o*>(player))->KillPlayer();
        const auto opt = map.GetOption("TIME");
        if (!opt) throw std::runtime_error("Timed map has no TIME option");
        max_time = SECONDS_TO_FRAMES(urban::parse_decimal_prefix(*opt));
    }

    frame_pacer.wait();

    if (do_shake != 0) {
        blit(buffer, screen, 0, 0, random() % 3 - 1, random() % 3 - 1, SCREEN_WIDTH, SCREEN_HEIGHT);
    } else {
        blit(buffer, screen, 0, 0, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    }

    //handle cheatcodes
    cheat_codes_active = 0; /* reset cheats */

    for (long unsigned int i = 0; i < NUM_LETTERS; i++) {
        if ((key[static_cast<size_t>(Letters[i].key)]) && cheat_cl_p < 63) {
            if (cheat_cl_p > 0 && cheat_code_letters[cheat_cl_p - 1] == Letters[i].letter) {
                break;
            }

            cheat_code_letters[cheat_cl_p++] = Letters[i].letter;
            cheat_code_letters[cheat_cl_p] = '\0'; //null-terminated
            //compare with known cheatcodes
            int clear_cc = 1;
            for (long unsigned int j = 0; j < NUM_CHEATCODES; j++) {
                if (std::string_view(cheat_codes[j].code, cheat_cl_p) == std::string_view { cheat_code_letters.data(), cheat_cl_p }) {
                    if (std::string_view { cheat_codes[j].code } == std::string_view { cheat_code_letters.data() }) { // cheat code match
                        cheat_codes_active |= cheat_codes[j].cheat;
                        PushMessage("Cheat activated");
                        break;
                    }
                    clear_cc = 0;
                }
            }
            if (clear_cc != 0) {
                cheat_code_letters.fill(0);
                cheat_cl_p = 0;
            }
            break;
        }
    }

    if ((cheat_codes_active & CHEAT_CLEAR_LEVEL) != 0U) {
        ClearLevel();
    }

    if ((cheat_codes_active & CHEAT_AIRSTRIKE) != 0U) {
        if (player->GetY() - 200 > 50) {
            create_alwaysupdate(std::make_unique<Airstrike_o>(player->GetX(), player->GetY() - 200,
                player->GetZ()));
        } else {
            PushMessage("Unable to issue airstrike");
        }
    }
    return 1;
}
/**************************************************************************/
/* skapar ett objekt, ex projektil                                        */
/**************************************************************************/
auto Engine::object_lists() -> std::array<std::span<Object*>, 8>
{
    return {objects, alwaysupdate, effects, dekorations, shells, innerlayer, map_effect, map_dekor};
}

auto Engine::own_object(std::unique_ptr<Object> obj) -> Object*
{
    if (!obj) throw std::invalid_argument("Cannot register a null entity");
    auto* pointer = obj.get();
    owned_objects.emplace(pointer, std::move(obj));
    return pointer;
}

bool Engine::is_referenced(Object* obj)
{
    for (const auto list : object_lists()) {
        if (std::find(list.begin(), list.end(), obj) != list.end()) return true;
    }
    return false;
}

void Engine::destroy_object(Object* obj)
{
    if (!obj) return;
    for (auto list : object_lists()) {
        std::replace(list.begin(), list.end(), obj, static_cast<Object*>(nullptr));
    }
    if (player == obj) player = nullptr;
    owned_objects.erase(obj);
}

void Engine::detach_object(Object*& slot, bool destroy)
{
    auto* obj = std::exchange(slot, nullptr);
    if (destroy || !is_referenced(obj)) destroy_object(obj);
}

void Engine::reset_objects(bool keep_player)
{
    std::unique_ptr<Object> survivor;
    if (keep_player && player) survivor = std::move(owned_objects.at(player));
    owned_objects.clear();
    for (auto list : object_lists()) std::fill(list.begin(), list.end(), nullptr);
    num_objects = num_alwaysupdate = num_effects = num_dekorations = num_shells = 0;
    num_innerlayer = num_pre_effect = num_pre_dekor = 0;
    ringbuffer = ringbuffer2 = 0;
    player = survivor.get();
    if (survivor) append_object(objects, num_objects, std::move(survivor));
}

auto Engine::create_object(std::unique_ptr<Object> obj) -> Object*
{
    auto* pointer = obj.get();
    append_object(objects, num_objects, std::move(obj));
    return pointer;
}

void Engine::create_effect(std::unique_ptr<Object> obj)
{
    if (num_effects >= MAX_EFFECTS_OBJECTS) {
        fprintf(stderr, "Effect capacity reached; discarding new effect\n");
        return;
    }
    append_object(effects, num_effects, std::move(obj));
}

void Engine::create_alwaysupdate(std::unique_ptr<Object> obj)
{
    if (num_alwaysupdate >= MAX_OBJECTS) {
        fprintf(stderr, "Always-update capacity reached; discarding new entity\n");
        return;
    }
    append_object(alwaysupdate, num_alwaysupdate, std::move(obj));
}

void Engine::register_alwaysupdate(Object* obj)
{
    if (!owned_objects.contains(obj)) throw std::logic_error("Cannot transfer an unowned entity");
    if (num_alwaysupdate >= MAX_OBJECTS) {
        fprintf(stderr, "Always-update capacity reached; transfer rejected\n");
        return;
    }
    alwaysupdate[num_alwaysupdate++] = obj;
}

void Engine::create_dekoration(std::unique_ptr<Object> obj)
{
    register_dekoration(own_object(std::move(obj)));
}

void Engine::register_dekoration(Object* obj)
{
    if (!owned_objects.contains(obj)) throw std::logic_error("Cannot transfer an unowned entity");
    if (num_dekorations >= MAX_DEKORATION_OBJECTS) {
        ringbuffer = 1;
        num_dekorations = 0;
    }
    if (ringbuffer != 0) {
        if (dekorations[num_dekorations] != obj) destroy_object(dekorations[num_dekorations]);
    }

    dekorations[num_dekorations++] = obj;
}

void Engine::create_shell(std::unique_ptr<Object> obj)
{
    if (num_shells >= MAX_SHELL_OBJECTS) {
        ringbuffer2 = 1;
        num_shells = 0;
    }
    if (ringbuffer2 != 0) {
        destroy_object(shells[num_shells]);
    }

    shells[num_shells++] = own_object(std::move(obj));
}

/**************************************************************************/
auto Engine::check_floor(int x, int y, int z) -> int
{
    int bx = 0;
    int by = 0;
    int bz = 0;
    bx = x / (TILE_WIDTH - 1);
    by = y / TILE_SIDE_HEIGHT;
    bz = z / (TILE_TOP_HEIGHT - 1);
    if (bz > 2) {
        bz = 2;
    }

    /*        if (map.GetBG(bx, by, bz))
		map.SetBG(bx, by, bz, 10);*/
    if (IS_FAKE(map, map.GetBG(bx, by, bz)) != 0) {
        return 0;
    }
    {
        return map.GetBG(bx, by, bz) == 0 ? 0 : 1;
    }
}

void Engine::ClearTile(int x, int y, int z)
{
    int bx = 0;
    int by = 0;
    int bz = 0;
    bx = x / (TILE_WIDTH - 1);
    by = y / TILE_SIDE_HEIGHT;
    bz = z / TILE_TOP_HEIGHT;
    map.SetBG(bx, by, bz, 0);
}

void Engine::SetTile(int x, int y, int z, int t)
{
    int bx = 0;
    int by = 0;
    int bz = 0;
    bx = x / (TILE_WIDTH - 1);
    by = y / TILE_SIDE_HEIGHT;
    bz = z / TILE_TOP_HEIGHT;
    map.SetBG(bx, by, bz, t);
}

auto Engine::check_collision(Object* o) -> int
{
    int x_dist = 0;
    int y_dist = 0;
    int width = 0;
    int height = 0;
    int z = 0;
    //        register int i;
    int j = 0;

    z = o->GetLayer();

    for (j = 0; j < num_objects; j++) {
        if (!objects[j]) continue;
        // Don't check the same object
        if (o == objects[j]) {
            continue;
        }
        if (z != objects[j]->GetLayer()) {
            continue;
        }

        x_dist = abs(o->GetX() + (o->GetWidth() >> 1) - (objects[j]->GetX() + (objects[j]->GetWidth() >> 1)));
        width = (o->GetWidth() + objects[j]->GetWidth()) >> 1;
        if (x_dist < width) {
            y_dist = abs(o->GetY() + (o->GetHeight() >> 1) - (objects[j]->GetY() + (objects[j]->GetHeight() >> 1)));
            height = (o->GetHeight() + objects[j]->GetHeight()) >> 1;
            if (y_dist < height) {
                return 1;
            }
        }
    }
    return 0;
}

/**************************************************************************/
void Engine::check_collision()
{
    int x_dist = 0;
    int y_dist = 0;
    int width = 0;
    int height = 0;
    int z = 0;
    int i = 0;
    int j = 0;

    // Innerlayers
    if (player->GetLayer() == 0) {
        for (i = 0; i < num_innerlayer; i++) {
            if (!innerlayer[i]) continue;
            x_dist = abs(player->GetCollisionX() + (player->GetCollisionWidth() >> 1) - (innerlayer[i]->GetCollisionX() + (innerlayer[i]->GetCollisionWidth() >> 1)));
            width = (player->GetCollisionWidth() + innerlayer[i]->GetCollisionWidth()) >> 1;

            if (x_dist < width) {

                y_dist = abs(player->GetCollisionY() + (player->GetCollisionHeight() >> 1) - (innerlayer[i]->GetCollisionY() + (innerlayer[i]->GetCollisionHeight() >> 1)));
                height = (player->GetCollisionHeight() + innerlayer[i]->GetCollisionHeight()) >> 1;

                if (y_dist < height) {

                    player->Collision(innerlayer[i]);
                    innerlayer[i]->Collision(player);
                }
            }
        }
    }
    for (i = 0; i < num_innerlayer; i++) {
        if (!innerlayer[i]) continue;
        for (j = i + 1; j < num_innerlayer; j++) {
            if (!innerlayer[j]) continue;
            x_dist = abs(innerlayer[j]->GetCollisionX() + (innerlayer[j]->GetCollisionWidth() >> 1) - (innerlayer[i]->GetCollisionX() + (innerlayer[i]->GetCollisionWidth() >> 1)));
            width = (innerlayer[j]->GetCollisionWidth() + innerlayer[i]->GetCollisionWidth()) >> 1;

            if (x_dist < width) {

                y_dist = abs(innerlayer[j]->GetCollisionY() + (innerlayer[j]->GetCollisionHeight() >> 1) - (innerlayer[i]->GetCollisionY() + (innerlayer[i]->GetCollisionHeight() >> 1)));
                height = (innerlayer[j]->GetCollisionHeight() + innerlayer[i]->GetCollisionHeight()) >> 1;

                if (y_dist < height) {

                    innerlayer[j]->Collision(innerlayer[i]);
                    innerlayer[i]->Collision(innerlayer[j]);
                }
            }
        }
    }

    // Objects
    for (i = 0; i < num_objects; i++) {
        if (!objects[i]) continue;
        if (objects[i]->GetX() < OBJ_ON_LEFT(map_x) || objects[i]->GetX() > OBJ_ON_RIGHT(map_x, max_update_area_x) || objects[i]->GetY() < OBJ_ON_TOP(map_y) || objects[i]->GetY() > OBJ_ON_BOTTOM(map_y)) {
            continue;
        }
        z = objects[i]->GetLayer();

        for (j = i + 1; j < num_objects; j++) {
            if (!objects[j]) continue;
            // Don't check the same object
            if (z != objects[j]->GetLayer()) {
                continue;
            }
            if (objects[j]->GetX() < OBJ_ON_LEFT(map_x) || objects[j]->GetX() > OBJ_ON_RIGHT(map_x, max_update_area_x) || objects[j]->GetY() < OBJ_ON_TOP(map_y) || objects[j]->GetY() > OBJ_ON_BOTTOM(map_y)) {
                continue;
            }

            x_dist = abs(objects[i]->GetCollisionX() + (objects[i]->GetCollisionWidth() >> 1) - (objects[j]->GetCollisionX() + (objects[j]->GetCollisionWidth() >> 1)));
            width = (objects[i]->GetCollisionWidth() + objects[j]->GetCollisionWidth()) >> 1;

            if (x_dist < width) {

                y_dist = abs(objects[i]->GetCollisionY() + (objects[i]->GetCollisionHeight() >> 1) - (objects[j]->GetCollisionY() + (objects[j]->GetCollisionHeight() >> 1)));
                height = (objects[i]->GetCollisionHeight() + objects[j]->GetCollisionHeight()) >> 1;

                if (y_dist < height) {

                    objects[i]->Collision(objects[j]);
                    objects[j]->Collision(objects[i]);
                }
            }
        }
    }
    // Alwaysupdate
    for (i = 0; i < num_alwaysupdate; i++) {
        if (!alwaysupdate[i]) continue;
        z = alwaysupdate[i]->GetLayer();

        for (j = 0; j < num_objects; j++) {
            if (!objects[j]) continue;
            // Don't check the same object
            if (z != objects[j]->GetLayer()) {
                continue;
            }

            x_dist = abs(alwaysupdate[i]->GetCollisionX() + (alwaysupdate[i]->GetCollisionWidth() >> 1) - (objects[j]->GetCollisionX() + (objects[j]->GetCollisionWidth() >> 1)));
            width = (alwaysupdate[i]->GetCollisionWidth() + objects[j]->GetCollisionWidth()) >> 1;

            if (x_dist < width) {

                y_dist = abs(alwaysupdate[i]->GetCollisionY() + (alwaysupdate[i]->GetCollisionHeight() >> 1) - (objects[j]->GetCollisionY() + (objects[j]->GetCollisionHeight() >> 1)));
                height = (alwaysupdate[i]->GetCollisionHeight() + objects[j]->GetCollisionHeight()) >> 1;

                if (y_dist < height) {

                    alwaysupdate[i]->Collision(objects[j]);
                    objects[j]->Collision(alwaysupdate[i]);
                }
            }
        }
    }
}
/**************************************************************************/
auto Engine::check_wall(int x, int y, int z) -> int
{
    int bx = 0;
    int by = 0;
    int bz = 0;

    y -= TILE_TOP_HEIGHT;
    bx = x / (TILE_WIDTH - 1);
    by = y / TILE_SIDE_HEIGHT;
    bz = z / (TILE_TOP_HEIGHT - 1);

    /*	if (map.GetBG(bx, by, bz))
		map.SetBG(bx, by, bz, 9);*/
    if (IS_FAKE(map, map.GetBG(bx, by, bz)) != 0) {
        return 0;
    }
    {
        return map.GetBG(bx, by, bz) == 0 ? 0 : 1;
    }
}
/**************************************************************************/
inline void scroll(Map& map, int& map_x, int& map_y, Object* player, int& playery)
{
    map_x = player->GetX() - 100;
    playery = player->GetY();

    if ((playery - 65) < map_y) {

        map_y = playery - 65;

    } else if ((playery - 110 + SCORE_BOARD_HEIGHT) > map_y) {

        map_y = (playery - 110 + SCORE_BOARD_HEIGHT);
    }

    if (map_y > (map.GetHeight() * TILE_SIDE_HEIGHT - SCREEN_HEIGHT + 25)) {
        map_y = (map.GetHeight() * TILE_SIDE_HEIGHT - SCREEN_HEIGHT + 25);
    }

    if (map_y < 0) {
        map_y = 0;
    }

    if (map_x > (map.GetWidth() * (TILE_WIDTH - 1) - 330)) {
        map_x = (map.GetWidth() * (TILE_WIDTH - 1) - 330);
    }

    if (map_x < 0) {
        map_x = 0;
    }
}
/**************************************************************************/
auto Engine::play_loop() -> int
{
    urban::gamepad().clear_events();
    urban::FramePacer frame_pacer;
    int first_frame = 1;
    int playery = 0;
    int i = 0;
    PALETTE output;

    map_y = 0;
    set_palette(black_palette);

    for (;;) {
        scroll(map, map_x, map_y, player, playery);
        if (display_map(frame_pacer) == -1) {
            return -1;
        }

        if (first_frame != 0) {

            for (i = 0; i < 65; i++) {

                fade_interpolate(black_palette, map.GetPal(), output, i, 0, 255);
                scroll(map, map_x, map_y, player, playery);
                set_palette(output);
                if (display_map(frame_pacer) == -1) {
                    return -1;
                }
            }
            //			fade_in(map.GetPal(), 2);
            first_frame = 0;
        }

        if (key[static_cast<size_t>(scan_code::KEY_ESC)] ||
            (config->ctrl_type == CONTROLLER_GAMEPAD && urban::gamepad().back())) {
            return 0;
        }
        if (level_complete != 0) {
            return level_complete;
        }
    }
}

void Engine::PushMessage(std::string_view msg, int prior)
{
    static UrbanFont font(SMALL_FONT);

    messages[0].priority = prior;
    messages[0].msg.reset(font.print(msg));
    messages[0].delay = 0;
    num_messages = 1;
}

void Engine::PopMessage()
{
    if (num_messages > 0) {
        messages[0].msg.reset();
        num_messages--;
    }
}

void show_important_stuff()
{
}
