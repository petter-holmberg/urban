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

    Libggi gfx driver.
    Copyright (C) 1999  Jonas Borgström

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

    Contact the author my mail:

    Jonas Borgström
    Bondevägen 6
    92332 Storuman
    Sweden

    or email:

    jonas_b@bitsmart.com
 *
*****************************************************************************/
#ifndef __GFX_H__
#define __GFX_H__

#include "keyinfo.h"
#include <SFML/Graphics.hpp>
#include <SFML/Window.hpp>
#include <array>
#include <random>
#include <span>
#include <filesystem>
#include <memory>
#include <vector>

// Keep a 31-bit generator: MSVC's rand() only supplies 15 random bits.
inline std::mt19937 urban_random_engine;
inline long random() { return static_cast<long>(urban_random_engine() >> 1); }
inline void srandom(unsigned int seed) { urban_random_engine.seed(seed); }

struct RGB {
    unsigned char r, g, b;
    unsigned char filler;
};

inline constexpr auto PAL_SIZE = 256;

using PALETTE = std::array<RGB, PAL_SIZE>;

extern PALETTE black_palette;

/* a bitmap structure */
struct UrbanBitmap {
    UrbanBitmap() = default;
    UrbanBitmap(const UrbanBitmap&) = delete;
    UrbanBitmap& operator=(const UrbanBitmap&) = delete;
    UrbanBitmap(UrbanBitmap&&) = delete;
    UrbanBitmap& operator=(UrbanBitmap&&) = delete;
    int w {}, h {};
    int stride {};
    std::vector<char> pixels;
    std::vector<char*> rows;
    // Borrowed compatibility views into the owned pixel and row buffers.
    char* dat {};
    char** line {};

    sf::Texture texture {};
    sf::Sprite vis {};
    sf::Color pal[PAL_SIZE];
};
using Bitmap = std::unique_ptr<UrbanBitmap>;

inline constexpr auto FONT_SIZE = 224; /* number of characters in a font */

struct FONT_8x8 /* a simple 8x8 font */
{
    unsigned char dat[FONT_SIZE][8];
};

struct FONT_8x16 /* a simple 8x16 font */
{
    unsigned char dat[FONT_SIZE][16];
};

struct FONT_PROP /* a proportional font */
{
    UrbanBitmap* dat[FONT_SIZE];
    void (*render)(UrbanBitmap* bmp, UrbanBitmap* sprite, int x, int y, int color);
};

struct FONT /* can be either */
{
    int height;
    union {
        FONT_8x8* dat_8x8;
        FONT_8x16* dat_8x16;
        FONT_PROP* dat_prop;
    } dat;
};

template <typename T>
constexpr auto get16(T x)
{
    return (x[1] << 8) | x[0];
}

inline constexpr auto GFX_MODEX = 0;
inline constexpr auto GFX_WINDOWED = 1;
inline constexpr auto GFX_TEXT = 0;
inline constexpr auto GFX_AUTODETECT = 0;

int vsync();
int play_memory_fli(std::span<const char> fli_data, UrbanBitmap* bmp, int loop, int (*callback)());
int play_fli(const std::filesystem::path& filename, UrbanBitmap* bmp, int loop, int (*callback)());
int allegro_init();
int install_keyboard();
void keyboard_update();
void keyboard_reset();
int set_gfx_mode(int mode, int w, int h, int a, int b);
int set_palette(const PALETTE& p);
void blit(UrbanBitmap* source, UrbanBitmap* dest, int source_x, int source_y, int dest_x, int dest_y, int width, int height);
void stretch_blit(UrbanBitmap* source, UrbanBitmap* dest, int source_x, int source_y, int s_w, int s_h, int dest_x, int dest_y, int d_w, int d_h);
void masked_blit(UrbanBitmap* source, UrbanBitmap* dest, int source_x, int source_y, int dest_x, int dest_y, int width, int height);
void destroy_bitmap(UrbanBitmap* bmp);
void clear_keybuf();
scan_code readkey(bool allow_gamepad_navigation = true);
char readtext();
UrbanBitmap* create_bitmap(int w, int h);
void textout(UrbanBitmap* bmp, FONT* f, char* str, int x, int y, int color);
void textout_centre(UrbanBitmap* bmp, FONT* f, char* str, int x, int y, int color);
void clear(UrbanBitmap* bmp);
void clear_to_color(UrbanBitmap* bmp, int color);
void putpixel(UrbanBitmap* bmp, int x, int y, int c);
void line(UrbanBitmap* bmp, int x1, int y1, int x2, int y2, int color);
void rect(UrbanBitmap* bmp, int x1, int y1, int x2, int y2, int color);
void rectfill(UrbanBitmap* bmp, int x, int y, int x2, int y2, int c);
UrbanBitmap* load_bitmap(const char* name, PALETTE palette);
int set_color(int, RGB* rgb);
int install_int_ex(void (*proc)(), long speed);
int install_int(void (*proc)(), long speed);
void remove_int(void (*proc)());
void textprintf(UrbanBitmap* bmp, FONT* f, int x, int y, int color, const char* format, ...);
void fade_in(const PALETTE& p, int speed);
void fade_out(int speed);
void fade_from_range(const PALETTE& source, const PALETTE& dest, int speed, int from, int to);
void rest(long time);
void get_palette(PALETTE& p);
void fade_interpolate(const PALETTE& src, const PALETTE& dest, PALETTE& out, int pos, int start, int end);
int keypressed();
void stretch_sprite(UrbanBitmap* bmp, UrbanBitmap* sprite, int x, int y, int w, int h);
void xor_mode(int on);

extern sf::RenderWindow* window;
extern UrbanBitmap* screen;
extern FONT* font;
extern std::array<bool, 128> key;

#endif
