//! The parts that a room consists of. The game's `Builder` makes meshes and obstacles of them. It
//! also has some finished set pieces, which move, make sounds or have a text.

use crate::geometry::{Obstacle, Vec3, high, low, magnitude, vec3};

/// The numbers of the game's `Finish`.
pub mod finish {
    pub const WALL: u32 = 0;
    pub const IRON: u32 = 1;
    pub const GUNMETAL: u32 = 2;
    pub const WALKWAY: u32 = 3;
    pub const COPPER: u32 = 4;
    pub const STRIPE: u32 = 5;
    pub const WATER: u32 = 6;
    pub const IVORY: u32 = 7;
    pub const JADE: u32 = 8;
    pub const AMBER: u32 = 9;
    pub const RED: u32 = 10;
    pub const VIOLET: u32 = 11;
    pub const MARK: u32 = 12;
    pub const TILE: u32 = 13;
    pub const BLACK: u32 = 14;
    pub const GLASS: u32 = 17;
    pub const SILVER: u32 = 18;
    pub const PEARL: u32 = 19;
    pub const SLATE: u32 = 20;
    pub const OLIVE: u32 = 21;
    pub const CRIMSON: u32 = 22;
    pub const PANEL: u32 = 24;
    pub const BASIN_TILE: u32 = 25;
    pub const COOLANT: u32 = 26;
    pub const PLANET: u32 = 28;
    pub const DAWN: u32 = 29;
    pub const STARFIELD: u32 = 30;
    pub const ARC: u32 = 32;
    pub const BRICK: u32 = 33;
    pub const SOOT: u32 = 34;
    pub const PLANKS: u32 = 35;
    pub const TIMBER: u32 = 36;
    pub const RUST: u32 = 37;
    pub const COBBLE: u32 = 38;
    pub const PLASTER: u32 = 39;
    pub const EMBER: u32 = 40;
    pub const SANDSTONE: u32 = 41;
    pub const MARBLE: u32 = 42;
    pub const MOSSY: u32 = 43;
    pub const GOLD: u32 = 44;
    pub const LAVA: u32 = 45;
    pub const SNOW: u32 = 46;
    pub const ICE: u32 = 47;
    pub const BASALT: u32 = 48;
    pub const FLESH: u32 = 49;
}

/// What a plaque says.
#[derive(Clone, Copy)]
pub enum Text {
    Name,
    LowerFloor,
    UpperFloor,
}

/// The game's models of still things.
#[derive(Clone, Copy)]
pub enum Statue {
    Guardian,
    Skull,
}

/// Loose things that can be pushed about.
#[derive(Clone, Copy)]
pub enum Prop {
    Fuel,
    Drum,
    Crate,
}

/// Somebody who faces the front has `u` on the right and `n` pointing at them.
#[derive(Clone, Copy)]
pub struct Frame {
    pub origin: Vec3,
    pub u: Vec3,
    pub n: Vec3,
}

impl Frame {
    pub fn facing(origin: Vec3, n: Vec3) -> Frame {
        Frame { origin, u: vec3(n.z, 0.0, -n.x), n }
    }

    /// The same direction, seen from another place in this frame.
    pub fn moved(&self, to: Vec3) -> Frame {
        Frame { origin: self.point(to), u: self.u, n: self.n }
    }

    pub fn along_x(&self) -> bool {
        self.u.x != 0.0
    }

    pub fn point(&self, p: Vec3) -> Vec3 {
        self.origin.add(self.u.scale(p.x)).add(self.n.scale(p.z)).plus(0.0, p.y, 0.0)
    }

    pub fn direction(&self, v: Vec3) -> Vec3 {
        self.u.scale(v.x).plus(0.0, v.y, 0.0).add(self.n.scale(v.z))
    }

    pub fn size(&self, s: Vec3) -> Vec3 {
        vec3(
            magnitude(self.u.x) * s.x + magnitude(self.n.x) * s.z,
            s.y,
            magnitude(self.u.z) * s.x + magnitude(self.n.z) * s.z,
        )
    }
}

/// A water surface with half its extents.
#[derive(Clone, Copy)]
pub struct Pool {
    pub centre: Vec3,
    pub x: f32,
    pub z: f32,
}

/// Collects a room's parts as words: a number for the kind of part, and what the game needs to
/// build it. It also keeps what later parts have to avoid.
pub struct Canvas {
    pub words: Vec<u32>,
    pub obstacles: Vec<Obstacle>,
    pub props: Vec<Vec3>,
    pub pool: Option<Pool>,
    /// The incubators in the whole campaign so far.
    pub pods: usize,
    /// Whether the room's geometry is loaded. If not, parts that can only be seen are left out.
    visible: bool,
}

impl Canvas {
    pub fn new(visible: bool, pods: usize) -> Canvas {
        Canvas { words: Vec::new(), obstacles: Vec::new(), props: Vec::new(), pool: None, pods, visible }
    }

    fn float(&mut self, value: f32) {
        self.words.push(value.to_bits());
    }

    fn vector(&mut self, v: Vec3) {
        self.float(v.x);
        self.float(v.y);
        self.float(v.z);
    }

    fn frame(&mut self, f: &Frame) {
        self.vector(f.origin);
        self.vector(f.n);
    }

    /// A kind of part, and its finish or another number.
    fn part(&mut self, kind: u32, number: u32) {
        self.words.push(kind);
        self.words.push(number);
    }

    fn cuboid(&mut self, kind: u32, finish: u32, centre: Vec3, size: Vec3) {
        self.part(kind, finish);
        self.vector(centre);
        self.vector(size);
    }

    /// Something blocks the way between two corners.
    fn occupy(&mut self, a: Vec3, b: Vec3) {
        let lo = vec3(low(a.x, b.x), low(a.y, b.y), low(a.z, b.z));
        let hi = vec3(high(a.x, b.x), high(a.y, b.y), high(a.z, b.z));
        self.obstacles.push(Obstacle { lo, hi });
    }

    fn occupy_box(&mut self, centre: Vec3, size: Vec3) {
        let half = size.scale(0.5);
        self.occupy(centre.sub(half), centre.add(half));
    }

    /// The following parts share a mesh whose pivot is given.
    pub fn group(&mut self, pivot: Vec3) {
        if self.visible {
            self.words.push(0);
            self.vector(pivot);
        }
    }

    /// The following parts share meshes of their own.
    pub fn still(&mut self) {
        if self.visible {
            self.words.push(1);
        }
    }

    pub fn box_(&mut self, finish: u32, centre: Vec3, size: Vec3) {
        if self.visible {
            self.cuboid(2, finish, centre, size);
        }
    }

    /// A box that is also an obstacle.
    pub fn solid(&mut self, finish: u32, centre: Vec3, size: Vec3) {
        self.cuboid(3, finish, centre, size);
        self.occupy_box(centre, size);
    }

    /// An obstacle that can't be seen, between two corners.
    pub fn block(&mut self, a: Vec3, b: Vec3) {
        self.words.push(4);
        self.vector(a);
        self.vector(b);
        self.occupy(a, b);
    }

    pub fn tube(&mut self, finish: u32, a: Vec3, b: Vec3, radius: f32, sides: u32) {
        if !self.visible {
            return;
        }
        self.part(5, finish);
        self.vector(a);
        self.vector(b);
        self.float(radius);
        self.words.push(sides);
    }

    pub fn quad(&mut self, finish: u32, a: Vec3, b: Vec3, c: Vec3, d: Vec3) {
        if !self.visible {
            return;
        }
        self.part(6, finish);
        for corner in [a, b, c, d] {
            self.vector(corner);
        }
    }

    pub fn triangle(&mut self, finish: u32, a: Vec3, b: Vec3, c: Vec3) {
        if !self.visible {
            return;
        }
        self.part(7, finish);
        for corner in [a, b, c] {
            self.vector(corner);
        }
    }

    /// A flat ring parallel to the frame.
    pub fn ring(&mut self, finish: u32, frame: &Frame, centre: Vec3, radius: f32, width: f32, sides: u32) {
        if !self.visible {
            return;
        }
        self.part(8, finish);
        self.frame(frame);
        self.vector(centre);
        self.float(radius);
        self.float(width);
        self.words.push(sides);
    }

    pub fn light(&mut self, at: Vec3, colour: Vec3, radius: f32) {
        self.lamp(at, colour, radius, false);
    }

    /// A light that flickers.
    pub fn flame(&mut self, at: Vec3, colour: Vec3, radius: f32) {
        self.lamp(at, colour, radius, true);
    }

    fn lamp(&mut self, at: Vec3, colour: Vec3, radius: f32, flicker: bool) {
        self.words.push(9);
        self.vector(at);
        self.vector(colour);
        self.float(radius);
        self.words.push(flicker as u32);
    }

    /// A strip light that hangs from the roof.
    pub fn hanging_lamp(&mut self, finish: u32, at: Vec3, roof: f32, along_x: bool, colour: Vec3) {
        self.part(10, finish);
        self.vector(at);
        self.float(roof);
        self.words.push(along_x as u32);
        self.vector(colour);
    }

    pub fn plaque(&mut self, text: Text, frame: &Frame, y: f32, pixel: f32) {
        let number = match text {
            Text::Name => 0,
            Text::LowerFloor => 1,
            Text::UpperFloor => 2,
        };
        self.part(11, number);
        self.frame(frame);
        self.float(y);
        self.float(pixel);
    }

    /// A solid piece of the room's outer wall.
    pub fn wall(&mut self, finish: u32, centre: Vec3, size: Vec3) {
        self.cuboid(12, finish, centre, size);
        self.occupy_box(centre, size);
    }

    pub fn water(&mut self, pool: Pool) {
        self.words.push(13);
        self.vector(pool.centre);
        self.float(pool.x);
        self.float(pool.z);
        self.pool = Some(pool);
    }

    /// A place where a fire can be heard.
    pub fn hearth(&mut self, at: Vec3) {
        self.words.push(14);
        self.vector(at);
    }

    pub fn prop(&mut self, prop: Prop, base: Vec3, half: f32, height: f32) {
        let number = match prop {
            Prop::Fuel => 0,
            Prop::Drum => 1,
            Prop::Crate => 2,
        };
        self.part(15, number);
        self.vector(base);
        self.float(half);
        self.float(height);
        self.props.push(base);
    }

    pub fn statue(&mut self, statue: Statue, frame: &Frame) {
        let number = match statue {
            Statue::Guardian => 0,
            Statue::Skull => 1,
        };
        self.part(16, number);
        self.frame(frame);
    }

    /// A ladder up to 3.15 m, towards -Z.
    pub fn ladder(&mut self, foot: Vec3) {
        self.words.push(17);
        self.vector(foot);
    }

    /// A platform that goes up, or `slide` metres along X.
    pub fn lift(&mut self, base: Vec3, slide: f32) {
        self.words.push(18);
        self.vector(base);
        self.float(slide);
        self.occupy_box(base.plus(0.0, 0.10, 0.0), vec3(2.8, 0.2, 2.8));
    }

    /// A wall fan.
    pub fn blower(&mut self, hub: Vec3, radius: f32) {
        self.words.push(19);
        self.vector(hub);
        self.float(radius);
    }

    /// A desk with a terminal, whose text the game knows.
    pub fn desk(&mut self, front: &Frame, display: u32) {
        self.part(20, display);
        self.frame(front);
        self.occupy_box(front.point(vec3(0.0, 0.425, 0.0)), front.size(vec3(2.2, 0.85, 0.9)));
    }

    /// A machine with four turning spikes.
    pub fn rotor(&mut self, floor: Vec3, stone: bool) {
        self.part(21, stone as u32);
        self.vector(floor);
        let hub = floor.plus(0.0, 1.04, 0.0);
        self.occupy(floor.sub(vec3(0.55, 0.0, 0.55)), hub.plus(0.55, 0.15, 0.55));
    }

    /// An incubator, which something can break out of. `landing` is that far in front of it.
    pub fn pod(&mut self, frame: &Frame, tank: bool, mature: bool, landing: f32) {
        self.part(22, tank as u32);
        self.frame(frame);
        self.words.push(mature as u32);
        self.float(landing);
        let base = frame.origin;
        self.occupy(base.sub(vec3(0.58, 0.0, 0.58)), base.plus(0.58, 3.78, 0.58));
        self.pods += 1;
    }

    /// The level's portal above a point of the floor.
    pub fn rift(&mut self, floor: Vec3) {
        self.words.push(23);
        self.vector(floor);
    }

    /// The shell of a level's first room, with the exhibit behind its window. `shell` has the same
    /// obstacles.
    pub fn entrance(&mut self, floor: u32, wall: u32, beam: u32, shell: &Canvas) {
        self.part(24, floor);
        self.words.push(wall);
        self.words.push(beam);
        self.obstacles.extend_from_slice(&shell.obstacles);
    }
}

/// Draws in a frame.
pub struct Brush<'a> {
    pub to: &'a mut Canvas,
    pub f: Frame,
}

impl<'a> Brush<'a> {
    /// Draws the same way round in another place of this frame.
    pub fn moved(&mut self, to: Vec3) -> Brush<'_> {
        let f = self.f.moved(to);
        Brush { to: &mut *self.to, f }
    }

    pub fn cube(&mut self, finish: u32, centre: Vec3, size: Vec3) {
        self.to.box_(finish, self.f.point(centre), self.f.size(size));
    }

    pub fn solid(&mut self, finish: u32, centre: Vec3, size: Vec3) {
        self.to.solid(finish, self.f.point(centre), self.f.size(size));
    }

    pub fn block(&mut self, a: Vec3, b: Vec3) {
        self.to.block(self.f.point(a), self.f.point(b));
    }

    pub fn rod(&mut self, finish: u32, a: Vec3, b: Vec3, radius: f32, sides: u32) {
        self.to.tube(finish, self.f.point(a), self.f.point(b), radius, sides);
    }

    pub fn ring(&mut self, finish: u32, centre: Vec3, radius: f32, width: f32, sides: u32) {
        self.to.ring(finish, &self.f, centre, radius, width, sides);
    }

    pub fn light(&mut self, at: Vec3, colour: Vec3, radius: f32) {
        self.to.light(self.f.point(at), colour, radius);
    }
}
