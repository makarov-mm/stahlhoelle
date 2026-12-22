//! What a request asks for and what a campaign consists of. The numbers of kinds, items and
//! chambers are those of the game's enums, which the C++ side checks when it compiles.

use crate::geometry::{Door, NOWHERE, Rect, Sector, Vec3, vec3};

pub type Step<T> = Result<T, &'static str>;

pub const LEVELS: usize = 9;
pub const AUTHORED: usize = 118;
pub const EXTRA_PER_LEVEL: usize = 8;
pub const STAIRS_PER_LEVEL: usize = 3;
pub const PREVIOUS: usize = 2 * AUTHORED;
pub const GROUND: usize = PREVIOUS + LEVELS * EXTRA_PER_LEVEL;
pub const ROOMS: usize = GROUND + LEVELS * STAIRS_PER_LEVEL;
pub const DOORS: usize = 381;
pub const EXTRA_LOOPS: usize = 5;

pub const STOREYS: u32 = 21;
pub const STAIR_PATROLS: u32 = 22;

pub mod stage {
    pub const BASE: usize = 0;
    pub const FOUNDRY: usize = 1;
    pub const TEMPLE: usize = 2;
    pub const GLACIER: usize = 3;
    pub const ORBITAL: usize = 4;
    pub const INFERNO: usize = 5;
    pub const RESERVOIR: usize = 6;
    pub const ARCHIVE: usize = 7;
    pub const CITADEL: usize = 8;
}

/// Whether a level is built of stone.
pub fn masonry(level: usize) -> bool {
    level == stage::TEMPLE || level == stage::INFERNO || level == stage::CITADEL
}

pub mod chamber {
    pub const WORKSHOP: u32 = 0;
    pub const GALLERY: u32 = 1;
    pub const LOFT: u32 = 2;
    pub const MACHINERY: u32 = 3;
    pub const VAULT: u32 = 4;
    pub const TANKS: u32 = 5;
    pub const STACKS: u32 = 6;
    pub const ARENA: u32 = 7;
    pub const PORTAL: u32 = 8;
    pub const POOL: u32 = 9;
    pub const FERRY: u32 = 10;
    pub const COUNT: usize = 11;
}

pub mod kind {
    pub const DOG: u32 = 1;
    pub const ROTFISH: u32 = 12;
    pub const CHTHON: u32 = 13;
    pub const OLD_ONE: u32 = 14;
    pub const COUNT: usize = 15;
}

pub mod item {
    pub const SHOTGUN: u32 = 0;
    pub const HEALTH: u32 = 1;
    pub const SHELLS: u32 = 2;
    pub const NAILS: u32 = 3;
    pub const ROCKETS: u32 = 4;
    pub const CELLS: u32 = 5;
    pub const ARMOUR: u32 = 6;
    pub const SUPER_SHOTGUN: u32 = 7;
    pub const NAILGUN: u32 = 8;
    pub const SUPER_NAILGUN: u32 = 9;
    pub const GRENADE_LAUNCHER: u32 = 10;
    pub const ROCKET_LAUNCHER: u32 = 11;
    pub const THUNDERBOLT: u32 = 12;
    pub const WARD: u32 = 13;
    pub const KEYCARD: u32 = 14;
}

#[derive(Clone, Copy)]
pub struct Room {
    pub level: usize,
    pub outline: Rect,
    pub roof: f32,
}

/// Where a level starts and ends, and the authored door out of its first room.
#[derive(Clone, Copy)]
pub struct Entrance {
    pub start: usize,
    pub guard: usize,
    pub exit: usize,
    pub x: f32,
    pub z: f32,
    pub along_x: bool,
}

/// An authored enemy, and the level that it belongs to.
#[derive(Clone, Copy)]
pub struct Recruit {
    pub level: usize,
    pub spawn: Spawn,
}

pub struct Request {
    pub seed: u32,
    pub layout: u32,
    pub rolls: Vec<u32>,
    pub rooms: Vec<Room>,
    pub entrances: Vec<Entrance>,
    pub shotgun: Vec3,
    /// Whether each kind of enemy can only bite.
    pub bites: Vec<bool>,
    pub recruits: Vec<Recruit>,
}

impl Request {
    pub fn rooms_on(&self, level: usize) -> usize {
        let mut count = 0;
        for room in &self.rooms {
            if room.level == level {
                count += 1;
            }
        }
        count
    }
}

#[derive(Clone, Copy)]
pub struct Spawn {
    pub kind: u32,
    pub post: Vec3,
    pub beat: Vec3,
    pub guard: bool,
    pub crawler: bool,
}

impl Spawn {
    /// Bosses, fish and the guards of a portal, which reinforcements don't copy.
    pub fn special(&self) -> bool {
        self.guard || self.kind == kind::ROTFISH || self.kind == kind::CHTHON || self.kind == kind::OLD_ONE
    }
}

#[derive(Clone, Copy)]
pub struct Pickup {
    pub item: u32,
    pub at: Vec3,
}

pub struct Plan {
    pub stage: usize,
    pub start: usize,
    pub foyer: usize,
    pub guard: usize,
    pub exit: usize,
    pub key: usize,
    pub pool: usize,
    pub ferry: usize,
    pub loft: usize,
    pub interior: Vec<usize>,
    pub links: Vec<Door>,
}

impl Plan {
    pub fn first_stair(&self) -> usize {
        GROUND + self.stage * STAIRS_PER_LEVEL
    }
}

pub struct World {
    pub sectors: Vec<Sector>,
    pub doors: Vec<Door>,
    pub locks: [usize; LEVELS],
    pub goals: [Vec3; LEVELS],
    pub spawns: Vec<Spawn>,
    pub pickups: Vec<Pickup>,
}

impl World {
    pub fn new(request: &Request) -> World {
        let origin = vec3(0.0, 0.0, 0.0);
        let nobody = Spawn { kind: 0, post: origin, beat: origin, guard: false, crawler: false };
        World {
            sectors: vec![Sector::new(0, 0, NOWHERE, 0.0, 0); ROOMS],
            doors: Vec::new(),
            locks: [0; LEVELS],
            goals: [origin; LEVELS],
            spawns: vec![nobody; request.recruits.len() + AUTHORED + LEVELS],
            pickups: Vec::new(),
        }
    }
}
