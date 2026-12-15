#pragma once
#include "levels/Level.h"

enum class Kind {
    Enforcer,
    Dog,
    Grunt,
    Knight,
    Ogre,
    Fiend,
    HellKnight,
    Shambler,
    Shalrath,
    Scrag,
    Zombie,
    Tarspawn,
    Rotfish,
    Chthon,
    OldOne,
    Count
};

struct Spawn {
    Kind kind;
    Vec3 post, beat;
    bool portalGuard{};
    bool crawler{};
};

enum class Item {
    Shotgun,
    Health,
    Shells,
    Nails,
    Rockets,
    Cells,
    Armour,
    SuperShotgun,
    Nailgun,
    SuperNailgun,
    GrenadeLauncher,
    RocketLauncher,
    Thunderbolt,
    Ward,
    Keycard,
    Count
};

struct Pickup {
    Item item;
    Vec3 at; // on the floor
};
