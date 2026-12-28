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
#ifndef __OBJECT2_H__
#define __OBJECT2_H__

#include "object.h"

class ComputerScreen_o : public Object {
public:
    ComputerScreen_o(int X, int Y, int Z, int Type = 0);
    int update() override;
    void Collision(Object*) override;
    ~ComputerScreen_o() override;

private:
};

class Dekor_o : public Object {
public:
    Dekor_o(int X, int Y, int Z, const char* filename);
    int update() override;
    void Collision(Object*) override;
    ~Dekor_o() override;

private:
};

class SmallExplosion_o : public Object {
public:
    SmallExplosion_o(int X, int Y, int Z);
    int update() override;
    ~SmallExplosion_o() override;
    void Collision(Object*) override;

private:
    Anim anim {};
};

class DrGreen_o : public Object {
public:
    DrGreen_o(int X, int Y, int Z);
    int update() override;
    ~DrGreen_o() override;
    void Collision(Object*) override;

private:
    Anim anim {};
};

class Boss_DrGreen_o : public DrGreen_o {
public:
    Boss_DrGreen_o(int X, int Y, int Z);
    int update() override;
    ~Boss_DrGreen_o() override;
};

class Points_o : public Object {
public:
    Points_o(int X, int Y, int Z, int score = 0);
    int update() override;
    ~Points_o() override;
    void Collision(Object*) override;

private:
};

class Plasma_o : public Object {
public:
    Plasma_o(int X, int Y, int Z, Direction Dir, int friendship = EVIL_ENEMY, int Damage = 1);
    int update() override;
    void Collision(Object*) override;
    ~Plasma_o() override;
};

class Seagal_o : public Object {
public:
    Seagal_o(int X, int Y, int Z);
    int update() override;
    ~Seagal_o() override;
    void Collision(Object*) override;

private:
    Anim anim {};
};

class Boss_Seagal_o : public Seagal_o {
public:
    Boss_Seagal_o(int X, int Y, int Z);
    int update() override;
    ~Boss_Seagal_o() override;
};

class Missile_o : public Object {
public:
    Missile_o(int X, int Y, int Z, int Speed);
    void Collision(Object*) override;
    int update() override;
    ~Missile_o() override;

private:
    Anim anim {};
};

class ElevatorStation_o : public Object {
public:
    ElevatorStation_o(int X, int Y, int Z, Direction dir = Direction::up, CardType Card = CardType::none);
    void Collision(Object*) override;
    int update() override;
    ~ElevatorStation_o() override;
    ElevatorStation_o(const ElevatorStation_o&) = delete;
    ElevatorStation_o& operator=(const ElevatorStation_o&) = delete;

    /* Specifikt för styrsystemet */
    int StartElevator();
    void SendElevator(Direction dir);

    void SetElevatorStation(Object*);

private:
    Object* elev_stat {};
    Object* elevator {};
    Object* wire_up {};
    Object* wire_down {};
    CardType card {};
    Anim anim {};
    Direction direction_to_send {};
};

class Elevator_o : public Object {
public:
    Elevator_o(int X, int Y, int Z);
    void Collision(Object*) override;
    int update() override;
    ~Elevator_o() override;
    Elevator_o(const Elevator_o&) = delete;
    Elevator_o& operator=(const Elevator_o&) = delete;

    /* Specifikt för hiss */
    void Activate(Direction dir);
    void DeActivate();
    void SendElevator(Direction dir);

private:
    Object* passenger {};
    Object* elev_controller {};
    Anim anim {};
};

class ElevatorWire_o : public Object {
public:
    ElevatorWire_o(int X, int Y, int Z);
    void Collision(Object*) override;
    int update() override;
    ~ElevatorWire_o() override;
    ElevatorWire_o(const ElevatorWire_o&) = delete;
    ElevatorWire_o& operator=(const ElevatorWire_o&) = delete;

    /* Specifikt för hissledningarna */
    void FindElevatorStation(Object* w, Object* sender);

private:
    Object* elev_controller {};
    Object* wire_up {};
    Object* wire_down {};

    Anim anim {};
};

class Cluster_o : public Object {
public:
    Cluster_o(int X, int Y, int Z, int SpeedX = 0, int SpeedY = 0, int SpeedZ = 0, int Friends = 0);
    void Collision(Object*) override;
    int update() override;
    ~Cluster_o() override;
};

class ClusterGrenade_o : public Object {
public:
    ClusterGrenade_o(int X, int Y, int Z, int SpeedX = 0, int SpeedY = 0, int SpeedZ = 0, int Friends = 0);
    void Collision(Object*) override;
    int update() override;
    ~ClusterGrenade_o() override;
};

class soldier4_o : public Object {
public:
    soldier4_o(int X, int, int Y, int Z);
    soldier4_o(int X, int Y, int Z);
    int update() override;
    ~soldier4_o() override;
    void Collision(Object*) override;

private:
    Anim anim {};
};

class soldier3_o : public Object {
public:
    soldier3_o(int X, int, int Y, int Z);
    soldier3_o(int X, int Y, int Z);
    int update() override;
    ~soldier3_o() override;
    void Collision(Object*) override;

private:
    Anim anim {};
};

class ExplosiveTile_o : public Object {
public:
    ExplosiveTile_o(int X, int Y, int Z, int Type = 0);
    int update() override;
    ~ExplosiveTile_o() override;
    void Collision(Object*) override;

private:
    int type {};
};

class Water_o : public Object {
public:
    Water_o(int X, int Y, int Z);
    void Collision(Object*) override;
    int update() override;
    ~Water_o() override;

private:
    Anim anim {};
};

class BubbleMaker_o : public Object {
public:
    BubbleMaker_o(int X, int Y, int Z);
    void Collision(Object*) override;
    int update() override;
    ~BubbleMaker_o() override;

private:
};

class Bubble_o : public Object {
public:
    Bubble_o(int X, int Y, int Z);
    int update() override;
    void Collision(Object*) override;
    ~Bubble_o() override;

private:
    Anim anim {};
};

class Airstrike_o : public Object {
public:
    Airstrike_o(int X, int Y, int Z);
    int update() override;
    void Collision(Object*) override;
    ~Airstrike_o() override;
};

class AirExplosion_o : public Object {
public:
    AirExplosion_o(int X, int Y, int Z, int Speed_X = 0, int Speed_Y = 0, int Speed_Z = 0);
    int update() override;
    ~AirExplosion_o() override;
    void Collision(Object*) override;

private:
    Anim anim {};
};

class AirGrenade_o : public Object {
public:
    AirGrenade_o(int X, int Y, int Z, int SpeedX = 0, int SpeedY = 0, int SpeedZ = 0);
    void Collision(Object*) override;
    int update() override;
    ~AirGrenade_o() override;
};

class Beam_o : public Object {
public:
    Beam_o(int X, int Y, int Z, int Friends, int SpeedX = 0, int SpeedY = 0);
    void Collision(Object*) override;
    int update() override;
    ~Beam_o() override;

private:
    Anim anim {};
};

class TankWheel_o : public Object {
public:
    TankWheel_o(int X, int Y, int Z);
    void Collision(Object*) override;
    int update() override;
    ~TankWheel_o() override;

    /* unikt för wheel */
    void MoveLeft(int X);
    void MoveRight(int X);
    void DestroyTank();

private:
    Anim anim {};
};

class Tank_o : public Object {
public:
    Tank_o(int X, int Y, int Z);
    void Collision(Object*) override;
    int update() override;
    ~Tank_o() override;
    Tank_o(const Tank_o&) = delete;
    Tank_o& operator=(const Tank_o&) = delete;

private:
    Anim anim {};
    TankWheel_o *wheel1 {}, *wheel2 {};
};

class TeleDoor_o : public Object {
public:
    TeleDoor_o(int X, int Y, int Z);
    void Collision(Object*) override;
    int update() override;
    ~TeleDoor_o() override;

private:
    Anim anim;
};

#endif
