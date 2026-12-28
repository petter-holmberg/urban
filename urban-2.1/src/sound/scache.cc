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
#include "scache.h"
#include "game.h"
#include "paths.h"
#include <allegro.h>
#include <mikmod.h>
#include <string_view>
#include <vector>
#include <cstring>
#include <limits>

namespace {
SAMPLE* load_wave(const std::vector<char>& bytes)
{
    if (bytes.size() < 12 ||
        std::memcmp(bytes.data(), "RIFF", 4) || std::memcmp(bytes.data() + 8, "WAVE", 4)) {
        throw std::runtime_error("Invalid WAV file");
    }
    auto byte = [&](size_t offset) { return static_cast<unsigned char>(bytes.at(offset)); };
    auto word = [&](size_t offset) {
        return static_cast<unsigned int>(byte(offset)) | (static_cast<unsigned int>(byte(offset + 1)) << 8);
    };
    auto dword = [&](size_t offset) { return word(offset) | (word(offset + 2) << 16); };
    size_t data = 0, length = 0;
    unsigned int channels = 0, rate = 0, bits = 0;
    for (size_t offset = 12; offset + 8 <= bytes.size();) {
        const size_t size = dword(offset + 4);
        if (size > bytes.size() - offset - 8) {
            throw std::runtime_error("Truncated WAV chunk");
        }
        if (!std::memcmp(bytes.data() + offset, "fmt ", 4)) {
            if (size < 16 || word(offset + 8) != 1) {
                throw std::runtime_error("Only PCM WAV samples are supported");
            }
            channels = word(offset + 10);
            rate = dword(offset + 12);
            bits = word(offset + 22);
        } else if (!std::memcmp(bytes.data() + offset, "data", 4)) {
            data = offset + 8;
            length = size;
        }
        offset += 8 + size + size % 2;
    }
    if (!data || !rate || (channels != 1 && channels != 2) || (bits != 8 && bits != 16) ||
        !length || length % (channels * bits / 8) || length > std::numeric_limits<int>::max()) {
        throw std::runtime_error("Unsupported WAV sample layout");
    }
    if (channels == 1) {
        return Sample_LoadRawMem(bytes.data() + data,
            static_cast<int>(length), rate, 0, bits == 16 ? SF_16BITS | SF_SIGNED : 0);
    }
    // MikMod's WAV loader only accepts mono. Mix both channels of the original
    // stereo weapon6.wav at load time, leaving the distributed asset unchanged.
    std::vector<int16_t> mono(length / (channels * bits / 8));
    for (size_t i = 0; i < mono.size(); ++i) {
        int left, right;
        if (bits == 16) {
            left = static_cast<int16_t>(word(data + i * 4));
            right = static_cast<int16_t>(word(data + i * 4 + 2));
        } else {
            left = (static_cast<int>(byte(data + i * 2)) - 128) * 256;
            right = (static_cast<int>(byte(data + i * 2 + 1)) - 128) * 256;
        }
        mono[i] = static_cast<int16_t>((left + right) / 2);
    }
    return Sample_LoadRawMem(reinterpret_cast<const char*>(mono.data()),
        static_cast<int>(mono.size() * sizeof(int16_t)), rate, 0, SF_16BITS | SF_SIGNED);
}
}

/***************************************************************************/
SoundCache::SoundCache()
{
    num_samples = 0;
    max_samples = 5;

    cache.resize(max_samples);
}

/***************************************************************************/
SoundCache::~SoundCache()
{
    Clear();
}

void SampleDeleter::operator()(SAMPLE* sample) const
{
    Sample_Free(sample);
}

void SoundCache::Clear()
{
    cache.clear();
    num_samples = max_samples = 0;
}
/***************************************************************************/
auto SoundCache::FindEntry(std::string_view filename) -> SCacheEntry*
{
    for (int i = 0; i < num_samples; i++) {
        if (filename == cache[i].filename) {
            return &cache[i];
        }
    }
    return nullptr;
}
/***************************************************************************/
auto SoundCache::GetSample(const char* filename) -> SAMPLE*
{
    const std::string pathname = filename;
    SCacheEntry* entry = nullptr;
    // Allready in cache
    if ((entry = FindEntry(pathname)) != nullptr) {
        return entry->sample.get();

    } // Need more entries?
    if (num_samples == max_samples) {
        max_samples += 5;
        cache.resize(max_samples);
    }
    entry = &cache[num_samples];
    const auto bytes = urban::read_binary_file(urban::asset_directory() / L"snd" / filename);
    entry->sample.reset(load_wave(bytes));
    entry->filename = pathname;
    if (!entry->sample) {
        throw std::runtime_error("Cannot load sample " + pathname + ": " + MikMod_strerror(MikMod_errno));
    }

    ++num_samples;
    return entry->sample.get();
}
/***************************************************************************/
