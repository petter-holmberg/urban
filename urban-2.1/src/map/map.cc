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
#include "map.h"
#include "engine.h"
#include "icache.h"
#include <algorithm>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <stdexcept>
#include <vector>

inline constexpr bool CHECK_MAP_BOUNDRIES = true;

inline constexpr auto BLUE_LEVEL = 30;
inline constexpr bool USE_EFFECTS = false;
inline constexpr bool USE_DEKORATIONS = false;

struct TileLoadInfo {
    long tile_info;
    const char* filename;
} tiles_to_load[] = {
    { 0x0001, "tiles/bricks.pcx" },
    { 0x0002, "tiles/bricks2.pcx" },
    { 0x0003, "tiles/bricks3.pcx" },
    { 0x0004, "tiles/bricks4.pcx" },
    { 0x0005, "tiles/box.pcx" },
    { 0x0006, "tiles/box2.pcx" },
    { 0x0007, "tiles/box3.pcx" },
    { 0x0008, "tiles/box4.pcx" },
    { 0x1009, "tiles/sandbag.pcx" },
    { 0x100A, "tiles/barrel.pcx" },
    { 0x100B, "tiles/barrel2.pcx" },
    { 0x100C, "tiles/barrel3.pcx" },
    { 0x100D, "tiles/barrel4.pcx" },
    { 0x100E, "tiles/barrel5.pcx" },
    { 0x100F, "tiles/barrel6.pcx" },
    { 0x1010, "tiles/barrel7.pcx" },
    { 0x1011, "tiles/barrel8.pcx" },
    { 0x1012, "tiles/barrel9.pcx" },
    { 0x1013, "tiles/balk1.pcx" },
    { 0x1014, "tiles/balk2.pcx" },
    { 0x1015, "tiles/balk3.pcx" },
    { 0x1016, "tiles/balk4.pcx" },
    { 0x1017, "tiles/unknown1.pcx" },
    { 0x1018, "tiles/unknown2.pcx" },
    { 0x1019, "tiles/unknown3.pcx" },
    { 0x101A, "tiles/unknown4.pcx" },
    { 0x101B, "tiles/comp1.pcx" },
    { 0x101C, "tiles/comp2.pcx" },
    { 0x101D, "tiles/comp3.pcx" },
    { 0x101E, "tiles/comp4.pcx" },
    { 0x101F, "tiles/comp5.pcx" },
    { 0x1020, "tiles/comp6.pcx" },
    { 0x1021, "tiles/comp7.pcx" },
    { 0x1022, "tiles/comp8.pcx" },
    { 0x1023, "tiles/comp9.pcx" },
    { 0x1024, "tiles/comp10.pcx" },
    { 0x1025, "tiles/comp11.pcx" },
    { 0x1026, "tiles/comp12.pcx" },
    { 0x1027, "tiles/table1.pcx" },
    { 0x1028, "tiles/table2.pcx" },
    { 0x1029, "tiles/maskin1.pcx" },
    { 0x1030, "tiles/maskin2.pcx" },
    { 0x1031, "tiles/maskin3.pcx" },
    { 0x1032, "tiles/maskin4.pcx" },
    { 0x1033, "tiles/maskin5.pcx" },
    { 0x1034, "tiles/maskin6.pcx" },
    { 0x1035, "tiles/maskin7.pcx" },
    { 0x1036, "tiles/maskin8.pcx" },
    { 0x1037, "tiles/maskin9.pcx" },
    { 0x1038, "tiles/maskin10.pcx" },
    { 0x1039, "tiles/maskin11.pcx" },
    { 0x1040, "tiles/maskin12.pcx" },
    { 0x1041, "tiles/ror1.pcx" },
    { 0x1042, "tiles/ror2.pcx" },
    { 0x1043, "tiles/ror3.pcx" },
    { 0x1044, "tiles/ror4.pcx" },
    { 0x1045, "tiles/ror5.pcx" },
    { 0x1046, "tiles/ror6.pcx" },
    { 0x1047, "tiles/ror7.pcx" },
    { 0x1048, "tiles/ror8.pcx" },
    { 0x1049, "tiles/ror9.pcx" },
    { 0x1050, "tiles/ror10.pcx" },
    { 0x1051, "tiles/ror11.pcx" },
    { 0x1052, "tiles/ror12.pcx" },
    { 0x1053, "tiles/ror13.pcx" },
    { 0x1054, "tiles/ror14.pcx" },
    { 0x1055, "tiles/ror15.pcx" },
    { 0x1056, "tiles/ror16.pcx" },
    { 0x1057, "tiles/ror17.pcx" },
    { 0x1058, "tiles/ror18.pcx" },
    { 0x1059, "tiles/desk1.pcx" },
    { 0x1060, "tiles/desk2.pcx" },
    { 0x1061, "tiles/desk3.pcx" },
    { 0x1062, "tiles/desk4.pcx" },
    { 0x1063, "tiles/desk5.pcx" },
    { 0x1064, "tiles/desk6.pcx" },
    { 0x1065, "tiles/desk7.pcx" },
    { 0x1066, "tiles/desk8.pcx" },
    { 0x1067, "tiles/desk9.pcx" },
    { 0x1068, "tiles/tower.pcx" },
    { 0x1069, "tiles/skap1.pcx" },
    { 0x1070, "tiles/skap2.pcx" },
    { 0x1071, "tiles/skap3.pcx" },
    { 0x1072, "tiles/table3.pcx" },
    { 0x1073, "tiles/table4.pcx" },
    { 0x1074, "tiles/table5.pcx" },
    { 0x1075, "tiles/table6.pcx" },
    { 0x1076, "tiles/table7.pcx" },
    { 0x1077, "tiles/table8.pcx" },
    { 0x1078, "tiles/table9.pcx" },
    { 0x1079, "tiles/barrel10.pcx" },
    { 0x1080, "tiles/table10.pcx" },
    { 0x1081, "tiles/table11.pcx" },
    { 0x1082, "tiles/table12.pcx" },
    { 0x1083, "tiles/table13.pcx" },
    { 0x1084, "tiles/table14.pcx" },
    { 0x1085, "tiles/table15.pcx" },
    { 0x1086, "tiles/desk10.pcx" },
    { 0x1087, "tiles/balk5.pcx" },
    { 0x1000, "tiles/1.pcx" },
    { 0x1000, "tiles/2.pcx" },
    { 0x1000, "tiles/3.pcx" },
    { 0x1000, "tiles/4.pcx" },
    { 0x1000, "tiles/5.pcx" },
    { 0x1000, "tiles/6.pcx" },
    { 0x1000, "tiles/7.pcx" },
    { 0x1000, "tiles/8.pcx" },
    { 0x1000, "tiles/9.pcx" },
    { 0x1000, "tiles/10.pcx" },
    { 0x1000, "tiles/11.pcx" },
    { 0x1000, "tiles/12.pcx" },
    { 0x1000, "tiles/13.pcx" },
    { 0x1000, "tiles/14.pcx" },
    { 0x1000, "tiles/15.pcx" },
    { 0x1000, "tiles/16.pcx" },
    { 0x1000, "tiles/17.pcx" },
    { 0x1000, "tiles/18.pcx" },
    { 0x1000, "tiles/19.pcx" },
    { 0x1000, "tiles/20.pcx" },
    { 0x1000, "tiles/21.pcx" },
    { 0x1000, "tiles/22.pcx" },
    { 0x1000, "tiles/23.pcx" },
    { 0x1000, "tiles/24.pcx" },
    { 0x1000, "tiles/25.pcx" },
    { 0x1000, "tiles/26.pcx" },
    { 0x1000, "tiles/27.pcx" },
    { 0x1000, "tiles/29.pcx" },
    { 0x1000, "tiles/30.pcx" },
    { 0x1000, "tiles/31.pcx" },
    { 0x1000, "tiles/32.pcx" },
    { 0x1000, "tiles/33.pcx" },
    { 0x1000, "tiles/34.pcx" },
    { 0x1000, "tiles/35.pcx" },
    { 0x1000, "tiles/36.pcx" },
    { 0x1000, "tiles/37.pcx" },
    { 0x1000, "tiles/38.pcx" },
    { 0x1000, "tiles/39.pcx" },
    { 0x1000, "tiles/40.pcx" },
    { 0x1000, "tiles/41.pcx" },
    { 0x1000, "tiles/42.pcx" },
    { 0x1000, "tiles/43.pcx" },
    { 0x1000, "tiles/44.pcx" },
    { 0x1000, "tiles/45.pcx" },
    { 0x1000, "tiles/46.pcx" },
    { 0x1000, "tiles/47.pcx" },
    { 0x1000, "tiles/48.pcx" },
    { 0x1000, "tiles/49.pcx" },
    { 0x1000, "tiles/50.pcx" },
    { 0x1000, "tiles/51.pcx" },
    { 0x1000, "tiles/52.pcx" },
    { 0x1000, "tiles/53.pcx" },
    { 0x1000, "tiles/54.pcx" },
    { 0x1000, "tiles/55.pcx" },
    { 0x1000, "tiles/56.pcx" },
    { 0x1000, "tiles/57.pcx" },
    { 0x1000, "tiles/28.pcx" },
    { 0x1000, "tiles/58.pcx" },
    { 0x1000, "tiles/59.pcx" },
    { 0x1000, "tiles/60.pcx" },
    { 0x1000, "tiles/61.pcx" },
    { 0x1000, "tiles/fence1.pcx" },
    { 0x1000, "tiles/fence2.pcx" },
    { 0x1000, "tiles/fence3.pcx" },
    { 0x1000, "tiles/fence4.pcx" },
    { 0x1000, "tiles/fence5.pcx" },
    { 0x1000, "tiles/fence6.pcx" },
    { 0x1000, "tiles/fence7.pcx" },
    { 0x1000, "tiles/fence8.pcx" },
    { 0x1000, "tiles/fence9.pcx" },
    { 0x1000, "tiles/fence10.pcx" },
    { 0x1000, "tiles/fence11.pcx" },
    { 0x3000, "tiles/blod1.pcx" },
    { 0x1000, "tiles/62.pcx" },
    { 0x1000, "tiles/63.pcx" },
    { 0x1000, "tiles/64.pcx" },
    { 0x3000, "tiles/radio1.pcx" },
    { 0x3000, "tiles/oil1.pcx" },
    { 0x1000, "tiles/barrel11.pcx" },
    { 0x1000, "tiles/barrel12.pcx" },
    { 0x1000, "tiles/dricka1.pcx" },
    { 0x1000, "tiles/dricka2.pcx" },
    { 0x1000, "tiles/dricka3.pcx" },
    { 0x1000, "tiles/dricka4.pcx" },
    { 0x1000, "tiles/dricka5.pcx" },
    { 0x1000, "tiles/dricka6.pcx" },
    { 0x1000, "tiles/sand1.pcx" },
    { 0x1000, "tiles/sand2.pcx" },
    { 0x3000, "tiles/rock1.pcx" },
    { 0x3000, "tiles/plant1.pcx" },
    { 0x3000, "tiles/plant2.pcx" },
    { 0x3000, "tiles/sign1.pcx" },
    { 0x3000, "tiles/rock2.pcx" },
    { 0x1000, "tiles/metal1.pcx" },
    { 0x1000, "tiles/metal2.pcx" },
    { 0x1000, "tiles/metal3.pcx" },
    { 0x1000, "tiles/metal4.pcx" },
    { 0x1000, "tiles/metal5.pcx" },
    { 0x1000, "tiles/metal6.pcx" },
    { 0x0000, "tiles/65.pcx" },
    { 0x0000, "tiles/66.pcx" },
    { 0x3000, "tiles/net.pcx" },
    { 0x1000, "tiles/styrstav.pcx" },
    { 0x1000, "tiles/sand3.pcx" },
    { 0x1000, "tiles/rock3.pcx" },
    { 0x1000, "tiles/rock4.pcx" },
    { 0x3000, "tiles/stalagti.pcx" },
    { 0x3000, "tiles/papper1.pcx" },
    { 0x3000, "tiles/papper2.pcx" },

    { 0, "" }
};
/***************************************************************************/
struct BGLoadInfo {
    long tile_info;
    const char* filename;
} bg_to_load[] = {
    { 0x0001, "bakg/1.pcx" },
    { 0x0002, "bakg/2.pcx" },
    { 0x0003, "bakg/3.pcx" },
    { 0x0004, "bakg/4.pcx" },
    { 0x0005, "bakg/5.pcx" },
    { 0x0006, "bakg/6.pcx" },
    { 0x0007, "bakg/7.pcx" },
    { 0x0008, "bakg/8.pcx" },
    { 0x0009, "bakg/9.pcx" },
    { 0x000A, "bakg/10.pcx" },
    { 0x000B, "bakg/11.pcx" },
    { 0x000C, "bakg/12.pcx" },
    { 0x000D, "bakg/13.pcx" },
    { 0x000E, "bakg/14.pcx" },
    { 0x000F, "bakg/15.pcx" },
    { 0x0010, "bakg/16.pcx" },
    { 0x0011, "bakg/17.pcx" },
    { 0x0012, "bakg/18.pcx" },
    { 0x0013, "bakg/19.pcx" },
    { 0x0014, "bakg/20.pcx" },
    { 0x0015, "bakg/21.pcx" },
    { 0x0016, "bakg/22.pcx" },
    { 0x0017, "bakg/23.pcx" },
    { 0x0018, "bakg/24.pcx" },
    { 0x0019, "bakg/25.pcx" },
    { 0x001A, "bakg/26.pcx" },
    { 0x001C, "bakg/27.pcx" },
    { 0x001D, "bakg/28.pcx" },
    { 0x001E, "bakg/29.pcx" },
    { 0x001F, "bakg/30.pcx" },
    { 0x0020, "bakg/31.pcx" },
    { 0x0021, "bakg/32.pcx" },
    { 0x0022, "bakg/33.pcx" },
    { 0x0023, "bakg/34.pcx" },
    { 0x0024, "bakg/35.pcx" },
    { 0x0025, "bakg/36.pcx" },
    { 0x0026, "bakg/37.pcx" },
    { 0x0027, "bakg/38.pcx" },
    { 0x0028, "bakg/39.pcx" },
    { 0x0029, "bakg/40.pcx" },
    { 0x002A, "bakg/41.pcx" },
    { 0x002B, "bakg/42.pcx" },
    /*{0x0001, "backgr1.pcx"},
{0x0002, "backgr2.pcx"},*/
    { 0, "" }
};
/***************************************************************************/
Map::Map()
{
    dat = std::make_unique<datfile>("levels.dat");
    num_tiles = x_size = y_size = 0;
    bg_num_tiles = bg_x_size = bg_y_size = 0;
    pal_type = PAL_AIR;

    pal_count = 0;
    // Get palette
    icache.GetImage("tiles/desk10.pcx", Pal_air);

    Pal = Pal_air;

    // Create a blue palette
    PALETTE Blue;
    for (auto& i : Blue) {
        i.r = i.g = 0;
        i.b = 63;
    }
    fade_interpolate(Pal_air, Blue, Pal_water, BLUE_LEVEL, 0, 255);
}
/***************************************************************************/
void Map::NewLevel(int width, int height)
{
    if (width < 1 || height < 1 || width > 1024 || height > 1024) {
        throw std::runtime_error("Map dimensions must be between 1 and 1024");
    }
    LoadTiles();
    sections[0].clear();
    sections[1].clear();
    sections[2].clear();

    objects[0].clear();
    objects[1].clear();
    objects[2].clear();

    background.clear();
    dekor.fill({});
    effect.fill({});

    x_size = width;
    y_size = height;

    bg_x_size = ((width * TILE_WIDTH) / BG_TILE_WIDTH) + 1;
    bg_y_size = ((height * TILE_SIDE_HEIGHT) / BG_TILE_HEIGHT) + 1;
    if (bg_y_size < 4) {
        bg_y_size = 4;
    }

    // Default background
    background.resize(bg_x_size * bg_y_size, 1);

    sections[0].resize(x_size * y_size, 0);
    sections[1] = sections[0];
    sections[2] = sections[0];
    objects[0].resize(x_size * y_size, 0);
    objects[1] = objects[0];
    objects[2] = objects[0];
    if constexpr (USE_DEKORATIONS) {
        dekor[0].resize(x_size * y_size, 0);
        dekor[1] = dekor[0];
        dekor[2] = dekor[0];
    }
    if constexpr (USE_EFFECTS) {
        effect[0].resize(x_size * y_size, 0);
        effect[1] = effect[0];
        effect[2] = effect[0];
    }
    options.fill(std::nullopt);
}
/***************************************************************************/
void Map::LoadTiles()
{
    num_tiles = 0;
    Filename.fill(std::nullopt);
    BGFilename.fill(std::nullopt);
    Tiles.fill(nullptr);
    BGTiles.fill(nullptr);
    TileInfo.fill(0);
    BGTileInfo.fill(0);
    PALETTE palette;
    for (const auto& tile : tiles_to_load) {
        if (!*tile.filename) break;
        Filename[num_tiles] = tile.filename;
        TileInfo[num_tiles] = tile.tile_info;
        Tiles[num_tiles++] = icache.GetImage(tile.filename, palette);
    }
    bg_num_tiles = 0;
    for (const auto& tile : bg_to_load) {
        if (!*tile.filename) break;
        BGFilename[bg_num_tiles] = tile.filename;
        BGTileInfo[bg_num_tiles] = tile.tile_info;
        BGTiles[bg_num_tiles++] = icache.GetImage(tile.filename, palette);
    }
    built_in_tiles = num_tiles;
    built_in_bg_tiles = bg_num_tiles;
}
/***************************************************************************/
Map::~Map()
{
}
/***************************************************************************/
auto Map::GetBackGround(int x, int y) -> int
{
    if constexpr (CHECK_MAP_BOUNDRIES) {
        if (x < 0 || y < 0) {
            return 0;
        }
        if (x >= bg_x_size || y >= bg_y_size) {
            return 0;
        }
    }
    if (background.empty()) {
        return 0;
    }
    return background[x + (y * bg_x_size)];
}

/***************************************************************************/
auto Map::SetBackGround(int x, int y, int v) -> int
{
    if constexpr (CHECK_MAP_BOUNDRIES) {
        if (x < 0 || y < 0) {
            return 0;
        }
        if (x >= bg_x_size || y >= bg_y_size) {
            return 0;
        }
    }
    return (background[x + (y * bg_x_size)] = v);
}

/***************************************************************************/
auto Map::GetEffect(int x, int y, int z) -> int
{
    if constexpr (USE_EFFECTS) {
        if constexpr (CHECK_MAP_BOUNDRIES) {
            if (x < 0 || y < 0 || z < 0) {
                return 0;
            }
            if (x > x_size || y > y_size || z > 2) {
                return 0;
            }
        }
        if (effect[z].empty()) {
            return 0;
        }
        return effect[z][x + (y * x_size)];
    } else {
        return 0;
    }
}

/***************************************************************************/
auto Map::SetEffect(int x, int y, int z, int v) -> int
{
    if constexpr (USE_EFFECTS) {
        if constexpr (CHECK_MAP_BOUNDRIES) {
            if (x < 0 || y < 0 || z < 0) {
                return 0;
            }
            if (x > x_size || y > y_size || z > 2) {
                return 0;
            }
        }
        return (effect[z][x + (y * x_size)] = v);
    } else {
        return 0;
    }
}

/***************************************************************************/
auto Map::GetDekor(int x, int y, int z) -> int
{
    if constexpr (USE_EFFECTS) {
        if constexpr (CHECK_MAP_BOUNDRIES) {
            if (x < 0 || y < 0 || z < 0) {
                return 0;
            }
            if (x > x_size || y > y_size || z > 2) {
                return 0;
            }
        }
        if (dekor[z].empty()) {
            return 0;
        }
        return dekor[z][x + (y * x_size)];
    } else {
        return 0;
    }
}

/***************************************************************************/
auto Map::SetDekor(int x, int y, int z, int v) -> int
{
    if constexpr (USE_EFFECTS) {
        if constexpr (CHECK_MAP_BOUNDRIES) {
            if (x < 0 || y < 0 || z < 0) {
                return 0;
            }
            if (x > x_size || y > y_size || z > 2) {
                return 0;
            }
        }
        return (dekor[z][x + (y * x_size)] = v);
    } else {
        return 0;
    }
}

/***************************************************************************/
auto Map::GetObj(int x, int y, int z) -> int
{
    if constexpr (CHECK_MAP_BOUNDRIES) {
        if (x < 0 || y < 0 || z < 0) {
            return 0;
        }
        if (x >= x_size || y >= y_size || z > 2) {
            return 0;
        }
    }
    return objects[z][x + (y * x_size)];
}

/***************************************************************************/
auto Map::SetObj(int x, int y, int z, int v) -> int
{
    if constexpr (CHECK_MAP_BOUNDRIES) {
        if (x < 0 || y < 0 || z < 0) {
            return 0;
        }
        if (x >= x_size || y >= y_size || z > 2) {
            return 0;
        }
    }
    return (objects[z][x + (y * x_size)] = v);
}

/***************************************************************************/
auto Map::SetBG(int x, int y, int z, int v) -> int
{
    if constexpr (CHECK_MAP_BOUNDRIES) {
        if (x < 0 || y < 0 || z < 0) {
            return 0;
        }
        if (x >= x_size || y >= y_size || z > 2) {
            return 0;
        }
    }
    return (sections[z][x + (y * x_size)] = v);
}

/***************************************************************************/
auto Map::GetBG(int x, int y, int z) -> int
{
    if constexpr (CHECK_MAP_BOUNDRIES) {
        if (x < 0 || y < 0 || z < 0) {
            return 0;
        }
        if (x >= x_size || y >= y_size || z > 2) {
            return 0;
        }
    }
    return sections[z][x + (y * x_size)];
}
/***************************************************************************/
auto Map::GetWidth() const -> int
{

    return x_size;
}
/***************************************************************************/
auto Map::GetHeight() const -> int
{

    return y_size;
}
/***************************************************************************/

auto Map::GetTile(int num) -> UrbanBitmap*
{

    if (num >= num_tiles) {
        num = 0;
        /*		printf("num to high\n");
		exit(2);*/
    }
    return Tiles[num];
}
/***************************************************************************/
auto Map::GetTile(int x, int y, int z) -> UrbanBitmap*
{
    if constexpr (CHECK_MAP_BOUNDRIES) {
        if (x < 0 || y < 0 || z < 0) {
            return nullptr;
        }
        if (x > x_size || y > y_size || z > 2) {
            return nullptr;
        }
    }
    return Tiles[sections[z][x + (y * x_size)]];
    //	return Tiles[background[x + (y * x_size)]];
}
/***************************************************************************/
auto Map::GetBGTile(int num) -> UrbanBitmap*
{
    if (num >= bg_num_tiles) {
        num = 0; //OBS! HACK!!!
        /*		printf("num to high\n");
		exit(3);**/
    }
    return BGTiles[num];
}
/***************************************************************************/
auto Map::GetPal() -> PALETTE&
{
    return Pal;
}
/***************************************************************************/
void Map::SetPal(int type)
{
    pal_type = type;
}
/***************************************************************************/
void Map::UpdatePal()
{
    if ((pal_type == PAL_AIR) && (pal_count != 0)) {

        fade_interpolate(Pal_air, Pal_water, Pal, pal_count, 0, 255);
        set_palette(Pal);
        pal_count--;
    } else if ((pal_type == PAL_WATER) && (pal_count < 64)) {

        fade_interpolate(Pal_air, Pal_water, Pal, pal_count, 0, 255);
        set_palette(Pal);
        pal_count++;
    }
}
/***************************************************************************/
auto Map::GetOption(std::string_view name) const -> std::optional<std::string_view>
{
    // Returned views remain valid until this map's options are replaced.
    for (const auto& option : options) {
        if (!option) break;
        const std::string_view text = *option;
        const auto key = text.find_first_not_of("=\n");
        if (key == std::string_view::npos) continue;
        const auto delimiter = text.find_first_of("=\n", key);
        if (text.substr(key, delimiter - key) != name) continue;
        if (delimiter == std::string_view::npos) return std::nullopt;
        const auto value = text.find_first_not_of("=\n", delimiter);
        if (value == std::string_view::npos) return std::nullopt;
        return text.substr(value, text.find_first_of("=\n", value) - value);
    }
    return std::nullopt;
}
/***************************************************************************/
void Map::SetOption(std::string_view option)
{
    for (int i = 0; i < MAX_OPTIONS; i++) {
        if (!options[i]) {
            options[i] = option;
            return;
        }
    }
}
/***************************************************************************/
