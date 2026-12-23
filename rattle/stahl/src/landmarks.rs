//! Tells how long a way across a level is at least, so that a search doesn't lose itself in side rooms.
//! Some landmarks lie at the far ends of the level. If one end of a way is a hundred metres farther from
//! a landmark than the other one, then the way is no shorter than that.

use crate::geometry::magnitude;
use crate::navigation::{CELL, Grid, STEP};

const COUNT: usize = 4;
/// Only for those who need at least so much space. All hunters need more centimetres than that.
const SPACE: u8 = 42;
/// The lengths of a straight and a diagonal step, which has to be rounded down.
const STRAIGHT: u16 = 29;
const DIAGONAL: u16 = 41;
const UNIT: f32 = CELL / STRAIGHT as f32;
/// One for each length that a step can have, and one for the present distance.
const QUEUES: usize = DIAGONAL as usize + 1;
const FAR: u16 = u16::MAX;

/// The distances of all nodes from each landmark, or `FAR` if there is no way or only one of 900 m.
pub struct Landmarks(Vec<[u16; COUNT]>);

impl Landmarks {
    /// Each landmark is as far as possible from the ones before it.
    pub fn new(grid: &Grid) -> Landmarks {
        let mut nearest = from_the_middle(grid);
        let mut all = vec![[FAR; COUNT]; nearest.len()];
        for k in 0..COUNT {
            let distances = Spread::new(grid).run(farthest(&nearest));
            for node in 0..distances.len() {
                all[node][k] = distances[node];
                if k == 0 || distances[node] < nearest[node] {
                    nearest[node] = distances[node];
                }
            }
        }
        Landmarks(all)
    }

    /// A length that no way between two nodes falls below.
    pub fn bound(&self, a: usize, b: usize, space: f32) -> f32 {
        if space < SPACE as f32 {
            return 0.0;
        }
        let mut most = 0;
        for k in 0..COUNT {
            let (a, b) = (self.0[a][k], self.0[b][k]);
            let gap = if a < b { b - a } else { a - b };
            if gap > most {
                most = gap;
            }
        }
        most as f32 * UNIT
    }
}

/// The distances from a node in the part of the level where most nodes hang together.
fn from_the_middle(grid: &Grid) -> Vec<u16> {
    let (mut best, mut most) = (Vec::new(), 0);
    for i in 0..4 {
        let distances = Spread::new(grid).run(grid.height.len() * (2 * i + 1) / 8);
        let mut inside = 0;
        for distance in &distances {
            inside += (*distance != FAR) as usize;
        }
        if inside > most || i == 0 {
            most = inside;
            best = distances;
        }
        if most * 2 > grid.height.len() {
            break;
        }
    }
    best
}

fn farthest(distances: &[u16]) -> usize {
    let mut best = 0;
    for node in 0..distances.len() {
        if distances[node] != FAR && (distances[best] == FAR || distances[node] > distances[best]) {
            best = node;
        }
    }
    best
}

/// Finds the distances from one node to all others. It ignores that nobody can cut corners.
struct Spread<'a> {
    grid: &'a Grid,
    distances: Vec<u16>,
    /// The nodes to go on from. Those at a distance d are in queue d % QUEUES.
    queues: Vec<Vec<u32>>,
    waiting: usize,
}

impl<'a> Spread<'a> {
    fn new(grid: &'a Grid) -> Spread<'a> {
        let mut queues = Vec::new();
        for _ in 0..QUEUES {
            queues.push(Vec::new());
        }
        Spread { grid, distances: vec![FAR; grid.height.len()], queues, waiting: 0 }
    }

    fn run(mut self, start: usize) -> Vec<u16> {
        if start < self.distances.len() {
            self.reach(start, 0);
        }
        let mut here = 0;
        while self.waiting > 0 {
            while let Some(node) = self.queues[here as usize % QUEUES].pop() {
                self.waiting -= 1;
                // Some nodes have been reached on a shorter way since then.
                if self.distances[node as usize] == here {
                    self.expand(node as usize, here);
                }
            }
            here += 1;
        }
        self.distances
    }

    fn reach(&mut self, node: usize, distance: u16) {
        self.distances[node] = distance;
        self.queues[distance as usize % QUEUES].push(node as u32);
        self.waiting += 1;
    }

    fn expand(&mut self, node: usize, here: u16) {
        if here >= FAR - DIAGONAL {
            return;
        }
        let (column, row) = self.grid.place(node);
        for dz in -1..2 {
            for dx in -1..2 {
                let distance = here + if dx == 0 || dz == 0 { STRAIGHT } else { DIAGONAL };
                let (first, end) = self.grid.floors(column + dx, row + dz);
                for next in first..end {
                    let climb = magnitude(self.grid.height[next] - self.grid.height[node]);
                    if distance < self.distances[next] && self.grid.clearance[next] >= SPACE && climb <= STEP {
                        self.reach(next, distance);
                    }
                }
            }
        }
    }
}
