//! The shells of rooms and the equipment that all levels share. The game's `Kit.cpp` has some of it
//! for the rooms that stay in C++.

use crate::canvas::{Brush, Canvas, Frame, Pool, finish};
use crate::dress::Room;
use crate::geometry::{DOOR_HALF_WIDTH, Rect, Sector, Vec3, WALL, Wall, high, insert, low, magnitude, vec3};

const DOOR_HEIGHT: f32 = 3.5;
const FOUNDATION: f32 = 0.68;
const SIDES: [f32; 2] = [-1.0, 1.0];

/// One of the four directions in which a room has a wall.
#[derive(Clone, Copy)]
pub struct Side {
    along_x: bool,
    inward: f32,
}

pub const WEST: Side = Side { along_x: false, inward: 1.0 };
pub const EAST: Side = Side { along_x: false, inward: -1.0 };
pub const NORTH: Side = Side { along_x: true, inward: 1.0 };
pub const SOUTH: Side = Side { along_x: true, inward: -1.0 };

/// The middle of a wall's inner face, at a height.
pub fn face(wall: &Wall, y: f32) -> Frame {
    let normal = wall.normal();
    Frame::facing(wall.middle().add(normal.scale(WALL)).plus(0.0, y, 0.0), normal)
}

/// The face of the room's wall on one side, at height zero. A hall of several plots has more than
/// one such wall, and this is the longest.
pub fn wall_frame(s: &Sector, side: Side) -> Frame {
    let (all, c) = (s.outline, s.centre());
    let (near, far, middle) = if side.along_x { (all.z0, all.z1, c.x) } else { (all.x0, all.x1, c.z) };
    let plane = if side.inward > 0.0 { near } else { far };
    let mut longest = Wall { along_x: side.along_x, plane, lo: middle, hi: middle, inward: side.inward };
    if s.merged() {
        for wall in s.perimeter() {
            if wall.along_x == side.along_x
                && wall.inward == side.inward
                && wall.hi - wall.lo > longest.hi - longest.lo
            {
                longest = wall;
            }
        }
    }
    face(&longest, 0.0)
}

#[derive(Clone, Copy)]
struct Opening {
    u: f32,
    bottom: f32,
    top: f32,
}

/// The doorways in a wall, from the lowest up.
fn openings(room: &Room<'_>, f: &Frame, half: f32) -> Vec<Opening> {
    let mut found: Vec<Opening> = Vec::new();
    for door in &room.doors {
        if door.along_x != f.along_x() || door.base < room.s.base - 0.05 || door.base >= room.s.roof {
            continue;
        }
        let delta = vec3(door.x, 0.0, door.z).sub(f.origin);
        let u = delta.dot(f.u);
        if magnitude(delta.dot(f.n) + WALL) < 0.01 && magnitude(u) < half {
            let mut at = found.len();
            while at > 0 && door.base < found[at - 1].bottom {
                at -= 1;
            }
            found.insert(at, Opening { u, bottom: door.base, top: door.base + DOOR_HEIGHT });
        }
    }
    found
}

fn slab(to: &mut Canvas, finish: u32, f: &Frame, across: (f32, f32), up: (f32, f32)) {
    let (width, height) = (across.1 - across.0, up.1 - up.0);
    if width > 0.001 && height > 0.001 {
        let centre = vec3((across.0 + across.1) * 0.5, (up.0 + up.1) * 0.5, -WALL * 0.5);
        to.wall(finish, f.point(centre), f.size(vec3(width, height, WALL)));
    }
}

/// The inner half of a wall with its doorways, from the foundation up to the ceiling.
fn wall(to: &mut Canvas, room: &Room<'_>, f: &Frame, half: f32) {
    let openings = openings(room, f, half);
    let mut cuts = vec![-half, half];
    for it in &openings {
        insert(&mut cuts, low(high(it.u - DOOR_HALF_WIDTH, -half), half));
        insert(&mut cuts, low(high(it.u + DOOR_HALF_WIDTH, -half), half));
    }
    for i in 1..cuts.len() {
        let across = (cuts[i - 1], cuts[i]);
        if across.1 - across.0 <= 0.001 {
            continue;
        }
        let middle = (across.0 + across.1) * 0.5;
        let mut y = room.s.base - FOUNDATION;
        for it in &openings {
            if middle > it.u - DOOR_HALF_WIDTH && middle < it.u + DOOR_HALF_WIDTH {
                slab(to, room.p.wall, f, across, (y, it.bottom));
                y = high(y, it.top);
            }
        }
        slab(to, room.p.wall, f, across, (y, room.s.roof));
    }
}

/// A floor slab with its top on the room's floor.
fn floor(to: &mut Canvas, room: &Room<'_>, part: Rect) {
    let c = part.centre();
    to.solid(room.p.floor, c.plus(0.0, room.s.base - 0.34, 0.0), vec3(part.x1 - part.x0, 0.68, part.z1 - part.z0));
}

fn ceiling(to: &mut Canvas, room: &Room<'_>, part: Rect) {
    let c = part.centre();
    to.solid(room.p.wall, c.plus(0.0, room.s.roof + 0.22, 0.0), vec3(part.x1 - part.x0, 0.44, part.z1 - part.z0));
}

/// A wall along every run of the room's outline.
fn outer_walls(to: &mut Canvas, room: &Room<'_>) {
    for it in room.s.perimeter() {
        if it.hi > it.lo {
            wall(to, room, &face(&it, 0.0), (it.hi - it.lo) * 0.5);
        }
    }
}

/// The walls and the ceiling. Without a bay, beams cross the shorter span.
pub fn enclosure(to: &mut Canvas, room: &Room<'_>) {
    let s = room.s;
    if s.compound() {
        for part in [s.hall(), s.bay] {
            ceiling(to, room, part);
        }
        outer_walls(to, room);
        return;
    }
    let (all, c) = (s.outline, s.centre());
    let (width, depth) = (all.x1 - all.x0, all.z1 - all.z0);
    ceiling(to, room, all);
    for side in [WEST, EAST, NORTH, SOUTH] {
        let half = 0.5 * if side.along_x { width } else { depth };
        wall(to, room, &wall_frame(s, side), half);
    }
    let along_x = width < depth;
    let (span, length) = if along_x { (width, depth) } else { (depth, width) };
    let bays = high(2.0, (length / 4.5).round()) as i32;
    for i in 1..bays {
        let t = length * (i as f32 / bays as f32 - 0.5);
        if along_x {
            to.box_(room.p.trim, c.plus(0.0, s.roof - 0.18, t), vec3(span, 0.36, 0.34));
        } else {
            to.box_(room.p.trim, c.plus(t, s.roof - 0.18, 0.0), vec3(0.34, 0.36, span));
        }
    }
}

pub fn shell(to: &mut Canvas, room: &Room<'_>) {
    let s = room.s;
    if !s.compound() {
        floor(to, room, s.outline);
        enclosure(to, room);
        return;
    }
    for part in [s.hall(), s.bay] {
        floor(to, room, part);
        ceiling(to, room, part);
    }
    outer_walls(to, room);
}

/// Floor slabs around a pit in the hall.
pub fn floor_around(to: &mut Canvas, room: &Room<'_>, pit: Rect) {
    let hall = room.s.hall();
    floor(to, room, Rect { x0: hall.x0, x1: hall.x1, z0: hall.z0, z1: pit.z0 });
    floor(to, room, Rect { x0: hall.x0, x1: hall.x1, z0: pit.z1, z1: hall.z1 });
    floor(to, room, Rect { x0: hall.x0, x1: pit.x0, z0: pit.z0, z1: pit.z1 });
    floor(to, room, Rect { x0: pit.x1, x1: hall.x1, z0: pit.z0, z1: pit.z1 });
    if room.s.compound() {
        floor(to, room, room.s.bay);
    }
}

/// The tiled lining of a pit, with water in it.
pub fn basin(to: &mut Canvas, room: &Room<'_>, pit: Rect, bottom: f32, surface: f32) {
    let c = pit.centre();
    let (width, depth) = (pit.x1 - pit.x0, pit.z1 - pit.z0);
    to.water(Pool { centre: c.plus(0.0, surface, 0.0), x: width * 0.5, z: depth * 0.5 });
    to.solid(finish::BASIN_TILE, c.plus(0.0, bottom - 0.1, 0.0), vec3(width, 0.2, depth));
    let lining = 0.1;
    let (height, middle) = (room.s.base - bottom, (room.s.base + bottom) * 0.5);
    for x in [pit.x0 + lining * 0.5, pit.x1 - lining * 0.5] {
        to.solid(finish::BASIN_TILE, vec3(x, middle, c.z), vec3(lining, height, depth));
    }
    for z in [pit.z0 + lining * 0.5, pit.z1 - lining * 0.5] {
        to.solid(finish::BASIN_TILE, vec3(c.x, middle, z), vec3(width, height, lining));
    }
    to.quad(
        finish::WATER,
        vec3(pit.x0, surface, pit.z0),
        vec3(pit.x0, surface, pit.z1),
        vec3(pit.x1, surface, pit.z1),
        vec3(pit.x1, surface, pit.z0),
    );
}

/// A raised deck on posts at most 5 m apart.
pub fn deck(to: &mut Canvas, area: Rect, top: f32, ground: f32) {
    let c = area.centre().plus(0.0, top - 0.15, 0.0);
    let (width, depth) = (area.x1 - area.x0, area.z1 - area.z0);
    to.solid(finish::WALKWAY, c, vec3(width, 0.3, depth));
    to.box_(finish::IRON, c.plus(0.0, -0.23, 0.0), vec3(width - 0.1, 0.16, depth - 0.1));
    let columns = high(2.0, (width / 5.0).ceil() + 1.0) as i32;
    let rows = high(2.0, (depth / 5.0).ceil() + 1.0) as i32;
    let height = top - 0.3 - ground;
    let between = |a: f32, b: f32, i: i32, count: i32| a + (b - a) * (i as f32 / (count - 1) as f32);
    for i in 0..columns {
        for j in 0..rows {
            if i > 0 && i < columns - 1 && j > 0 && j < rows - 1 {
                continue;
            }
            let x = between(area.x0 + 0.3, area.x1 - 0.3, i, columns);
            let z = between(area.z0 + 0.3, area.z1 - 0.3, j, rows);
            to.solid(finish::IRON, vec3(x, ground + height * 0.5, z), vec3(0.2, height, 0.2));
        }
    }
}

/// A concrete barrier along X with a hazard band.
pub fn barrier(to: &mut Canvas, base: Vec3, length: f32) {
    to.solid(finish::WALL, base.plus(0.0, 0.225, 0.0), vec3(length, 0.45, 0.62));
    to.solid(finish::WALL, base.plus(0.0, 0.725, 0.0), vec3(length, 0.55, 0.32));
    to.box_(finish::STRIPE, base.plus(0.0, 1.02, 0.0), vec3(length, 0.04, 0.34));
}

/// A vertical strip light on a wall.
pub fn wall_lamp(b: &mut Brush<'_>, along: f32, y: f32, tube: u32, colour: Vec3) {
    b.cube(finish::GUNMETAL, vec3(along, y, 0.06), vec3(0.42, 1.9, 0.12));
    b.cube(tube, vec3(along, y, 0.14), vec3(0.2, 1.6, 0.06));
    b.light(vec3(along, y, 0.62), colour, 0.35);
}

/// An equipment cabinet around the middle of the frame.
pub fn rack(b: &mut Brush<'_>) {
    b.solid(finish::BLACK, vec3(0.0, 1.15, 0.0), vec3(1.0, 2.3, 0.8));
    b.cube(finish::GUNMETAL, vec3(0.0, 2.33, 0.0), vec3(1.06, 0.06, 0.86));
    for i in 0..5 {
        let y = 0.42 + i as f32 * 0.4;
        let lamp = if i % 3 == 1 { finish::AMBER } else { finish::JADE };
        b.cube(finish::GUNMETAL, vec3(0.0, y, 0.405), vec3(0.86, 0.3, 0.012));
        b.cube(lamp, vec3(-0.24, y + 0.08, 0.415), vec3(0.3, 0.04, 0.012));
    }
}

/// Pipes along a wall between two places, the lowest at height `y`.
pub fn pipes(b: &mut Brush<'_>, from: f32, end: f32, y: f32, count: u32) {
    for i in 0..count {
        let height = y + i as f32 * 0.52;
        let pipe = if i % 2 != 0 { finish::COPPER } else { finish::IRON };
        b.rod(pipe, vec3(from, height, 0.24), vec3(end, height, 0.24), 0.16, 16);
        let mut t = from + 1.2;
        while t < end {
            b.rod(finish::IRON, vec3(t, height, 0.24), vec3(t + 0.14, height, 0.24), 0.22, 16);
            t += 3.2;
        }
    }
}

/// A freight container 6.1 m long.
pub fn container(to: &mut Canvas, base: Vec3, along_x: bool, body: u32) {
    let normal = if along_x { vec3(0.0, 0.0, 1.0) } else { vec3(1.0, 0.0, 0.0) };
    let mut b = Brush { to, f: Frame::facing(base, normal) };
    b.solid(body, vec3(0.0, 1.3, 0.0), vec3(6.1, 2.6, 2.44));
    for side in SIDES {
        for k in -5..6 {
            b.cube(body, vec3(k as f32 * 0.52, 1.3, side * 1.235), vec3(0.14, 2.3, 0.06));
        }
        for y in [0.08, 2.52] {
            b.cube(finish::IRON, vec3(0.0, y, side * 1.2), vec3(6.16, 0.16, 0.1));
        }
        let x = side * 3.08;
        for y in [0.3, 2.3] {
            b.rod(finish::PEARL, vec3(x, y, -0.9), vec3(x, y, 0.9), 0.03, 6);
        }
        for z in [-0.35, 0.35] {
            b.rod(finish::PEARL, vec3(x, 0.15, z), vec3(x, 2.45, z), 0.03, 6);
        }
    }
}
