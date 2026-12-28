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

    FLC-player
    Copyright (C) 1999  Thomas Nyberg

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

    Contact the author:
    Snailmail:
    Thomas Nyberg
    Br?nnbergsv?gen 21b
    92136 Lycksele
    Sweden

    or email:

    thomas.nyberg@usa.net


    This code is partly based on code privided by Shawn Hargreaves, found
    in Allegro. He based his work upon Jonathan Tarbox FLI/FLC-player.

*****************************************************************************/
#include "allegro.h"
#include "paths.h"
#include <algorithm>

inline constexpr auto FLC_MAGIC = 0xaf12;
inline constexpr auto HEADER_FLAGS = 0x0003;
inline constexpr auto PREFIX_TYPE = 0xf100;
inline constexpr auto FRAME_TYPE = 0xf1fa;

inline constexpr auto FLI_COLOR256 = 0x0004;
inline constexpr auto FLI_SS2 = 0x0007;
inline constexpr auto FLI_COLOR = 0x000b;
inline constexpr auto FLI_LC = 0x000c;
inline constexpr auto FLI_BLACK = 0x000d;
inline constexpr auto FLI_BRUN = 0x000f;
inline constexpr auto FLI_COPY = 0x0010;
inline constexpr auto FLI_PSTAMP = 0x0012;

#pragma pack(push, 1)
struct flc_header {
    uint32_t size;
    uint16_t magic;
    uint16_t n_frames;
    uint16_t width;
    uint16_t height;
    uint16_t depth;
    uint16_t flags;
    uint32_t speed;
    int16_t res0;
    int32_t c_time;
    int32_t res3;
    int32_t res4;
    int32_t res5;
    int16_t aspectx;
    int16_t aspecty;
    char res[38];
    int32_t oframe1;
    int32_t oframe2;
    char res2[40];
};

struct prefix_chunk {
    int32_t size;
    int16_t type;
    int16_t n_chunks;
    char res[8];
};

struct frame_chunk {
    int32_t size;
    int16_t type;
    int16_t n_chunks;
    char res[8];
};

struct frame_header {
    int32_t size;
    int16_t type;
};
#pragma pack(pop)
static_assert(sizeof(flc_header) == 128);
static_assert(sizeof(prefix_chunk) == 16);
static_assert(sizeof(frame_chunk) == 16);
static_assert(sizeof(frame_header) == 6);

size_t flc_offset = 0;
std::span<const char> flc_memory_buffer;

flc_header flc_h;
prefix_chunk prefix_c;
frame_chunk frame_c;
prefix_chunk chunk;
frame_header frame_h;
UrbanBitmap* flc_bitmap = nullptr;
static Bitmap flc_bitmap_owner;
UrbanBitmap* target_bitmap = nullptr;
int (*flc_callback)() = nullptr;

static void read_flc_data(char* buffer, int count)
{
    if (count < 0 || static_cast<size_t>(count) > flc_memory_buffer.size() - flc_offset) {
        throw std::runtime_error("Truncated FLC data");
    }
    std::copy_n(flc_memory_buffer.begin() + flc_offset, count, buffer);
    flc_offset += count;
}

static void seek_flc_data(size_t offset)
{
    if (offset > flc_memory_buffer.size()) throw std::runtime_error("Invalid FLC frame offset");
    flc_offset = offset;
}

static auto flc_read_header() -> int
{
    read_flc_data(reinterpret_cast<char*>(&flc_h), sizeof(flc_header));
    if (flc_h.magic != FLC_MAGIC) {
        throw std::runtime_error("Invalid FLC signature");
    }
    return 0;
}

static auto read_flc_palette() -> int
{
    short num_packets = 0;
    int cc = 0;
    int i = 0;
    int j = 0;
    int num_c = 0;
    unsigned char skip = 0;
    RGB rgb;

    read_flc_data(reinterpret_cast<char*>(&num_packets), 2);
    for (i = 0; i < num_packets; i++) {
        read_flc_data(reinterpret_cast<char*>(&skip), 1);
        cc += skip;
        num_c = 0;
        read_flc_data(reinterpret_cast<char*>(&num_c), 1);
        num_c = num_c == 0 ? 256 : num_c;
        for (j = 0; j < num_c; j++) {
            read_flc_data(reinterpret_cast<char*>(&rgb.r), 1);
            read_flc_data(reinterpret_cast<char*>(&rgb.g), 1);
            read_flc_data(reinterpret_cast<char*>(&rgb.b), 1);
            set_color(cc++, &rgb);
        }
    }
    return 0;
}

static auto read_flc_brun() -> int
{
    int i = 0;
    int x = 0;
    unsigned char num_p = 0;
    char type = 0;
    unsigned char temp = 0;
    for (i = 0; i < flc_h.height; i++) {
        read_flc_data(reinterpret_cast<char*>(&num_p), 1); //skit-v?rde
        x = 0;
        while (x < flc_h.width) {
            read_flc_data(&type, 1);
            if (type < 0) {
                read_flc_data(reinterpret_cast<char*>(&flc_bitmap->dat[(flc_bitmap->w * i) + x]), -type);
                x -= type;
            } else if (type > 0) {
                read_flc_data(reinterpret_cast<char*>(&temp), 1);
                //                                        for (j = 0;j < type;j++, x++)
                std::fill(
                    reinterpret_cast<unsigned char*>(&flc_bitmap->dat[(flc_bitmap->w * i) + x]),
                    reinterpret_cast<unsigned char*>(&flc_bitmap->dat[(flc_bitmap->w * i) + x]) + type,
                    temp);
                //                                        	*(flc_bitmap->line[i] + x) = temp;
                x += type;
            }
        }
    }
    return 0;
}

auto read_flc_ss2() -> int
{
    short num_lines = 0;
    short num_packets = 0;
    int y = 0;
    int x = 0;
    unsigned char temp = 0;
    char count = 0;
    short tmp2 = 0;
    int i = 0;

    read_flc_data(reinterpret_cast<char*>(&num_lines), 2);
    while (num_lines-- > 0) {
        read_flc_data(reinterpret_cast<char*>(&num_packets), 2);
        while (num_packets < 0) {
            if ((num_packets & 0x4000) != 0) {
                y -= num_packets;
            } else {
                flc_bitmap->dat[(flc_bitmap->w * y) + flc_bitmap->w - 1] = num_packets & 0xff;
            }
            read_flc_data(reinterpret_cast<char*>(&num_packets), 2);
        }
        x = 0;
        while (num_packets-- > 0) {
            read_flc_data(reinterpret_cast<char*>(&temp), 1);
            x += temp;
            read_flc_data(reinterpret_cast<char*>(&count), 1);
            if (count > 0) {
                read_flc_data(reinterpret_cast<char*>(&flc_bitmap->dat[(flc_bitmap->w * y) + x]), count * 2);
                x += count * 2;
            } else if (count < 0) {
                read_flc_data(reinterpret_cast<char*>(&tmp2), 2);
                count = -count;
                for (i = 0; i < count * 2; i++) {
                    *((short*)(&flc_bitmap->dat[flc_bitmap->w * y] + x + i)) = tmp2;
                }
                x += count * 2;
            }
        }
        y++;
    }
    return 0;
}

static auto next_frame() -> int
{
    int j = 0;

    for (j = 0; j < chunk.n_chunks; j++) {
        read_flc_data(reinterpret_cast<char*>(&frame_h), sizeof(frame_header));
        switch (frame_h.type) {
        case FLI_COLOR256:
        /* fallthrough */
        case FLI_COLOR:
            read_flc_palette();
            break;
        case FLI_BLACK:
            clear(screen);
            break;
        case FLI_COPY: //st?ds ej
            break;
        case FLI_BRUN:
            read_flc_brun();
            break;
        case FLI_LC: //st?ds ej
            break;
        case FLI_SS2:
            read_flc_ss2();
            break;
        default:
            break;
        }
    }
    return 0;
}

static void do_flc_play(int loop)
{
    int i = 0;
    int ret = 0;

    for (;;) {
        seek_flc_data(flc_h.oframe1);

        for (i = 0; i < flc_h.n_frames; i++) {
            read_flc_data(reinterpret_cast<char*>(&chunk), sizeof(frame_chunk));
            next_frame();
            blit(flc_bitmap, target_bitmap, 0, 0, 0, 0, 320, 240);

            if (flc_callback != nullptr) {
                if ((ret = flc_callback()) != 0) {
                    return;
                }
            }
        }
        if (loop == 0) {
            break;
        }
    }
}

auto play_fli(const std::filesystem::path& filename, UrbanBitmap* bmp, int loop, int (*callback)()) -> int
{
    const auto bytes = urban::read_binary_file(filename);
    return play_memory_fli(bytes, bmp, loop, callback);
}

auto play_memory_fli(std::span<const char> fli_data, UrbanBitmap* bmp, int loop, int (*callback)()) -> int
{
    flc_memory_buffer = fli_data;
    flc_offset = 0;
    struct ResetInput {
        ~ResetInput() { flc_memory_buffer = {}; flc_offset = 0; }
    } reset_input;

    flc_read_header();
    if (flc_bitmap == nullptr) {
        flc_bitmap_owner.reset(create_bitmap(320, 240));
        flc_bitmap = flc_bitmap_owner.get();
    }
    flc_callback = callback;
    target_bitmap = bmp;
    if (target_bitmap == nullptr) {
        return -1;
    }

    do_flc_play(loop);

    return 0;
}
