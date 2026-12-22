//! One level: its rooms, the lobby behind the authored entrance, and the storeys around it.

use crate::geometry::{AUTHORED as AUTHORED_NAME, Door, FLOOR, Rect, STAIRWELL, STOREY, Sector, high};
use crate::model::{AUTHORED, EXTRA_PER_LEVEL, PREVIOUS, Plan, Request, STAIRS_PER_LEVEL, Step, World};
use crate::random::Random;
use crate::storeys;

/// The interior rooms' numbers, in the order that the first shuffle takes them.
fn interior(request: &Request, stage: usize, first_extra: usize) -> Vec<usize> {
    let entrance = request.entrances[stage];
    let mut rooms = Vec::new();
    for id in 0..AUTHORED {
        let taken = id == entrance.start || id == entrance.guard || id == entrance.exit;
        if request.rooms[id].level == stage && !taken {
            rooms.push(id);
        }
    }
    for i in 0..request.rooms_on(stage) {
        rooms.push(first_extra + i);
    }
    for i in 0..EXTRA_PER_LEVEL {
        rooms.push(PREVIOUS + stage * EXTRA_PER_LEVEL + i);
    }
    rooms
}

pub fn plan(
    request: &Request,
    world: &mut World,
    random: &mut Random,
    stage: usize,
    first_extra: usize,
    min_z: f32,
) -> Step<Plan> {
    let entrance = request.entrances[stage];
    let start = entrance.start;
    let mut rooms = interior(request, stage, first_extra);
    random.shuffle(&mut rooms);
    let foyer = rooms[rooms.len() - 1];

    let entry = request.rooms[start];
    world.sectors[start] = Sector::new(AUTHORED_NAME, 0, entry.outline, entry.roof, stage);
    let lobby_width = 32.0 + random.metres(3);
    let w = high(entry.outline.x1 - entry.outline.x0 + 4.0, lobby_width);
    let h = 21.0 + random.metres(2);
    let x = entrance.x + if entrance.along_x { 0.0 } else { w / 2.0 };
    let z = entrance.z + if entrance.along_x { h / 2.0 } else { 0.0 };
    let style = random.draw(8) as u32;
    let outline = Rect { x0: x - w / 2.0, x1: x + w / 2.0, z0: z - h / 2.0, z1: z + h / 2.0 };
    world.sectors[foyer] = Sector::new(style, style, outline, 9.0, stage);

    let door = Door { a: start, b: foyer, x: entrance.x, z: entrance.z, along_x: entrance.along_x, base: FLOOR };
    let mut plan = Plan {
        stage,
        start,
        foyer,
        guard: entrance.guard,
        exit: entrance.exit,
        key: 0,
        pool: 0,
        ferry: 0,
        loft: 0,
        interior: rooms,
        links: vec![door],
    };
    storeys::place(world, random, &mut plan, min_z)?;
    Ok(plan)
}

pub fn put_room(world: &mut World, plan: &Plan, id: usize, outline: Rect, roof: f32, style: u32, storey: i32) {
    let label = if id == plan.exit || id == plan.guard { AUTHORED_NAME } else { style };
    let mut room = Sector::new(label, style, outline, roof, plan.stage);
    room.base = FLOOR + storey as f32 * STOREY;
    room.storey = storey;
    world.sectors[id] = room;
}

pub fn put_stairwell(world: &mut World, stage: usize, id: usize, outline: Rect, style: u32, storey: i32) {
    let roof = FLOOR + (storey + 1) as f32 * STOREY + 7.4;
    let mut hall = Sector::new(STAIRWELL, style, outline, roof, stage);
    hall.base = FLOOR + storey as f32 * STOREY;
    hall.storey = storey;
    hall.stairwell = true;
    world.sectors[id] = hall;
}

/// The next level starts behind all rooms of this one.
pub fn southern_edge(world: &World, plan: &Plan, min_z: f32) -> f32 {
    let mut edge = min_z;
    for id in &plan.interior {
        edge = high(edge, world.sectors[*id].outline.z1 + 3.0);
    }
    for stair in plan.first_stair()..plan.first_stair() + STAIRS_PER_LEVEL {
        edge = high(edge, world.sectors[stair].outline.z1 + 3.0);
    }
    edge = high(edge, world.sectors[plan.guard].outline.z1 + 3.0);
    high(edge, world.sectors[plan.exit].outline.z1 + 3.0)
}
