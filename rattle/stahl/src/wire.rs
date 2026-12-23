//! The bytes of requests and replies: 32-bit little-endian words, with floats as their bits. Only a
//! grid has lists of single bytes.

use crate::canvas::Canvas;
use crate::dress::{Plans, Relief};
use crate::geometry::{Door, Obstacle, Rect, Sector, Vec3, vec3};
use crate::interior::{Job, Order};
use crate::levels::ENTRANCES;
use crate::model::{LEVELS, Step, World, chamber};
use crate::navigation::{Grid, Query};
use crate::survey::Site;

/// Raise this with `kProtocol` in `RattleLink.h`.
const PROTOCOL: u32 = 8;

pub enum Message {
    Campaign(u32),
    Grid(Grid),
    Route(Query),
    Survey(Site),
    Dress(Plans, Vec<Relief>),
    Furnish(Plans, Order),
}

struct Reader<'a> {
    bytes: &'a [u8],
    at: usize,
}

impl<'a> Reader<'a> {
    fn word(&mut self) -> Step<u32> {
        let at = self.at;
        if self.bytes.len() - at < 4 {
            return Err("Truncated request");
        }
        self.at = at + 4;
        Ok(u32::from_le_bytes([self.bytes[at], self.bytes[at + 1], self.bytes[at + 2], self.bytes[at + 3]]))
    }

    fn byte(&mut self) -> Step<u8> {
        if self.at >= self.bytes.len() {
            return Err("Truncated request");
        }
        let value = self.bytes[self.at];
        self.at += 1;
        Ok(value)
    }

    fn below(&mut self, limit: usize) -> Step<usize> {
        let value = self.word()? as usize;
        if value < limit { Ok(value) } else { Err("Number out of range in a request") }
    }

    /// The length of a list, each of whose entries takes some words.
    fn count(&mut self, words: usize) -> Step<usize> {
        let count = self.word()? as usize;
        if count <= (self.bytes.len() - self.at) / (4 * words) { Ok(count) } else { Err("Truncated request") }
    }

    fn flag(&mut self) -> Step<bool> {
        Ok(self.below(2)? == 1)
    }

    fn float(&mut self) -> Step<f32> {
        let value = f32::from_bits(self.word()?);
        if value > -1.0e6 && value < 1.0e6 { Ok(value) } else { Err("Coordinate out of range in a request") }
    }

    fn vector(&mut self) -> Step<Vec3> {
        let x = self.float()?;
        let y = self.float()?;
        let z = self.float()?;
        Ok(vec3(x, y, z))
    }

    fn rect(&mut self) -> Step<Rect> {
        let x0 = self.float()?;
        let x1 = self.float()?;
        let z0 = self.float()?;
        let z1 = self.float()?;
        Ok(Rect { x0, x1, z0, z1 })
    }
}

pub fn read_message(bytes: &[u8]) -> Step<Message> {
    let mut from = Reader { bytes, at: 0 };
    if from.word()? != PROTOCOL {
        return Err("The game and the worker use different protocols. Rebuild both");
    }
    let message = match from.word()? {
        1 => Message::Campaign(from.word()?),
        2 => Message::Grid(read_grid(&mut from)?),
        3 => Message::Route(read_query(&mut from)?),
        4 => Message::Survey(read_site(&mut from)?),
        5 => {
            let plans = read_plans(&mut from)?;
            let reliefs = read_reliefs(&mut from, plans.sectors.len())?;
            Message::Dress(plans, reliefs)
        }
        6 => {
            let plans = read_plans(&mut from)?;
            let order = read_order(&mut from, plans.sectors.len())?;
            Message::Furnish(plans, order)
        }
        _ => return Err("Unknown kind of request"),
    };
    if from.at != bytes.len() {
        return Err("Extra bytes after a request");
    }
    Ok(message)
}

/// Each cell has the number of its floors as a byte. The floors' heights follow, and then their
/// clearances as bytes.
fn read_grid(from: &mut Reader<'_>) -> Step<Grid> {
    let id = from.word()?;
    let x = from.float()?;
    let z = from.float()?;
    let columns = from.below(1 << 15)?;
    let rows = from.below(1 << 15)?;
    let nodes = from.count(1)?;
    if columns == 0 {
        return Err("Empty grid");
    }
    let mut first = vec![0];
    let mut cell = Vec::new();
    for i in 0..columns * rows {
        for _ in 0..from.byte()? {
            cell.push(i as i32);
        }
        first.push(cell.len());
    }
    if cell.len() != nodes {
        return Err("Wrong number of floors in a grid");
    }
    let mut height = Vec::new();
    for _ in 0..nodes {
        height.push(from.float()?);
    }
    let mut clearance = Vec::new();
    for _ in 0..nodes {
        clearance.push(from.byte()?);
    }
    Ok(Grid { id, x, z, columns: columns as i32, rows: rows as i32, first, cell, height, clearance })
}

fn read_sector(from: &mut Reader<'_>) -> Step<Sector> {
    let style = from.below(chamber::COUNT)? as u32;
    let outline = from.rect()?;
    let roof = from.float()?;
    let level = from.below(LEVELS)?;
    let mut sector = Sector::new(style, outline, roof, level);
    sector.bay = from.rect()?;
    sector.plots = from.below(sector.hall_plots.len() + 1)?;
    if sector.plots == 0 {
        return Err("Room without a plot");
    }
    sector.main = from.rect()?;
    for i in 0..sector.hall_plots.len() {
        sector.hall_plots[i] = from.rect()?;
    }
    sector.base = from.float()?;
    sector.storey = from.word()? as i32;
    sector.stairwell = from.flag()?;
    Ok(sector)
}

fn read_sectors(from: &mut Reader<'_>) -> Step<Vec<Sector>> {
    let mut sectors = Vec::new();
    for _ in 0..from.count(39)? {
        sectors.push(read_sector(from)?);
    }
    Ok(sectors)
}

fn read_site(from: &mut Reader<'_>) -> Step<Site> {
    let id = from.word()?;
    let loaded = from.below(LEVELS + 1)?;
    let level = if loaded == 0 { None } else { Some(loaded - 1) };
    let sectors = read_sectors(from)?;
    let mut obstacles = Vec::new();
    for _ in 0..from.count(6)? {
        let lo = from.vector()?;
        let hi = from.vector()?;
        obstacles.push(Obstacle { lo, hi });
    }
    Ok(Site { id, level, sectors, obstacles })
}

fn read_door(from: &mut Reader<'_>, rooms: usize) -> Step<Door> {
    let a = from.below(rooms)?;
    let b = from.below(rooms)?;
    let x = from.float()?;
    let z = from.float()?;
    let along_x = from.flag()?;
    let base = from.float()?;
    Ok(Door { a, b, x, z, along_x, base })
}

fn read_plans(from: &mut Reader<'_>) -> Step<Plans> {
    let sectors = read_sectors(from)?;
    let mut doors = Vec::new();
    for _ in 0..from.count(6)? {
        doors.push(read_door(from, sectors.len())?);
    }
    Ok(Plans { sectors, doors })
}

fn read_reliefs(from: &mut Reader<'_>, rooms: usize) -> Step<Vec<Relief>> {
    let mut reliefs = Vec::new();
    for _ in 0..from.count(3)? {
        let room = from.below(rooms)?;
        let visible = from.flag()?;
        let insets = from.flag()?;
        reliefs.push(Relief { room, visible, insets });
    }
    Ok(reliefs)
}

fn read_job(from: &mut Reader<'_>, rooms: usize) -> Step<Job> {
    let room = from.below(rooms)?;
    let visible = from.flag()?;
    let mut supplies = Vec::new();
    for _ in 0..from.count(3)? {
        supplies.push(from.vector()?);
    }
    let mut patrols = Vec::new();
    for _ in 0..from.count(6)? {
        let post = from.vector()?;
        let beat = from.vector()?;
        patrols.push((post, beat));
    }
    Ok(Job { room, visible, supplies, patrols })
}

fn read_order(from: &mut Reader<'_>, rooms: usize) -> Step<Order> {
    let seed = from.word()?;
    let pods = from.below(1 << 16)?;
    let mut arrivals = Vec::new();
    for _ in 0..LEVELS {
        arrivals.push(from.vector()?);
    }
    let mut jobs = Vec::new();
    for _ in 0..from.count(4)? {
        jobs.push(read_job(from, rooms)?);
    }
    Ok(Order { seed, pods, arrivals, jobs })
}

fn read_query(from: &mut Reader<'_>) -> Step<Query> {
    let grid = from.word()?;
    let start = from.vector()?;
    let to = from.vector()?;
    let radius = from.float()?;
    Ok(Query { grid, from: start, to, radius })
}

struct Writer(Vec<u8>);

impl Writer {
    fn word(&mut self, value: u32) {
        self.0.extend_from_slice(&value.to_le_bytes());
    }

    fn count(&mut self, value: usize) {
        self.word(value as u32);
    }

    fn float(&mut self, value: f32) {
        self.word(value.to_bits());
    }

    fn vector(&mut self, it: Vec3) {
        self.float(it.x);
        self.float(it.y);
        self.float(it.z);
    }

    fn rect(&mut self, it: Rect) {
        self.float(it.x0);
        self.float(it.x1);
        self.float(it.z0);
        self.float(it.z1);
    }

    fn sector(&mut self, it: &Sector) {
        self.word(it.style);
        self.rect(it.outline);
        self.float(it.roof);
        self.count(it.level);
        self.rect(it.bay);
        self.count(it.plots);
        self.rect(it.main);
        for plot in it.hall_plots {
            self.rect(plot);
        }
        self.float(it.base);
        self.word(it.storey as u32);
        self.word(it.stairwell as u32);
    }
}

pub fn write_error(why: &str) -> Vec<u8> {
    let mut to = Writer(Vec::new());
    to.word(1);
    to.0.extend_from_slice(why.as_bytes());
    to.0
}

pub fn write_done() -> Vec<u8> {
    let mut to = Writer(Vec::new());
    to.word(0);
    to.0
}

/// The number of words of each room's parts, and then those.
pub fn write_rooms(rooms: &[Canvas]) -> Vec<u8> {
    let mut to = Writer(Vec::new());
    to.word(0);
    to.count(rooms.len());
    for room in rooms {
        to.count(room.words.len());
        for word in &room.words {
            to.word(*word);
        }
    }
    to.0
}

/// The grid in the form that `read_grid` takes.
pub fn write_grid(grid: &Grid) -> Vec<u8> {
    let mut to = Writer(Vec::new());
    to.word(0);
    to.word(grid.id);
    to.float(grid.x);
    to.float(grid.z);
    to.word(grid.columns as u32);
    to.word(grid.rows as u32);
    to.count(grid.height.len());
    for i in 1..grid.first.len() {
        to.0.push((grid.first[i] - grid.first[i - 1]) as u8);
    }
    for height in &grid.height {
        to.float(*height);
    }
    to.0.extend_from_slice(&grid.clearance);
    to.0
}

pub fn write_way(way: &[Vec3]) -> Vec<u8> {
    let mut to = Writer(Vec::new());
    to.word(0);
    to.count(way.len());
    for point in way {
        to.vector(*point);
    }
    to.0
}

pub fn write_world(world: &World) -> Vec<u8> {
    let mut to = Writer(Vec::new());
    to.word(0);
    to.count(world.sectors.len());
    for sector in &world.sectors {
        to.sector(sector);
    }
    to.count(world.doors.len());
    for door in &world.doors {
        to.count(door.a);
        to.count(door.b);
        to.float(door.x);
        to.float(door.z);
        to.word(door.along_x as u32);
        to.float(door.base);
    }
    for i in 0..LEVELS {
        to.count(ENTRANCES[i].start);
        to.count(ENTRANCES[i].guard);
        to.count(ENTRANCES[i].exit);
        to.count(world.locks[i]);
        to.vector(world.goals[i]);
    }
    to.count(world.spawns.len());
    for spawn in &world.spawns {
        to.word(spawn.kind);
        to.vector(spawn.post);
        to.vector(spawn.beat);
        to.word(spawn.guard as u32);
        to.word(spawn.crawler as u32);
    }
    to.count(world.pickups.len());
    for pickup in &world.pickups {
        to.word(pickup.item);
        to.vector(pickup.at);
    }
    to.0
}
