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
#include "datfile.h"
#include "allegro.h"
#include "game.h"
#include "icache.h"
#include "paths.h"
#include <string>
#include <vector>
#include <algorithm>
#include <spanstream>

struct pcx_header {
    uint8_t manufacturer;
    uint8_t version;
    uint8_t encoding;
    uint8_t bits_per_pixel;
    uint8_t xmin[2], ymin[2];
    uint8_t xmax[2], ymax[2];
    uint8_t hres[2];
    uint8_t vres[2];

    uint8_t palette16[48];
    uint8_t reserved;
    uint8_t color_planes;
    uint8_t bytes_per_line[2];
    uint8_t palette_type[2];
    uint8_t filler[58];
};
static_assert(sizeof(pcx_header) == 128);

/***************************************************************************/
auto datfile::load_file_to_memory(std::string_view filename) -> std::vector<char>
{
    const auto entry = std::find_if(entries.begin(), entries.end(),
        [&](const dat_entry& value) { return filename == value.filename; });
    if (entry == entries.end()) throw std::runtime_error("File not found in archive: " + std::string(filename));
    std::vector<char> bytes(entry->size);
    file.clear();
    file.seekg(entry->offset);
    if (!bytes.empty()) file.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return bytes;
}
/***************************************************************************/
auto datfile::load_pcx(const std::string& filename, PALETTE& pal) -> UrbanBitmap*
{
    pcx_header header {};
    int32_t i = 0;
    int32_t j = 0;
    int32_t c = 0;
    int32_t err = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    uint8_t palbuf[4];
    UrbanBitmap* bmp = nullptr;
    err = 0;
    auto bytes = load_file_to_memory(filename);
    std::ispanstream input { std::span<char>(bytes) };
    if (!input.read(reinterpret_cast<char*>(&header), sizeof(header))) {
        throw std::runtime_error("Truncated PCX header: " + filename);
    }

    width = get16(header.xmax) - get16(header.xmin) + 1;
    height = get16(header.ymax) - get16(header.ymin) + 1;
    const auto stride = get16(header.bytes_per_line);
    if (header.bits_per_pixel != 8 || header.color_planes != 1 || stride < width || width == 0 || height == 0) {
        throw std::runtime_error("Unsupported PCX layout: " + filename);
    }

    if ((err == 0) && ((bmp = create_bitmap(width, height)) != nullptr)) {
        std::unique_ptr<UrbanBitmap, decltype(&destroy_bitmap)> owner(bmp, destroy_bitmap);
        std::vector<uint8_t> row(stride);

        for (i = 0; i < (signed)height; i++) {
            size_t position = 0;
            while (position < row.size()) {
                c = input.get();
                if (c == EOF) {
                    throw std::runtime_error("Truncated PCX: " + filename);
                }
                j = 1;
                if ((c & 0xC0) == 0xC0) {
                    j = c & 0x3F;
                    c = input.get();
                }
                if (c == EOF || j == 0 || position + j > row.size()) {
                    throw std::runtime_error("Invalid PCX run: " + filename);
                }
                std::fill_n(row.begin() + position, j, static_cast<uint8_t>(c));
                position += j;
            }
            // PCX pads scanlines to an even byte count, which may exceed the visible width.
            std::copy_n(row.begin(), width, bmp->line[i]);
        }

        if (input.get() == 12) {
            for (i = 0; i < 256; i++) {

                if (!input.read(reinterpret_cast<char*>(palbuf), 3)) {
                    throw std::runtime_error("Truncated PCX palette: " + filename);
                }
                pal[i].r = palbuf[0] >> 2;
                pal[i].g = palbuf[1] >> 2;
                pal[i].b = palbuf[2] >> 2;
            }
        } else {
            throw std::runtime_error("Missing PCX palette: " + filename);
        }
        owner.release();
    }
    return bmp;
}
/***************************************************************************/
datfile::datfile(const std::filesystem::path& filename)
    : file(urban::asset_directory() / filename, std::ios::binary | std::ios::ate)
{
    header hdr {};
    file.exceptions(std::ios::failbit | std::ios::badbit);
    const auto size = file.tellg();
    file.seekg(0);
    file.read(reinterpret_cast<char*>(&hdr), sizeof(hdr));
    if (hdr.magic != 0x5552424E) {
        throw std::runtime_error("Not a URBAN datfile");
    }
    if (hdr.num_entries < 0 || hdr.num_entries > 2000 || hdr.dat_start < 0 ||
        static_cast<std::streamoff>(hdr.dat_start) + hdr.num_entries * sizeof(dat_entry) > size) {
        throw std::runtime_error("Invalid URBAN datfile directory");
    }
    entries.resize(hdr.num_entries);
    file.seekg(hdr.dat_start);
    for (auto& entry : entries) {
        file.read(reinterpret_cast<char*>(&entry), sizeof(entry));
        if (entry.offset < 0 || entry.size < 0 ||
            static_cast<std::streamoff>(entry.offset) + entry.size > size ||
            std::find(std::begin(entry.filename), std::end(entry.filename), '\0') == std::end(entry.filename)) {
            throw std::runtime_error("Invalid URBAN datfile entry");
        }
    }
}
