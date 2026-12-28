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
#ifndef __EDITOR_H__
#define __EDITOR_H__

#include "icache.h"
#include "map.h"
#include "otypes.h"
#include <allegro.h>
#include <filesystem>
#include <memory>
#include <vector>

struct Layerinfo {
    char tiles_on;
    char objects_on;
    char effects_on;
    char dekorations_on;
};

class Editor {
public:
    Editor();
    ~Editor();
    Editor(const Editor&) = delete;
    Editor& operator=(const Editor&) = delete;
    int EditLevel(const std::filesystem::path& source, int width = 0, int height = 0);

private:
    enum class Mode { tiles = 1, objects, background, effects, decorations };
    static constexpr int screen_width = 320, screen_height = 240;
    static constexpr int base_tile_width = 26, base_tile_height = 40, base_tile_side_height = 24;
    static constexpr int base_background_width = 120, base_background_height = 120;
    static constexpr int tiles_per_row = screen_width / (base_tile_width + 2);
    static constexpr int tiles_per_column = screen_height / (base_tile_height + 2);
    static constexpr int max_zoom_level = 10;
    long tile_width() const { return base_tile_width / draw_scale; }
    long tile_height() const { return base_tile_height / draw_scale; }
    long tile_side_height() const { return base_tile_side_height / draw_scale; }
    long tile_top_height() const { return tile_height() - tile_side_height(); }
    long background_width() const { return base_background_width / draw_scale; }
    long background_height() const { return base_background_height / draw_scale; }
    long cursor_step_x() const { return mode == Mode::background ? background_width() : tile_width() - 1; }
    long cursor_step_y() const { return mode == Mode::background ? background_height() : tile_side_height(); }
    long visible_columns() const { return screen_width / cursor_step_x(); }
    long visible_rows() const { return screen_height / cursor_step_y(); }
    bool is_transparent(int tile) const { return (map->GetTileInfo(tile - 1) & 4096) != 0; }
    void DrawScreen();
    void DrawCursor(UrbanBitmap* buffer);
    void SelectTile();
    void SelectObject();
    void SelectEffect();
    void SelectDekor();
    void SelectBackground();
    void DrawTileSelectionMap(int start_row);
    void DrawBackgroundSelectionMap(int start_row);
    void DrawObjectSelectionMap(int start_row);
    void ShowMapStatus();
    void LoadLevel(const std::filesystem::path& source, int width = 0, int height = 0);
    bool Save(bool save_as = false);
    bool ConfirmClose();
    void UpdateTitle();
    void ClampView();
    static int Obj2Num(int o);
    std::unique_ptr<Map> map;
    int map_x, map_y;
    int x {}, y {}, z {};
    int cursor_x, cursor_y, cursor_z;
    std::vector<UrbanBitmap*> images;
    Bitmap framebuffer;
    UrbanBitmap* buffer {};

    std::filesystem::path filename;
    bool dirty {};
    bool confirm_overwrite {};

    struct Layerinfo layer_info[3] {};

    long num;
    Mode mode;
    long draw_zoomed_out;
    long draw_scale;
    unsigned int num_objects;
};

/*
class Editor {
	public:
        	Editor();
                ~Editor();
                int edit_level(char *level_name="");
                void draw_level(int start_x, int start_y, int *show_layer, int *show_layers);
                void set_level_name(char *);
                int handle_input();
                int edit_tiles();
                void draw_tiles();
                int edit_objects();
                void draw_objects();
                int edit_background();
                void draw_background();
		void NewLevelDialog();
       private:
                Map map;

	        int map_x, map_y;
                int cursor_x, cursor_y, cursor_z;
                int tile_cursor_x, tile_cursor_y;
                int object_cursor;
                int tile_editor_width, tile_editor_height;
                int block_number;
                int object_number;
                int bakgr_number;
                int mode;
                char file_name[60];
	 	UrbanBitmap *buffer;
                UrbanBitmap **images;
                int num_images;
};
*/
#endif
