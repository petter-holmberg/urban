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
    Thomas Nyberg					Jonas Borgström
    Brännbergsvägen 21b					Bondevägen 6
    92136 Lycksele					92332 Storuman
    Sweden						Sweden

    or email:

    thomas.nyberg@usa.net				jonas_b@bitsmart.com
*****************************************************************************/

/*
Tangenter:
F1 - Välj Tile
F2 - Välj Background
F3 - Välj Object
F4 - Välj Effect (ej färdigt)
F5 - Välj Dekoration (ej färdigt)
F12 - Save
F11 - Save As (ej färdigt)
F10 - Open (ej färdigt)
F9 - New (ej färdigt)
F8 - Visa status (antal object osv...)
F7 - Kör optimizern (ej färdigt)
F6 - Zooma out
1 - Visa/Göm Tile-lager 1
2 - Visa/Göm Tile-lager 2
3 - Visa/Göm Tile-lager 3
4 - Visa/Göm Tile-lagren (on=off, off=on!)
5 - Visa/Göm Object-lager 1
6 - Visa/Göm Object-lager 2
7 - Visa/Göm Object-lager 3
8 - Visa/Göm Object-lagren (on=off, off=on!)
TAB - visa senaste MODE-menyn
SHIFT+UP/DOWN - Håll in shift för ökad scrollhastighet
PILTANGENTERNA - Flytta markören
PGUP/PGDOWN - Flytta mellan lagren
HOME/END - Flytta till början/slutet av banan (ej färdigt)
SPACE/DEL - Placera ut/ta bort tiles/object/...

*/
#include "editor.h"
#include "paths.h"
#include "urbfont.h"
#include <Windows.h>
#include <commdlg.h>
#include <algorithm>
#include <chrono>
#include "text.h"
#include <cstdio>
#include <cstring>
#include <optional>
#include <stdexcept>
#pragma comment(lib, "comdlg32.lib")


static bool editor_key(scan_code code)
{
    return key[static_cast<size_t>(code)];
}

static std::array<std::chrono::steady_clock::time_point, 128> next_key_repeat;

static bool editor_press(scan_code code)
{
    if (!editor_key(code)) return false;
    auto& next = next_key_repeat[static_cast<size_t>(code)];
    const auto now = std::chrono::steady_clock::now();
    if (now < next) return false;
    const bool initial = next == std::chrono::steady_clock::time_point {};
    next = now + std::chrono::milliseconds(initial ? 300 : 50);
    return true;
}

static void editor_wait(long milliseconds)
{
    rest(milliseconds);
    keyboard_update();
    for (size_t i = 0; i < key.size(); ++i) {
        if (!key[i]) next_key_repeat[i] = {};
    }
}

static void wait_key_release(scan_code code)
{
    while (editor_key(code)) editor_wait(5);
}

template <typename... Args>
static void editor_text(UrbanBitmap* bitmap, FONT*, int x, int y, int color,
    std::format_string<Args...> format, Args&&... args)
{
    const auto text = std::format(format, std::forward<Args>(args)...);
    static UrbanFont font(SMALL_FONT2);
    std::unique_ptr<UrbanBitmap, decltype(&destroy_bitmap)> glyphs(font.print(text), destroy_bitmap);
    for (int row = 0; row < glyphs->h; ++row) {
        for (int column = 0; column < glyphs->w; ++column) {
            auto& pixel = glyphs->dat[row * glyphs->stride + column];
            const auto& shade = font.GetPal()[static_cast<unsigned char>(pixel)];
            // Preserve the dark outline instead of turning whole glyphs into solid blocks.
            if (pixel != 0 && std::max({ shade.r, shade.g, shade.b }) >= 32) {
                pixel = static_cast<char>(color);
            }
        }
    }
    masked_blit(glyphs.get(), bitmap, 0, 0, x, y, glyphs->w, glyphs->h);
}

static void report_error(const std::exception& error)
{
    std::fprintf(stderr, "Urban editor: %s\n", error.what());
    const auto message = sf::String::fromUtf8(error.what(), error.what() + std::strlen(error.what())).toWideString();
    MessageBoxW(window->getSystemHandle(), message.c_str(), L"Urban editor", MB_OK | MB_ICONERROR);
    clear_keybuf();
}

static std::optional<std::filesystem::path> choose_map(const std::filesystem::path& current, bool save)
{
    std::vector<wchar_t> name(32768);
    const auto text = current.wstring();
    if (text.size() >= name.size()) throw std::runtime_error("Map path is too long");
    std::copy(text.begin(), text.end(), name.begin());
    OPENFILENAMEW dialog {};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = window->getSystemHandle();
    dialog.lpstrFilter = L"Urban maps (*.map)\0*.map\0All files\0*.*\0";
    dialog.lpstrFile = name.data();
    dialog.nMaxFile = static_cast<DWORD>(name.size());
    dialog.lpstrDefExt = L"map";
    dialog.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (save ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog)) return std::filesystem::path(name.data());
    const auto error = CommDlgExtendedError();
    if (error) throw std::runtime_error("Map file dialog failed: " + std::to_string(error));
    return std::nullopt;
}

constexpr bool is_boss(int type)
{
    return type == TYPE_BOSS_SCIENTIST || type == TYPE_BOSS_SOLDIER ||
        type == TYPE_BOSS_RAMBO || type == TYPE_BOSS_ARNOLD || type == TYPE_BOSS_DOLPH ||
        type == TYPE_BOSS_EINSTEIN || type == TYPE_BOSS_CRYCHECK || type == TYPE_BOSS_DR_GREEN;
}

struct ObjectTypes {
    unsigned long num;
    char filename[128];
    char description[128];
} Objects[] = {
    { TYPE_PLAYER, "cyborg5.pcx", "Player" },
    { TYPE_SCIENTIST, "urban/prof1.pcx", "Civilian" },
    { TYPE_SOLDIER, "soldier/soldv/5.pcx", "Soldier" },
    { TYPE_POWERUP_ENERGY, "items/medipak.pcx", "Medipak" },
    { TYPE_MINE, "mine1.pcx", "Mine" },
    { TYPE_SOLDIER2, "soldier2/v/5.pcx", "Soldier" },
    { TYPE_VAKTM, "vaktm/v/4.pcx", "Civilian" },
    { TYPE_WEAPON_FLAME_THROWER, "items/flame.pcx", "Flamethrower" },
    { TYPE_FLOORGUN, "auto-f/shot1.pcx", "NONE" },
    { TYPE_AMMO_FLAME_THROWER, "items/flamea.pcx", "Flame-Ammo" },
    { TYPE_WEAPON_ICEMAKER, "items/ice.pcx", "IceMaker (tm)" },
    { TYPE_AMMO_ICEMAKER, "items/icea.pcx", "Ice-Ammo" },
    { TYPE_WEAPON_GRENADE_LAUNCHER, "items/granadel.pcx", "Rocketl" },
    { TYPE_AMMO_GRENADE_LAUNCHER, "items/granade.pcx", "1 Rocket" },
    { TYPE_AMMO_GRENADE_LAUNCHER6, "items/granadea.pcx", "6 Rockets" },
    { TYPE_RAMBO, "specf/specv/5.pcx", "Special Forces" },
    { TYPE_ARNOLD, "specf2/specv/5.pcx", "Special Forces" },
    { TYPE_CHECKPOINT, "items/check.pcx", "Checkpoint" },
    { TYPE_EXTRA_LIFE, "items/xlife.pcx", "Extralife" },
    { TYPE_DOOR, "door1/1.pcx", "Door (green)" },
    { TYPE_BARREL, "tiles/barrel.pcx", "Explosive Tile" },
    { TYPE_DOLPH, "specf3/specv/5.pcx", "Special Forces" },
    { TYPE_RED_DOOR, "door1/1.pcx", "Red Door" },
    { TYPE_BLUE_DOOR, "door1/1.pcx", "Blue Door" },
    { TYPE_GREEN_DOOR, "door1/1.pcx", "Green Door" },
    { TYPE_EINSTEIN, "prof2/prof2v/1.pcx", "Civilian" },
    { TYPE_CRYCHECK, "inspecto/inspv/1.pcx", "CIA Agent" },
    { TYPE_LEFT_COMPUTER_SCREEN, "dekor/skarm1.pcx", "Item" },
    { TYPE_RIGHT_COMPUTER_SCREEN, "dekor/skarm2.pcx", "Item" },
    { TYPE_RED_CARD, "items/redcard.pcx", "Red Card" },
    { TYPE_BLUE_CARD, "items/bluecard.pcx", "Blue Card" },
    { TYPE_GREEN_CARD, "items/greencar.pcx", "Green Card" },
    { TYPE_DR_GREEN, "doc/docv/5.pcx", "Civilian" },
    { TYPE_BOSS_SCIENTIST, "urban/prof1.pcx", "BOSS - Civilian" },
    { TYPE_BOSS_SOLDIER, "soldier/soldv/5.pcx", "BOSS - Soldier" },
    { TYPE_BOSS_RAMBO, "specf/specv/5.pcx", "BOSS - Special Forces" },
    { TYPE_BOSS_ARNOLD, "specf2/specv/5.pcx", "BOSS - Special Forces" },
    { TYPE_BOSS_DOLPH, "specf3/specv/5.pcx", "BOSS - Special Forces" },
    { TYPE_BOSS_EINSTEIN, "prof2/prof2v/1.pcx", "BOSS - Civilian" },
    { TYPE_BOSS_CRYCHECK, "inspecto/inspv/1.pcx", "BOSS - CIA Agent" },
    { TYPE_BOSS_DR_GREEN, "doc/docv/5.pcx", "BOSS - Civilian" },
    { TYPE_DEKOR_ROBOT1, "dekor/robot1.pcx", "" },
    { TYPE_DEKOR_ROBOT2, "dekor/robot2.pcx", "" },
    { TYPE_DEKOR_ROBOT3, "dekor/robot3.pcx", "" },
    { TYPE_DEKOR_STOL1, "dekor/stol1.pcx", "" },
    { TYPE_DEKOR_STOL2, "dekor/stol2.pcx", "" },
    { TYPE_DEKOR_RITNING1, "dekor/ritning1.pcx", "" },
    { TYPE_DEKOR_RITNING2, "dekor/ritning2.pcx", "" },
    { TYPE_DEKOR_WEAPON1, "dekor/vapen.pcx", "" },
    { TYPE_DEKOR_HELMET1, "dekor/hjalm.pcx", "" },
    { TYPE_DEKOR_ROCKETPART1, "dekor/rockpart.pcx", "" },
    { TYPE_DEKOR_ROCKETPART2, "dekor/warhead.pcx", "" },
    { TYPE_DEKOR_ROCKETPART3, "dekor/rockp2.pcx", "" },
    { TYPE_SEAGAL, "specf4/specv/5.pcx", "Special Forces" },
    { TYPE_BOSS_SEAGAL, "specf4/specv/5.pcx", "BOSS - Special Forces" },
    { TYPE_AMMO_PLASMA, "items/plasmaa.pcx", "Plasma-Ammo" },
    { TYPE_WEAPON_PLASMA, "items/plasmal.pcx", "PlasmaGun" },
    { TYPE_AMMO_ELECTRIC, "items/ela.pcx", "Electric-Ammo" },
    { TYPE_WEAPON_ELECTRIC, "items/electric.pcx", "ElectricGun" },
    { TYPE_AMMO_MINIGUN, "items/miniguna.pcx", "Minigun-Ammo" },
    { TYPE_WEAPON_MINIGUN, "items/minigun.pcx", "Minigun" },
    { TYPE_DEKOR_FLAG, "dekor/flagga.pcx", "" },
    { TYPE_DOOR_EXTRA_LEVEL, "door1/1.pcx", "DOOR TO EXTRA LEVEL" },
    { TYPE_ELEVATOR, "elevator.pcx", "Elevator" },
    { TYPE_ELEVUP, "elepan1.pcx", "Elevator UP" },
    { TYPE_ELEVDOWN, "elepan1.pcx", "Elevator DOWN" },
    { TYPE_ELEVUP_GREEN, "elevup.pcx", "GREEN UP" },
    { TYPE_ELEVDOWN_GREEN, "elevdown.pcx", "GREEN DOWN" },
    { TYPE_ELEVWIRE, "connect.pcx", "Connect elevators" },
    { TYPE_SOLDIER4, "soldier2/v/5.pcx", "Soldier" },
    { TYPE_WATER, "water.pcx", "Water Surface" },
    { TYPE_BUBBLEMAKER, "bubble.pcx", "Bubble Maker" },
    { TYPE_AIRSTRIKER, "airstrik.pcx", "Airstrike" },
    { TYPE_TANK, "boss/h/skada0/1.pcx", "MegaBoss" },
    { 0, "", "" }
};


/**************************************************************************/

Editor::Editor()
{
    PALETTE pal;
    unsigned int i = 0;

    map_x = 0;
    map_y = 0;
    cursor_x = 0;
    cursor_y = 0;
    cursor_z = 0;
    num_objects = 0;
    map = std::make_unique<Map>();
    mode = Mode::tiles;
    num = 0;
    draw_zoomed_out = 0;
    draw_scale = 1;

    layer_info[0].tiles_on = layer_info[1].tiles_on = layer_info[2].tiles_on = 1;
    layer_info[0].objects_on = layer_info[1].objects_on = layer_info[2].objects_on = 1;

    while (*Objects[num_objects].filename != 0) {
        num_objects++; //hur många object är det?
    }

    images.resize(num_objects);

    for (i = 0; i < num_objects; i++) {
        images[i] = icache.GetImage(Objects[i].filename, pal);
    }
    framebuffer.reset(create_bitmap(screen_width, screen_height));
    buffer = framebuffer.get();
}

Editor::~Editor()
{
}

/**************************************************************************/

void Editor::DrawTileSelectionMap(int start_row)
{
    int x = 0;
    int y = 0;
    int n = start_row * tiles_per_row;
    clear(buffer);

    while (n < map->GetNumTiles() && y < screen_height) {
        blit(map->GetTile(n), buffer,
            0, 0, x,
            y, base_tile_width, base_tile_height);
        x += base_tile_width + 2;
        if (x > 320 - base_tile_width) {
            x = 0;
            y += base_tile_height + 2;
        }
        n++;
    }
}

void Editor::SelectTile()
{
    const int selected = mode == Mode::tiles ? std::clamp<int>(num, 0, map->GetNumTiles() - 1) : 0;
    int x = selected % tiles_per_row;
    int y = 0;
    int row_y = selected / tiles_per_row;

    DrawTileSelectionMap(row_y);
    wait_key_release(scan_code::KEY_TAB);
    xor_mode(1);
    rect(buffer, x * (base_tile_width + 2) - 1, y * (base_tile_height + 2) - 1,
        x * (base_tile_width + 2) + base_tile_width, y * (base_tile_height + 2) + base_tile_height,
        36);

    blit(buffer, screen, 0, 0, 0, 0, screen_width, screen_height);
    while (editor_key(scan_code::KEY_ESC) == 0U) {
        editor_wait(50);
        if ((editor_press(scan_code::KEY_LEFT) != 0U) && (x != 0)) {
            rect(buffer, x * (base_tile_width + 2) - 1, y * (base_tile_height + 2) - 1,
                x * (base_tile_width + 2) + base_tile_width, y * (base_tile_height + 2) + base_tile_height,
                36);
            x--;
            rect(buffer, x * (base_tile_width + 2) - 1, y * (base_tile_height + 2) - 1,
                x * (base_tile_width + 2) + base_tile_width, y * (base_tile_height + 2) + base_tile_height,
                36);
        }
        if (editor_press(scan_code::KEY_RIGHT) && x + 1 < tiles_per_row
            && x + 1 + (row_y + y) * tiles_per_row < map->GetNumTiles()) {
            rect(buffer, x * (base_tile_width + 2) - 1, y * (base_tile_height + 2) - 1,
                x * (base_tile_width + 2) + base_tile_width, y * (base_tile_height + 2) + base_tile_height,
                36);
            x++;
            rect(buffer, x * (base_tile_width + 2) - 1, y * (base_tile_height + 2) - 1,
                x * (base_tile_width + 2) + base_tile_width, y * (base_tile_height + 2) + base_tile_height,
                36);
        }
        if (editor_press(scan_code::KEY_DOWN) != 0U) {
            if (y >= tiles_per_column - 1) {
                if (x + (row_y + y + 1) * tiles_per_row < map->GetNumTiles()) {
                    row_y++;
                }
                DrawTileSelectionMap(row_y);
            } else {
                rect(buffer, x * (base_tile_width + 2) - 1, y * (base_tile_height + 2) - 1,
                    x * (base_tile_width + 2) + base_tile_width, y * (base_tile_height + 2) + base_tile_height,
                    36);
                if ((x + (row_y + y + 1) * tiles_per_row) < map->GetNumTiles()) {
                    y++;
                }
            }
            rect(buffer, x * (base_tile_width + 2) - 1, y * (base_tile_height + 2) - 1,
                x * (base_tile_width + 2) + base_tile_width, y * (base_tile_height + 2) + base_tile_height,
                36);
        }
        if (editor_press(scan_code::KEY_UP) != 0U) {
            if ((y == 0) && (row_y != 0)) {
                row_y--;
                DrawTileSelectionMap(row_y);
            } else {
                rect(buffer, x * (base_tile_width + 2) - 1, y * (base_tile_height + 2) - 1,
                    x * (base_tile_width + 2) + base_tile_width, y * (base_tile_height + 2) + base_tile_height,
                    36);
                if (y != 0) {
                    y--;
                }
            }
            rect(buffer, x * (base_tile_width + 2) - 1, y * (base_tile_height + 2) - 1,
                x * (base_tile_width + 2) + base_tile_width, y * (base_tile_height + 2) + base_tile_height,
                36);
        }
        if (editor_key(scan_code::KEY_SPACE) != 0U) {
            if (mode == Mode::background) {
                cursor_x = (cursor_x * background_width()) / (base_tile_width - 1);
                cursor_y = (cursor_y * background_height()) / base_tile_side_height;
            }
            mode = Mode::tiles;
            num = (x + (row_y + y) * tiles_per_row);
            wait_key_release(scan_code::KEY_SPACE);
            break;
        }
        if (editor_key(scan_code::KEY_TAB) != 0U) {
            wait_key_release(scan_code::KEY_TAB);
            break;
        }
        blit(buffer, screen, 0, 0, 0, 0, screen_width, screen_height);
    }
    xor_mode(0);
    wait_key_release(scan_code::KEY_ESC);
}

void Editor::DrawBackgroundSelectionMap(int start_row)
{
    int n = 0;
    int x = 1;
    int y = 1;
    n = start_row * 2;
    //n = 0;

    clear(buffer);
    while (n < map->GetBGNumTiles() && y < screen_height) {
        blit(map->GetBGTile(n), buffer, 0, 0, x, y, base_background_width, base_background_height);
        x += base_background_width + 1;
        if (x + base_background_width > 320) {
            x = 1;
            y += base_background_height + 2;
        }
        n++;
    }
}

void Editor::SelectBackground()
{
    if (map->GetBGNumTiles() == 0) { //inga bakgrunder tillgängliga
        return;
    }

    const int selected = mode == Mode::background ? std::clamp<int>(num, 0, map->GetBGNumTiles() - 1) : 0;
    int x = selected % 2;
    int y = 0;
    int start_row = selected / 2;

    DrawBackgroundSelectionMap(start_row);
    wait_key_release(scan_code::KEY_TAB);
    xor_mode(1);
    rect(buffer, x * (base_background_width + 1), y * (base_background_height + 1),
        x * (base_background_width + 1) + base_background_width + 1,
        y * (base_background_height + 1) + base_background_height + 1,
        36);
    while (editor_key(scan_code::KEY_ESC) == 0U) {
        editor_wait(100);
        if (editor_press(scan_code::KEY_LEFT) != 0U) {
            rect(buffer, x * (base_background_width + 1), y * (base_background_height + 1),
                x * (base_background_width + 1) + base_background_width + 1,
                y * (base_background_height + 1) + base_background_height + 1,
                36);
            if (x != 0) {
                x--;
            }
            rect(buffer, x * (base_background_width + 1), y * (base_background_height + 1),
                x * (base_background_width + 1) + base_background_width + 1,
                y * (base_background_height + 1) + base_background_height + 1,
                36);
        }
        if (editor_press(scan_code::KEY_RIGHT) != 0U) {
            rect(buffer, x * (base_background_width + 1), y * (base_background_height + 1),
                x * (base_background_width + 1) + base_background_width + 1,
                y * (base_background_height + 1) + base_background_height + 1,
                36);
            if (x < 1) {
                x++;
            }
            rect(buffer, x * (base_background_width + 1), y * (base_background_height + 1),
                x * (base_background_width + 1) + base_background_width + 1,
                y * (base_background_height + 1) + base_background_height + 1,
                36);
        }
        if (editor_press(scan_code::KEY_UP) != 0U) {
            rect(buffer, x * (base_background_width + 1), y * (base_background_height + 1),
                x * (base_background_width + 1) + base_background_width + 1,
                y * (base_background_height + 1) + base_background_height + 1,
                36);
            if (y == 0 && start_row > 0) {
                start_row--;
                DrawBackgroundSelectionMap(start_row);
            } else if (y > 0) {
                y--;
            }
            rect(buffer, x * (base_background_width + 1), y * (base_background_height + 1),
                x * (base_background_width + 1) + base_background_width + 1,
                y * (base_background_height + 1) + base_background_height + 1,
                36);
        }
        if (editor_press(scan_code::KEY_DOWN) != 0U) {
            rect(buffer, x * (base_background_width + 1), y * (base_background_height + 1),
                x * (base_background_width + 1) + base_background_width + 1,
                y * (base_background_height + 1) + base_background_height + 1,
                36);
            if (y == 1) {
                start_row = std::min(start_row + 1, std::max(0, (map->GetBGNumTiles() - 1) / 2 - 1));
                DrawBackgroundSelectionMap(start_row);
            } else {
                y++;
            }
            rect(buffer, x * (base_background_width + 1), y * (base_background_height + 1),
                x * (base_background_width + 1) + base_background_width + 1,
                y * (base_background_height + 1) + base_background_height + 1,
                36);
        }
        if (editor_key(scan_code::KEY_SPACE) != 0U) {
            num = x + (y + start_row) * 2;
            if (num >= map->GetBGNumTiles()) {
                num = map->GetBGNumTiles() - 1;
            }
            if (mode != Mode::background) {
                cursor_x = (cursor_x * (tile_width() - 1)) / background_width();
                cursor_y = (cursor_y * tile_side_height()) / background_height();
            }
            mode = Mode::background;
            wait_key_release(scan_code::KEY_SPACE);
            break;
        }
        if (editor_key(scan_code::KEY_TAB) != 0U) {
            wait_key_release(scan_code::KEY_TAB);
            break;
        }
        blit(buffer, screen, 0, 0, 0, 0, screen_width, screen_height);
    }
    xor_mode(0);
    wait_key_release(scan_code::KEY_ESC);
}

void Editor::DrawObjectSelectionMap(int start_row)
{
    int i = start_row;
    int y = 0;
    clear(buffer);
    while (*Objects[i].filename != 0 && y < screen_height) {
        blit(images[i], buffer, 0, 0, (screen_width - images[i]->w) >> 1, y, images[i]->w, images[i]->h);
        y += images[i]->h + 1;
        i++;
    }
}

void Editor::SelectObject()
{
    int i = 0;
    static int y = 0;

    xor_mode(1);
    DrawObjectSelectionMap(y);
    rect(buffer, (screen_width - images[y]->w) >> 1, 0,
        (screen_width + images[y]->w) >> 1, images[y]->h,
        36);
    editor_text(buffer, font, 0, 0, 36, "{}", Objects[y].description);
    wait_key_release(scan_code::KEY_TAB);
    while (editor_key(scan_code::KEY_ESC) == 0U) {
        if ((editor_key(scan_code::KEY_RSHIFT) != 0U) || (editor_key(scan_code::KEY_LSHIFT) != 0U)) { //speeda upp scrollningen
            editor_wait(10);
        } else {
            editor_wait(100);
        }
        blit(buffer, screen, 0, 0, 0, 0, screen_width, screen_height);
        if ((editor_press(scan_code::KEY_DOWN) != 0U) && (*Objects[y + 1].filename != 0)) {
            y++;
            DrawObjectSelectionMap(y);
            rect(buffer, (screen_width - images[y]->w) >> 1, 0,
                (screen_width + images[y]->w) >> 1, images[y]->h,
                36);
            editor_text(buffer, font, 0, 0, 36, "{}", Objects[y].description);
        }
        if ((editor_press(scan_code::KEY_UP) != 0U) && (y != 0)) {
            y--;
            DrawObjectSelectionMap(y);
            rect(buffer, (screen_width - images[y]->w) >> 1, 0,
                (screen_width + images[y]->w) >> 1, images[y]->h,
                36);
            editor_text(buffer, font, 0, 0, 36, "{}", Objects[y].description);
        }
        if (editor_key(scan_code::KEY_SPACE) != 0U) {
            num = y;
            if (mode == Mode::background) {
                cursor_x = (cursor_x * background_width()) / (tile_width() - 1);
                cursor_y = (cursor_y * background_height()) / tile_side_height();
            }
            mode = Mode::objects;
            wait_key_release(scan_code::KEY_SPACE);
            break;
        }
        if (editor_key(scan_code::KEY_TAB) != 0U) {
            wait_key_release(scan_code::KEY_TAB);
            break;
        }
    }
    wait_key_release(scan_code::KEY_ESC);
    xor_mode(0);
}

void Editor::ShowMapStatus()
{
    int i = 0;
    int j = 0;
    int k = 0;
    int temp = 0;
    int n_trans_tiles = 0;
    int n_tiles = 0;
    int n_objects = 0;
    int n_players = 0;
    int n_doors = 0;
    int n_checkp = 0;
    int n_exp_tiles = 0;
    int n_mines = 0;
    int n_boss = 0;
    int bg_exist = 0;
    int bg_warning = 0;

    clear(buffer);
    editor_text(buffer, font, 0, 0, 36, "Collecting data...");
    blit(buffer, screen, 0, 0, 0, 0, screen_width, screen_height);

    for (k = 0; k < 3; k++) {
        for (j = 0; j < map->GetHeight(); j++) {
            for (i = 0; i < map->GetWidth(); i++) {
                if ((temp = map->GetBG(i, j, k)) != 0) {
                    if (is_transparent(temp)) {
                        n_trans_tiles++;
                    } else {
                        n_tiles++;
                    }
                }
                if ((temp = map->GetObj(i, j, k)) != 0) {
                    n_objects++;
                    if (temp == TYPE_PLAYER) {
                        n_players++;
                    } else if (temp == TYPE_DOOR || temp == TYPE_RED_DOOR || temp == TYPE_BLUE_DOOR || temp == TYPE_GREEN_DOOR) {
                        n_doors++;
                    } else if (temp == TYPE_CHECKPOINT) {
                        n_checkp++;
                    } else if (temp == TYPE_BARREL) {
                        n_exp_tiles++;
                    } else if (temp == TYPE_MINE) {
                        n_mines++;
                    } else if (is_boss(temp)) {
                        /*					else if (temp == TYPE_BOSS_SCIENTIST || temp == TYPE_BOSS_SOLDIER ||
                                                temp == TYPE_BOSS_RAMBO || temp == TYPE_BOSS_ARNOLD || temp == TYPE_BOSS_DOLPH ||
						temp == TYPE_BOSS_EINSTEIN || temp == TYPE_BOSS_CRYCHECK || temp == TYPE_BOSS_DR_GREEN)*/
                        n_boss++;
                    }
                }
            }
        }
    }
    clear(buffer);
    editor_text(buffer, font, 0, 0, 36, "Map size: {}x{}", map->GetWidth(), map->GetHeight());
    editor_text(buffer, font, 0, 15, 36, "Num Tiles: {}", n_tiles);
    editor_text(buffer, font, 0, 30, 36, "Num Transparent Tiles: {}", n_trans_tiles);
    editor_text(buffer, font, 0, 45, 36, "Total Tiles: {}", n_tiles + n_trans_tiles);
    editor_text(buffer, font, 0, 60, 36, "Num Explosive Tiles: {}", n_exp_tiles);
    editor_text(buffer, font, 0, 75, 36, "Num Objects: {}", n_objects);
    editor_text(buffer, font, 0, 90, 36, "Num Players: {} [{}]", n_players, n_players != 1 ? "WARNING!" : "ok");
    editor_text(buffer, font, 0, 105, 36, "Num Doors: {} [{}]", n_doors, n_doors != 1 ? "WARNING!" : "ok");
    editor_text(buffer, font, 0, 120, 36, "Num Checkpoints: {}", n_checkp);
    editor_text(buffer, font, 0, 135, 36, "Num Mines: {}", n_mines);
    editor_text(buffer, font, 0, 150, 36, "Num Bosses: {} [{}]", n_boss, n_boss != 1 ? "WARNING!" : "ok");
    blit(buffer, screen, 0, 0, 0, 0, screen_width, screen_height);

    while (editor_key(scan_code::KEY_ESC) == 0U) {
        editor_wait(10);
    }
    wait_key_release(scan_code::KEY_ESC);
}

/**************************************************************************/

auto Editor::EditLevel(const std::filesystem::path& source, int xs, int ys) -> int
{
    LoadLevel(source, xs, ys);
    DrawScreen();
    for (;;) {
        try {
            while (editor_key(scan_code::KEY_ESC) == 0U) {
                editor_wait(50);
                if ((editor_press(scan_code::KEY_PGDN) != 0U) && cursor_z < 2) {
                    cursor_z++;
                }
                if ((editor_press(scan_code::KEY_PGUP) != 0U) && (cursor_z != 0)) {
                    cursor_z--;
                }

                if (editor_press(scan_code::KEY_DOWN) != 0U) {
                    if (cursor_y >= visible_rows() - 1) {
                        map_y += cursor_step_y();
                    } else {
                        cursor_y++;
                    }
                }
                if (editor_press(scan_code::KEY_UP) != 0U) {
                    if (cursor_y == 0) {
                        map_y -= cursor_step_y();
                        if (map_y < 0) {
                            map_y = 0;
                        }
                    } else {
                        cursor_y--;
                    }
                }
                if (editor_press(scan_code::KEY_RIGHT) != 0U) {
                    if (cursor_x >= visible_columns() - 1) {
                        map_x += cursor_step_x();
                    } else {
                        cursor_x++;
                    }
                }
                if (editor_press(scan_code::KEY_LEFT) != 0U) {
                    if (cursor_x == 0) {
                        map_x -= cursor_step_x();
                        if (map_x < 0) {
                            map_x = 0;
                        }
                    } else if (cursor_x > 0) {
                        cursor_x--;
                    }
                }
                if (editor_key(scan_code::KEY_TAB) != 0U) {
                    switch (mode) {
                    case Mode::tiles:
                        SelectTile();
                        break;
                    case Mode::objects:
                        SelectObject();
                        break;
                    case Mode::background:
                        SelectBackground();
                        break;
                    case Mode::effects:
                    case Mode::decorations:
                    default:
                        break;
                    }
                }
                if (editor_key(scan_code::KEY_HOME) != 0U) {
                    map_x = 0;
                }
                if (editor_key(scan_code::KEY_F1) != 0U) {
                    SelectTile();
                }

                if (editor_key(scan_code::KEY_F2) != 0U) {
                    SelectBackground();
                }

                if (editor_key(scan_code::KEY_F3) != 0U) {
                    SelectObject();
                }
                if (editor_key(scan_code::KEY_F6) != 0U) {
                    draw_zoomed_out ^= 1;
                    if (!draw_zoomed_out) {
                        map_x *= draw_scale;
                        map_y *= draw_scale;
                        draw_scale = 1;
                    }
                    wait_key_release(scan_code::KEY_F6);
                }
                if (editor_key(scan_code::KEY_F8) != 0U) {
                    ShowMapStatus();
                }

                if (editor_key(scan_code::KEY_F12)) {
                    Save();
                    wait_key_release(scan_code::KEY_F12);
                }
                if (editor_key(scan_code::KEY_F11)) {
                    Save(true);
                    clear_keybuf();
                }
                if (editor_key(scan_code::KEY_F10)) {
                    try {
                        if (ConfirmClose()) {
                            if (const auto path = choose_map(filename, false)) LoadLevel(*path);
                        }
                    } catch (const std::exception& error) {
                        report_error(error);
                    }
                    clear_keybuf();
                }
                ClampView();
                if (editor_key(scan_code::KEY_SPACE) != 0U) {
                    dirty = true;
                    switch (mode) {
                    case Mode::tiles:
                        map->SetBG(cursor_x + (map_x / (tile_width() - 1)), cursor_y + (map_y / tile_side_height()), cursor_z, num + 1);
                        break;
                    case Mode::objects:
                        map->SetObj(cursor_x + (map_x / (tile_width() - 1)), cursor_y + (map_y / tile_side_height()), cursor_z, Objects[num].num);
                        break;
                    case Mode::background:
                        map->SetBackGround(cursor_x + (map_x / background_width()), cursor_y + (map_y / background_height()), num + 1);
                        break;
                    case Mode::effects:
                    case Mode::decorations:
                    default:
                        break;
                    }
                }
                if (editor_key(scan_code::KEY_DEL) != 0U) {
                    dirty = true;
                    switch (mode) {
                    case Mode::tiles:
                        map->SetBG(cursor_x + (map_x / (tile_width() - 1)), cursor_y + (map_y / tile_side_height()), cursor_z, 0);
                        break;
                    case Mode::objects:
                        map->SetObj(cursor_x + (map_x / (tile_width() - 1)), cursor_y + (map_y / tile_side_height()), cursor_z, 0);
                        break;
                    case Mode::background:
                        map->SetBackGround(cursor_x + (map_x / background_width()), cursor_y + (map_y / background_height()), 0);
                        break;
                    case Mode::effects:
                    case Mode::decorations:
                    default:
                        break;
                    }
                }
                if (editor_press(scan_code::KEY_PLUS_PAD) != 0U) {
                    if (draw_zoomed_out != 0) {
                        const auto old_scale = draw_scale;
                        draw_scale++;
                        if (draw_scale > max_zoom_level) {
                            draw_scale = max_zoom_level;
                        }
                        map_x = map_x * old_scale / draw_scale;
                        map_y = map_y * old_scale / draw_scale;
                    } else {
                        num++;
                        switch (mode) {
                        case Mode::background:
                            num %= map->GetBGNumTiles();
                            break;
                        case Mode::tiles:
                            num %= map->GetNumTiles();
                            break;
                        case Mode::objects:
                            num %= num_objects;
                            break;
                        }
                    }
                }
                if (editor_press(scan_code::KEY_MINUS_PAD) != 0U) {
                    if (draw_zoomed_out != 0) {
                        const auto old_scale = draw_scale;
                        draw_scale--;
                        if (draw_scale <= 0) {
                            draw_scale = 1;
                        }
                        map_x = map_x * old_scale / draw_scale;
                        map_y = map_y * old_scale / draw_scale;
                    } else {
                        num--;
                        if (num < 0) {
                            switch (mode) {
                            case Mode::background:
                                num = map->GetBGNumTiles() - 1;
                                break;
                            case Mode::tiles:
                                num = map->GetNumTiles() - 1;
                                break;
                            case Mode::objects:
                                num = num_objects - 1;
                                break;
                            }
                        }
                    }
                    //                        	num = map->GetNumTiles() - 1;
                }
                if (editor_key(scan_code::KEY_1) != 0U) { //tile lager 1
                    layer_info[0].tiles_on ^= 1;
                    wait_key_release(scan_code::KEY_1);
                }
                if (editor_key(scan_code::KEY_2) != 0U) { //tile lager 2
                    layer_info[1].tiles_on ^= 1;
                    wait_key_release(scan_code::KEY_2);
                }
                if (editor_key(scan_code::KEY_3) != 0U) { //tile lager 3
                    layer_info[2].tiles_on ^= 1;
                    wait_key_release(scan_code::KEY_3);
                }
                if (editor_key(scan_code::KEY_4) != 0U) { //alla tile lager
                    layer_info[0].tiles_on ^= 1;
                    layer_info[1].tiles_on ^= 1;
                    layer_info[2].tiles_on ^= 1;
                    wait_key_release(scan_code::KEY_4);
                }
                if (editor_key(scan_code::KEY_5) != 0U) { //object lager 0
                    layer_info[0].objects_on ^= 1;
                    wait_key_release(scan_code::KEY_5);
                }
                if (editor_key(scan_code::KEY_6) != 0U) { //object lager 1
                    layer_info[1].objects_on ^= 1;
                    wait_key_release(scan_code::KEY_6);
                }
                if (editor_key(scan_code::KEY_7) != 0U) { //object lager 2
                    layer_info[2].objects_on ^= 1;
                    wait_key_release(scan_code::KEY_7);
                }
                if (editor_key(scan_code::KEY_8) != 0U) { //alla object
                    layer_info[0].objects_on ^= 1;
                    layer_info[1].objects_on ^= 1;
                    layer_info[2].objects_on ^= 1;
                    wait_key_release(scan_code::KEY_8);
                }
                ClampView();
                UpdateTitle();
                DrawScreen();
            }
        } catch (const urban::WindowClosed&) {
            // Keep the window and edits alive if the user cancels the close prompt.
        }
        if (ConfirmClose()) break;
        clear_keybuf();
    }
    return 0;
}

/**************************************************************************/

void Editor::LoadLevel(const std::filesystem::path& source, int width, int height)
{
    const bool external = std::filesystem::exists(source);
    auto destination = source;
    if (!external && (!(width || height) || !source.has_parent_path())) {
        const auto folder = urban::user_directory() / L"maps";
        std::filesystem::create_directories(folder);
        destination = folder / source.filename();
    }
    auto next = std::make_unique<Map>();
    if (width || height) {
        if (external || std::filesystem::exists(destination)) {
            throw std::runtime_error("Map already exists; omit dimensions and open its full path to edit it");
        }
        next->NewLevel(width, height);
    } else {
        next->LoadMap(source);
    }
    filename = std::filesystem::absolute(destination);
    map = std::move(next);
    map_x = map_y = cursor_x = cursor_y = cursor_z = 0;
    draw_scale = 1;
    draw_zoomed_out = 0;
    mode = Mode::tiles;
    num = 0;
    dirty = width || height;
    confirm_overwrite = !external;
    set_palette(map->GetPal());
    UpdateTitle();
}

void Editor::UpdateTitle()
{
    window->setTitle(sf::String(L"Urban Level Editor - " + filename.wstring() + (dirty ? L" *" : L"")));
}

bool Editor::Save(bool save_as)
{
    try {
        auto destination = filename;
        if (save_as) {
            const auto chosen = choose_map(filename, true);
            if (!chosen) return false;
            destination = *chosen;
        } else if (confirm_overwrite && std::filesystem::exists(destination)) {
            if (MessageBoxW(window->getSystemHandle(), L"A map already exists at this destination. Replace it?",
                    L"Urban Level Editor", MB_YESNO | MB_ICONWARNING) != IDYES) {
                return false;
            }
        }
        map->SaveMap(destination);
        filename = destination;
        dirty = false;
        confirm_overwrite = false;
        UpdateTitle();
        return true;
    } catch (const std::exception& error) {
        report_error(error);
        return false;
    }
}

bool Editor::ConfirmClose()
{
    if (!dirty) return true;
    const int answer = MessageBoxW(window->getSystemHandle(), L"Save changes to this map?",
        L"Urban Level Editor", MB_YESNOCANCEL | MB_ICONQUESTION);
    if (answer == IDYES) return Save();
    return answer == IDNO;
}

void Editor::ClampView()
{
    const bool background = mode == Mode::background;
    const int step_x = background ? background_width() : tile_width() - 1;
    const int step_y = background ? background_height() : tile_side_height();
    const int width = background ? map->GetWidth() * base_tile_width / base_background_width + 1 : map->GetWidth();
    const int height = background ? std::max(4, map->GetHeight() * base_tile_side_height / base_background_height + 1) : map->GetHeight();
    const int columns = std::max(1, screen_width / step_x);
    const int rows = std::max(1, screen_height / step_y);
    map_x = std::clamp(map_x, 0, std::max(0, width - columns) * step_x);
    map_y = std::clamp(map_y, 0, std::max(0, height - rows) * step_y);
    map_x = map_x / step_x * step_x;
    map_y = map_y / step_y * step_y;
    cursor_x = std::clamp(cursor_x, 0, std::min(columns - 1, width - map_x / step_x - 1));
    cursor_y = std::clamp(cursor_y, 0, std::min(rows - 1, height - map_y / step_y - 1));
}

void Editor::DrawCursor(UrbanBitmap* buffer)
{
    int temp = 0;
    editor_text(buffer, font, 0, 0, 36, "X: {} ({})", cursor_x + map_x / (tile_width() - 1), map->GetWidth());
    editor_text(buffer, font, 0, 15, 36, "Y: {} ({})", cursor_y + map_y / tile_side_height(), map->GetHeight());
    editor_text(buffer, font, 0, 30, 36, "Z: {}", cursor_z);

    if (mode == Mode::background) {
        xor_mode(1);
        rect(buffer, cursor_x * background_width(), cursor_y * background_height(),
            (cursor_x + 1) * background_width(), (cursor_y + 1) * background_height(), 36);
        line(buffer, cursor_x * background_width(), cursor_y * background_height(),
            (cursor_x + 1) * background_width(), (cursor_y + 1) * background_height(), 36);
        line(buffer, (cursor_x + 1) * background_width(), cursor_y * background_height(),
            cursor_x * background_width(), (cursor_y + 1) * background_height(), 36);

        xor_mode(0);
    } else {
        /* Ritar ut markören */
        int rect_xstart = cursor_x * (tile_width() - 1);
        int rect_ystart = cursor_y * tile_side_height() + (tile_top_height() - 1) * cursor_z;

        xor_mode(1);
        rect(buffer, rect_xstart, rect_ystart,
            rect_xstart + tile_width() - 1,
            rect_ystart + tile_top_height(), 36);
        rect(buffer, rect_xstart, rect_ystart + tile_side_height(),
            rect_xstart + tile_width() - 1,

            rect_ystart + tile_top_height() + tile_side_height() - 1, 36);
        line(buffer, rect_xstart, rect_ystart + tile_top_height() + 1,
            rect_xstart, rect_ystart + tile_side_height() - 1, 36);
        line(buffer, rect_xstart + tile_width() - 1, rect_ystart + tile_top_height() + 1, rect_xstart + tile_width() - 1, rect_ystart + tile_side_height() - 1, 36);

        switch (mode) {
        case Mode::tiles:
            blit(map->GetTile(num), buffer,
                0, 0, 300 - base_tile_width,
                0, base_tile_width, base_tile_height);
            break;
        case Mode::objects:
            masked_blit(images[num], buffer, 0, 0,
                300 - images[num]->w, 0,
                images[num]->w, images[num]->h);
            if ((temp = map->GetObj((cursor_x + map_x / (tile_width() - 1)), (cursor_y + map_y / tile_side_height()), cursor_z)) != 0) {
                temp = Obj2Num(temp);
                xor_mode(0);
                line(buffer, 0, cursor_y * (tile_side_height()) + (tile_top_height() - 1) * cursor_z - (images[temp]->h >> 1),
                    screen_width, cursor_y * (tile_side_height()) + (tile_top_height() - 1) * cursor_z - (images[temp]->h >> 1), 36);
                line(buffer, cursor_x * (tile_width() - 1), 0,
                    cursor_x * (tile_width() - 1), screen_height, 36);
                xor_mode(1);
            }
            break;
        default:
            break;
        }
    }

    //        editor_text(buffer, font, rect_xstart + tile_width() + 1,
    //        rect_ystart, 36, "%d", cursor_z);
    xor_mode(0);
}

/**************************************************************************/

auto Editor::Obj2Num(int o) -> int
{
    int i = 0;
    while ((*Objects[i].filename != 0) && Objects[i].num != o) {
        i++;
    }

    if (Objects[i].num == o) {
        return i;
    }

    return 0;
}
// draw_level: Ritar upp kartan på skärmen, med start på start_x och start_y.

void Editor::DrawScreen()
{
    int i = 0;
    int j = 0;
    int k = 0;
    int bgstartx = map_x / background_width();
    int bgstarty = map_y / background_height();
    int bgoffsetx = (bgstartx * background_width()) - map_x;
    int bgoffsety = (bgstarty * background_height()) - map_y;
    int kalle3 = 0;
    int temp = 0;
    int ki = 0;
    int numosc = 0;
    int tx = 0;
    int ty = 0;
    int slut_x = 0;
    int slut_y = 0;
    int scale = 0;
    //	UrbanBitmap *buffer = screen;

    /*	if (draw_zoomed_out)
        	scale = draw_scale;
	else
        	scale = 1;*/
    scale = 1;
    int startx = map_x / ((tile_width() / scale) - 1);
    int starty = map_y / (tile_side_height() / scale);
    int offsetx = (startx * (tile_width() / scale)) - map_x;
    int offsety = (starty * tile_side_height() / scale) - map_y;

    clear(buffer);

    //	clear_to_color (buffer, 1);
    for (i = bgstartx; i < (bgstartx + draw_scale * 4); i++) {
        for (j = (bgstarty + draw_scale * 3); j >= bgstarty; j--) {
            if ((kalle3 = map->GetBackGround(i, j)) != 0) {
                stretch_sprite(buffer, map->GetBGTile(kalle3 - 1),
                    (i - bgstartx) * background_width() + bgoffsetx,
                    (j - bgstarty) * background_height() + bgoffsety,
                    background_width(), background_height());
                /*				blit(map->GetBGTile(kalle3 - 1), buffer,
					0, 0, (i - bgstartx) * background_width() + bgoffsetx,
					(j - bgstarty) * background_height() + bgoffsety, background_width(), background_height());*/
                //				background_availible = 1;
            }
        }
    }

    for (k = 0; k < 3; k++) {
        /*		if (editor_key(scan_code::KEY_F1) && k == 0)
			continue;
		if (editor_key(scan_code::KEY_F2) && k == 1)
			continue;
		if (editor_key(scan_code::KEY_F3) && k == 2)
			continue;*/
        ki = (tile_top_height() / scale) * k - k;
        if (layer_info[k].tiles_on != 0) {
            for (i = startx; i < (startx + draw_scale * 14); i++) {
                for (j = (starty + draw_scale * 9); j >= starty; j--) {
                    if (i > map->GetWidth() - 1) {
                        continue;
                    }
                    if (j > map->GetHeight() - 1) {
                        continue;
                    }
                    if ((kalle3 = map->GetBG(i, j, k)) != 0) {
                        stretch_sprite(buffer, map->GetTile(kalle3 - 1),
                            (i - startx) * (tile_width() / scale) + offsetx - i,
                            (j - starty) * (tile_side_height() / scale) + offsety + ki,
                            tile_width() / scale, tile_height() / scale);
                    }
                }
            }
            /*							masked_blit(map->GetTile(kalle3 - 1), buffer,
								0, 0, (i - startx) * tile_width() + offsetx - i,
								(j - starty) * tile_side_height() + offsety + ki, tile_width(), tile_height());
							stretch_blit(map->GetTile(kalle3 - 1), buffer,
                                0, 0, tile_width(), tile_height(),
								(i - startx) * tile_width() + offsetx - i,
								(j - starty) * tile_side_height() + offsety + ki,
                                                                tile_width() / scale, tile_height() / scale);*/
            //					                  int dest_x, dest_y, dest_width, dest_height);
            /*							blit(map->GetTile(kalle3 - 1), buffer,
								0, 0, (i - startx) * tile_width() + offsetx - i,
								(j - starty) * tile_side_height() + offsety + ki, tile_width(), tile_height());*/
            //					}
        }
        if (layer_info[k].objects_on != 0) {
            for (i = startx; i < (startx + draw_scale * 14); i++) {
                for (j = (starty + draw_scale * 9); j >= starty; j--) {
                    if (i > map->GetWidth() - 1) {
                        continue;
                    }
                    if (j > map->GetHeight() - 1) {
                        continue;
                    }
                    if ((kalle3 = map->GetObj(i, j, k)) != 0) {
                        kalle3 = Obj2Num(kalle3);
                        stretch_sprite(buffer, images[kalle3],
                            (tx = (i - startx) * tile_width() + offsetx - i - ((images[kalle3]->w / draw_scale) >> 1)),
                            (ty = (j - starty) * tile_side_height() + offsety + ki + (tile_top_height() >> 1) - (images[kalle3]->h / draw_scale)),
                            images[kalle3]->w / draw_scale, images[kalle3]->h / draw_scale);
                        /*               	        	                masked_blit(images[kalle3], buffer, 0, 0,
							(tx = (i - startx) * tile_width() + offsetx - (images[kalle3]->w >> 1) - i),
                                (ty = (j - starty) * tile_side_height() + offsety + ki + (tile_top_height() >> 1) - images[kalle3]->h),
       	                        	                images[kalle3]->w, images[kalle3]->h);*/
                        //						xor_mode(1);
                        if (draw_scale == 1) {
                            if (is_boss(kalle3)) {
                                editor_text(buffer, font, tx, ty, 36, "{}{}", k, 'B');
                            } else {
                                editor_text(buffer, font, tx, ty, 36, "{}", k);
                            }
                        }
                        //       	                                        xor_mode(0);
                    }
                }
            }
        }
    }

    /*	editor_text(buffer, font, 200, 30, 15, "Objects %d", num_objects);
	editor_text(buffer, font, 200, 45, 15, "Decor %d", (ringbuffer) ? MAX_DEKORATION_OBJECTS : num_dekorations);
	editor_text(buffer, font, 200, 60, 15, "Effect %d", num_effects);
	editor_text(buffer, font, 200, 75, 15, "Numobjs %d", numosc);
	editor_text(buffer, font, 0, 45, 15, "Frames/s %ld", n);*/
    DrawCursor(buffer);
    blit(buffer, screen, 0, 0, 0, 0, screen_width, screen_height);
}
