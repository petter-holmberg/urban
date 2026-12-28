#include "editor.h"
#include "paths.h"

#include <cstdio>
#include <cwchar>
#include <stdexcept>
#include <string>

ImageCache icache;
void close_gfx();

int wmain(int argc, wchar_t* argv[])
{
    try {
        if (argc == 2 && (std::wstring_view(argv[1]) == L"-h" || std::wstring_view(argv[1]) == L"--help")) {
            std::puts("Urban Level Editor\nUsage: Urban.Editor.exe [mapname [width height]]\n"
                      "No arguments opens your saved level11.map, or a copy of the first bundled level.\n"
                      "F1 tiles, F2 background, F3 objects, Tab selector, arrows move, PgUp/PgDn layer,\n"
                      "Space place, Delete erase, F6 zoom mode, keypad +/- selection/zoom,\n"
                      "F8 status, F10 open, F11 save as, F12 save, Escape exit.");
            return 0;
        }
        if (argc != 1 && argc != 2 && argc != 4) {
            throw std::runtime_error("Usage: Urban.Editor.exe [mapname [width height]]");
        }
        int width = 0, height = 0;
        auto dimension = [](const wchar_t* text) {
            wchar_t* end = nullptr;
            const long value = std::wcstol(text, &end, 10);
            if (end == text || *end || value < 1 || value > 1024) {
                throw std::runtime_error("Map dimensions must be integers from 1 to 1024");
            }
            return static_cast<int>(value);
        };
        if (argc == 4) {
            width = dimension(argv[2]);
            height = dimension(argv[3]);
        }
        std::filesystem::path source = argc > 1 ? argv[1] : L"gamemaps/level11.map";
        if (argc == 1) {
            const auto saved = urban::user_directory() / L"maps" / L"level11.map";
            if (std::filesystem::exists(saved)) source = saved;
        }
        install_keyboard();
        set_gfx_mode(GFX_WINDOWED, 320, 240, 0, 0);
        {
            Editor editor;
            editor.EditLevel(source, width, height);
        }
        close_gfx();
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "Urban editor: %s\n", error.what());
        close_gfx();
        return 1;
    }
}
