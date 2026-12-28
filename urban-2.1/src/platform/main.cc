#include "config.h"
#include "engine.h"
#include "paths.h"

#include <cstdio>
#include <exception>
#include <SFML/System/String.hpp>
#include <string>
#include <vector>

extern Engine* engine;
extern Config* config;
int RunGame(int argc, char** argv);
void close_gfx();

int wmain(int argc, wchar_t** arguments)
{
    int result = 0;
    try {
        std::vector<std::string> strings;
        strings.reserve(argc);
        for (int i = 0; i < argc; ++i) {
            const auto utf8 = sf::String(arguments[i]).toUtf8();
            strings.emplace_back(utf8.begin(), utf8.end());
        }
        std::vector<char*> argv;
        for (auto& value : strings) argv.push_back(value.data());
        argv.push_back(nullptr);
        result = RunGame(argc, argv.data());
    } catch (const urban::WindowClosed&) {
        // Closing the window, including during an intro or menu, is a normal exit.
    } catch (const std::exception& error) {
        std::fprintf(stderr, "Urban: %s\n", error.what());
        result = 1;
    }
    close_gfx();
    return result;
}
