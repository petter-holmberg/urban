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
#include "sound.h"
#include "config.h"
#include "scache.h"
#include "paths.h"
#include "game.h"
#include <allegro.h>
#include <chrono>
#include <cstdio>
#include <mikmod.h>
#include <thread>

extern Config* config;

inline constexpr auto NUM_VOICES = 32;
inline constexpr auto NUM_MOD_VOICES = 12;
inline constexpr auto NUM_SFX_VOICES = NUM_VOICES - NUM_MOD_VOICES;

void ModuleDeleter::operator()(MODULE* module) const
{
    Player_Free(module);
}

Sound::Sound()
{
    current_mod = nullptr;

    if (!is_sound_on() && !is_soundfx_on()) {
        return;
    }
    // The loader list survives MikMod_Exit; registering it twice creates a cycle.
    static std::once_flag registration;
    std::call_once(registration, [] {
        MikMod_RegisterDriver(&drv_win);
        MikMod_RegisterAllLoaders();
    });

    /* initialize the library */
    md_mode = DMODE_SOFT_SNDFX | DMODE_SOFT_MUSIC | DMODE_16BITS;
    md_mixfreq = 22050;

    if (MikMod_Init("") != 0) {
        fprintf(stderr, "Could not initialize sound, reason: %s\n",
            MikMod_strerror(MikMod_errno));

        soundcard = 0;
        return;
    }
    if (MikMod_SetNumVoices(NUM_MOD_VOICES, NUM_SFX_VOICES) != 0 || MikMod_EnableOutput() != 0) {
        fprintf(stderr, "Could not start sound: %s\n", MikMod_strerror(MikMod_errno));
        MikMod_Exit();
        return;
    }
    soundcard = 1;

    try {
        playthread = std::jthread([this](std::stop_token stop) {
            while (!stop.stop_requested()) {
                {
                    std::lock_guard lock(mutex);
                    MikMod_Update();
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        });
    } catch (...) {
        MikMod_DisableOutput();
        MikMod_Exit();
        throw;
    }
}

Sound::~Sound()
{
    if (playthread.joinable()) {
        playthread.request_stop();
        playthread.join();
    }
    if (soundcard) {
        StopMusic();
        MikMod_DisableOutput();
        scache.Clear();
        MikMod_Exit();
    }
}

auto Sound::PlayMusic(std::string_view filename) -> int
{
    std::lock_guard lock(mutex);
    if (soundcard != 0 && is_sound_on()) {
        if (current_mod != nullptr) {
            Player_Stop();
            current_mod.reset();
        }
        auto file = urban::open_file(urban::asset_directory() / filename, L"rb");
        current_mod.reset(Player_LoadFP(file.get(), NUM_MOD_VOICES, 0));
        if (!current_mod) {
            throw std::runtime_error(std::string("Cannot load music ") + std::string(filename) + ": " + MikMod_strerror(MikMod_errno));
        }
        current_mod->wrap = 1;
        Player_Start(current_mod.get());
    }
    return 1;
}

void Sound::StopMusic()
{
    std::lock_guard lock(mutex);
    if (soundcard != 0) {
        Player_Stop();
        current_mod.reset();
    }
}

void Sound::SetMusicVolume(int vol)
{
    std::lock_guard lock(mutex);
    md_musicvolume = vol / 2;
}

int Sound::GetMusicVolume()
{
    std::lock_guard lock(mutex);
    return md_musicvolume * 2;
}

void Sound::LoadSFX(const char* filename)
{
    std::lock_guard lock(mutex);
    if (soundcard != 0 && is_soundfx_on()) {
        scache.GetSample(filename);
    }
}

void Sound::PlaySFX_Critical(const char* filename)
{
    std::lock_guard lock(mutex);
    SAMPLE* s = nullptr;

    if (soundcard != 0 && is_soundfx_on()) {

        s = scache.GetSample(filename);
        if (s != nullptr) {
            md_sndfxvolume = config->sfx_vol;
            Sample_Play(s, 0, SFX_CRITICAL);
        }
    }
}
void Sound::PlaySFX(const char* filename)
{
    std::lock_guard lock(mutex);
    SAMPLE* s = nullptr;

    if (soundcard != 0 && is_soundfx_on()) {

        s = scache.GetSample(filename);
        if (s != nullptr) {
            md_sndfxvolume = config->sfx_vol;
            Sample_Play(s, 0, 0);
        }
    }
}
