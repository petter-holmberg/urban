#include "map.h"
#include "icache.h"
#include "paths.h"

#include <Windows.h>
#include <algorithm>
#include <charconv>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <set>
#include <sstream>
#include <stdexcept>
#include <system_error>

namespace {
int number(const std::string& text, int base)
{
    int value = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value, base);
    if (result.ec != std::errc() || result.ptr != text.data() + text.size() || value < 0) {
        throw std::runtime_error("Invalid map number: " + text);
    }
    return value;
}

std::string next_line(std::istream& input)
{
    std::string line;
    while (std::getline(input, line)) {
        const auto end = line.find_last_not_of(" \t\r");
        if (end == std::string::npos) continue;
        line.erase(end + 1);
        const auto begin = line.find_first_not_of(" \t");
        line.erase(0, begin);
        if (line.front() != '#') return line;
    }
    throw std::runtime_error("Map is truncated (missing data or END)");
}

void read_grid(std::istream& input, std::vector<maptype>& grid, int width, int height, const std::string& tag)
{
    grid.resize(static_cast<size_t>(width) * height);
    for (int y = 0; y < height; ++y) {
        auto row = next_line(input);
        std::replace(row.begin(), row.end(), ',', ' ');
        std::istringstream values(row);
        std::string value;
        for (int x = 0; x < width; ++x) {
            if (!(values >> value)) throw std::runtime_error("Map row is too short in " + tag);
            grid[y * width + x] = number(value, 16);
        }
        if (values >> value) throw std::runtime_error("Map row is too long in " + tag);
    }
    if (next_line(input) != "</" + tag + ">") throw std::runtime_error("Missing closing map tag: " + tag);
}

void write_grid(std::ostream& output, const std::vector<maptype>& grid, int width, int height, const std::string& tag)
{
    if (grid.size() != static_cast<size_t>(width) * height) {
        throw std::runtime_error("Cannot save incomplete map grid: " + tag);
    }
    output << '<' << tag << ">\n" << std::hex << std::uppercase;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) output << grid[y * width + x] << ',';
        output << '\n';
    }
    output << "</" << tag << ">\n\n" << std::dec;
}
}

int Map::LoadMap(const std::filesystem::path& filename)
{
    std::string contents;
    if (std::filesystem::exists(filename)) {
        const auto bytes = urban::read_binary_file(filename, 128 * 1024 * 1024);
        contents.assign(bytes.begin(), bytes.end());
    } else {
        const auto name = filename.generic_u8string();
        const std::string archive_name(name.begin(), name.end());
        for (int i = 0; i < dat->GetNumEntries(); ++i) {
            const auto& entry = dat->GetEntries()[i];
            if (archive_name != entry.filename) continue;
            const auto bytes = dat->load_file_to_memory(archive_name);
            contents.assign(bytes.begin(), bytes.end());
            break;
        }
        if (contents.empty()) throw std::runtime_error("Map not found: " + archive_name);
    }
    std::istringstream input(contents);
    if (next_line(input) != "URBAN MAP 1.0") throw std::runtime_error("Not an URBAN MAP 1.0 file");
    auto dimension = [&](const char* prefix) {
        const auto line = next_line(input);
        if (!line.starts_with(prefix)) throw std::runtime_error("Missing map dimensions");
        return number(line.substr(std::strlen(prefix)), 10);
    };
    const int width = dimension("X_SIZE ");
    const int height = dimension("Y_SIZE ");
    NewLevel(width, height);
    std::set<std::string> seen;
    for (;;) {
        const auto line = next_line(input);
        if (line == "END") break;
        if (!seen.insert(line).second) throw std::runtime_error("Duplicate map section: " + line);
        bool handled = false;
        for (int z = 0; z < 3; ++z) {
            const std::array<std::pair<const char*, std::vector<maptype>*>, 4> grids {{
                { "SECTION_", &sections[z] }, { "OBJECT_", &objects[z] },
                { "DEKOR_", &dekor[z] }, { "EFFECT_", &effect[z] }
            }};
            for (const auto& [prefix, grid] : grids) {
                const auto tag = prefix + std::to_string(z);
                if (line == '<' + tag + '>') {
                    read_grid(input, *grid, x_size, y_size, tag);
                    handled = true;
                }
            }
        }
        if (handled) continue;
        if (line == "<BACKGROUND>") {
            read_grid(input, background, bg_x_size, bg_y_size, "BACKGROUND");
        } else if (line == "<OPTIONS>") {
            size_t index = 0;
            for (auto option = next_line(input); option != "</OPTIONS>"; option = next_line(input)) {
                if (index == options.size()) throw std::runtime_error("Too many map options");
                options[index++] = option;
            }
        } else if (line == "<TILES>" || line == "<BGTILES>") {
            const bool bg = line == "<BGTILES>";
            const auto closing = bg ? "</BGTILES>" : "</TILES>";
            for (auto tile = next_line(input); tile != closing; tile = next_line(input)) {
                const auto split = tile.find(' ');
                if (split == std::string::npos) throw std::runtime_error("Invalid custom tile definition");
                const int flags = number(tile.substr(0, split), 16);
                const auto name = tile.substr(split + 1);
                auto& count = bg ? bg_num_tiles : num_tiles;
                if (count == MAX_TILES || name.empty()) throw std::runtime_error("Invalid custom tile count or name");
                PALETTE palette;
                (bg ? BGTiles : Tiles)[count] = icache.GetImage(name.c_str(), palette);
                (bg ? BGFilename : Filename)[count] = name;
                (bg ? BGTileInfo : TileInfo)[count++] = flags;
            }
        } else {
            throw std::runtime_error("Unknown map section: " + line);
        }
    }
    for (int z = 0; z < 3; ++z) {
        if (!seen.contains("<SECTION_" + std::to_string(z) + ">") ||
            !seen.contains("<OBJECT_" + std::to_string(z) + ">")) {
            throw std::runtime_error("Map is missing a tile or object layer");
        }
        for (const int tile : sections[z]) {
            if (tile > num_tiles) throw std::runtime_error("Map references an undefined tile");
        }
    }
    if (!seen.contains("<BACKGROUND>")) throw std::runtime_error("Map is missing its background");
    for (const int tile : background) {
        if (tile > bg_num_tiles) throw std::runtime_error("Map references an undefined background");
    }
    return 1;
}

int Map::SaveMap(const std::filesystem::path& filename)
{
    std::ostringstream output;
    output << "URBAN MAP 1.0\nX_SIZE " << x_size << "\nY_SIZE " << y_size << "\n\n";
    for (const bool bg : { false, true }) {
        const auto first = bg ? built_in_bg_tiles : built_in_tiles;
        const auto count = bg ? bg_num_tiles : num_tiles;
        if (count == first) continue;
        const auto tag = bg ? "BGTILES" : "TILES";
        output << '<' << tag << ">\n";
        for (int i = first; i < count; ++i) {
            output << std::hex << (bg ? BGTileInfo : TileInfo)[i] << ' '
                   << *(bg ? BGFilename : Filename)[i] << '\n';
        }
        output << "</" << tag << ">\n\n" << std::dec;
    }
    for (int z = 0; z < 3; ++z) write_grid(output, sections[z], x_size, y_size, "SECTION_" + std::to_string(z));
    for (int z = 0; z < 3; ++z) write_grid(output, objects[z], x_size, y_size, "OBJECT_" + std::to_string(z));
    for (int z = 0; z < 3; ++z) {
        if (!dekor[z].empty()) write_grid(output, dekor[z], x_size, y_size, "DEKOR_" + std::to_string(z));
        if (!effect[z].empty()) write_grid(output, effect[z], x_size, y_size, "EFFECT_" + std::to_string(z));
    }
    write_grid(output, background, bg_x_size, bg_y_size, "BACKGROUND");
    output << "<OPTIONS>\n";
    for (const auto& option : options) {
        if (option) output << *option << '\n';
    }
    output << "</OPTIONS>\nEND\n";
    const auto destination = std::filesystem::absolute(filename);
    wchar_t temporary[MAX_PATH];
    if (!GetTempFileNameW(destination.parent_path().c_str(), L"urb", 0, temporary)) {
        throw std::system_error(GetLastError(), std::system_category(), "Cannot create temporary map");
    }
    struct Cleanup {
        const wchar_t* path;
        ~Cleanup() { DeleteFileW(path); }
    } cleanup { temporary };
    const auto bytes = output.str();
    urban::write_binary_file(temporary, bytes);
    if (!MoveFileExW(temporary, destination.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        throw std::system_error(GetLastError(), std::system_category(), "Cannot replace saved map");
    }
    return 1;
}
