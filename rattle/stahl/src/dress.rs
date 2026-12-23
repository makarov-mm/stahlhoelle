//! What the game wants to have planned: whole rooms, or reliefs for finished ones.

use crate::canvas::Canvas;
use crate::facade;
use crate::geometry::{DOOR_HALF_WIDTH, Door, Sector, Vec3, magnitude, vec3};
use crate::levels::{ENTRANCES, PALETTES};

/// The finishes and the light of a level.
#[derive(Clone, Copy)]
pub struct Palette {
    pub floor: u32,
    pub wall: u32,
    pub trim: u32,
    pub lamp: u32,
    pub light: Vec3,
}

pub struct Plans {
    pub sectors: Vec<Sector>,
    pub doors: Vec<Door>,
}

/// A room with the doors in its walls.
pub struct Room<'a> {
    pub id: usize,
    pub s: &'a Sector,
    pub p: Palette,
    pub doors: Vec<Door>,
}

impl Plans {
    pub fn room(&self, id: usize) -> Room<'_> {
        let s = &self.sectors[id];
        let mut doors = Vec::new();
        for door in &self.doors {
            if door.a == id || door.b == id {
                doors.push(*door);
            }
        }
        Room { id, s, p: PALETTES[s.level], doors }
    }
}

impl<'a> Room<'a> {
    /// Whether the level starts here.
    pub fn entrance(&self) -> bool {
        self.id == ENTRANCES[self.s.level].start
    }

    /// Whether something of twice this size keeps clear of the doors' landings and of the passage
    /// between the hall and its bay.
    pub fn fits(&self, centre: Vec3, x: f32, z: f32) -> bool {
        for dx in [-x, x] {
            for dz in [-z, z] {
                if !self.s.contains(centre.x + dx, centre.z + dz, -0.3) {
                    return false;
                }
            }
        }
        let touches = |at: Vec3, dx: f32, dz: f32| {
            magnitude(centre.x - at.x) < x + dx && magnitude(centre.z - at.z) < z + dz
        };
        let jamb = DOOR_HALF_WIDTH + 0.55;
        for door in &self.doors {
            let (dx, dz) = if door.along_x { (jamb, 3.2) } else { (3.2, jamb) };
            if touches(vec3(door.x, 0.0, door.z), dx, dz) {
                return false;
            }
        }
        if !self.s.compound() {
            return true;
        }
        let join = self.s.join();
        let (dx, dz) = if join.along_x { (1.0, 1.65) } else { (1.65, 1.0) };
        !touches(join.middle(), dx, dz)
    }
}

/// A finished room that is to get wall reliefs, ceiling beams and floor insets.
#[derive(Clone, Copy)]
pub struct Relief {
    pub room: usize,
    pub visible: bool,
    /// Whether the floor has room for insets, with no pool or casting channel.
    pub insets: bool,
}

/// The parts for each room, in the order of the list.
pub fn dress(plans: &Plans, reliefs: &[Relief]) -> Vec<Canvas> {
    let mut rooms = Vec::new();
    for relief in reliefs {
        let mut canvas = Canvas::new(relief.visible, 0);
        facade::dress(&mut canvas, &plans.room(relief.room), relief);
        rooms.push(canvas);
    }
    rooms
}
