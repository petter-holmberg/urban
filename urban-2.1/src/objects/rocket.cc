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
#include "allegro.h"
#include "engine.h"
#include "object.h"
#include "object2.h"
#include <vector>

inline constexpr auto EXPLOSION_SAMPLE = "samples/heart_1.wav";
inline constexpr auto FIRE_SAMPLE = "samples/grenade.wav";
/****************************************************************************/
inline constexpr auto GRENADE_SPEED = 4;
inline constexpr auto ACCEL_COUNTER = 3;
/****************************************************************************/

rocket_o::rocket_o(int X, int Y, int Z, int Speed, MovementMode Mode)
    : Object(X, Y, Z, Mode)
{
    PALETTE pal;
    std::string filename;

    images.resize(1, nullptr);

    engine->sound.PlaySFX(FIRE_SAMPLE);
    if (Speed > 0) {
        filename = "grenade.pcx";
    } else {
        filename = "grenade2.pcx";
    }

    images[0] = icache.GetImage(filename, pal);

    height = images[0]->h;
    width = images[0]->w;
    coll_x = 0;
    coll_y = 0;
    coll_width = width;
    coll_height = height;

    current_image = 0;

    me = FRIEND_GRENADE;
    friends = (me | FRIEND_GRENADE | FRIEND_FIREBALL | FRIEND_EXPLOSION | FRIEND_DOOR);
    enemies = ~friends;

    speed_x = mode == MovementMode::normal ? Speed : Speed / 2;
    speed_y = 0;
    speed_z = 0;
    direction = (Speed < 0 ? Direction::right : Direction::left);

    counter = 0;

    energy = 10000000;
    strength = 0;

    counter = 0;
}
/****************************************************************************/
rocket_o::~rocket_o()
    = default;

/****************************************************************************/
auto rocket_o::update() -> int
{
    x += speed_x;

    if (x < 0) { //out of range
        return -1;
    }

    if (energy <= 0) {
        return -1;
    }

    counter += speed_x;

    if (counter > 600) {
        return -1;
    }

    // Check collision with walls
    if (engine->check_wall(x, y, z)
        || engine->check_wall(x + width, y, z)) {

        engine->sound.PlaySFX(EXPLOSION_SAMPLE);
        engine->create_object(std::make_unique<explosion_o>(x, y - TILE_SIDE_HEIGHT + 15, z));
        //		       	engine->create_object(new explosion_o(x + 15, y - TILE_SIDE_HEIGHT, z));
        //		       	engine->create_object(new explosion_o(x - 15, y - TILE_SIDE_HEIGHT, z));

        return -1;
    }
    if (mode == MovementMode::water) {
        if (speed_x < 0) {
            if ((random() % 10) == 0) {
                engine->create_object(std::make_unique<Bubble_o>(x - 20, y, z));
            }
        } else {
            if ((random() % 10) == 0) {
                engine->create_object(std::make_unique<Bubble_o>(x - 30, y, z));
            }
        }
    }
    return 0;
}

void rocket_o::Collision(Object* o)
{
    if (energy == 0) {
        return;
    }
    if ((friends & o->GetWho()) != 0U) {
        return;
    }
    energy = 0;
    engine->sound.PlaySFX(EXPLOSION_SAMPLE);
    engine->create_object(std::make_unique<explosion_o>(x, y - TILE_SIDE_HEIGHT + 15, z));
    //       	engine->create_object(new explosion_o(x + 15, y - TILE_SIDE_HEIGHT, z));
    //       	engine->create_object(new explosion_o(x - 15, y - TILE_SIDE_HEIGHT, z));
}
