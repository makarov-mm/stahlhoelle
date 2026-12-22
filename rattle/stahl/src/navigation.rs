//! The shortest way across a level, as in the game's `Navigation.cpp`. The grid holds the heights at
//! which somebody can stand in every cell. Doors count as open.

use crate::geometry::{Vec3, vec3};
use crate::model::Step;

pub const CELL: f32 = 0.4;
const STEP: f32 = 0.45; // The height that can be climbed from one cell to the next.
const REACH: f32 = 1.5; // How far the ends of a way may be from a floor.
const MOST_EXPANSIONS: usize = 600000;
const NONE: usize = usize::MAX;

/// A node is a floor in a cell. Nodes are numbered by cell and then from the lowest floor up, the
/// order of the game's own numbers, since that decides between ways of the same length.
pub struct Grid {
    pub id: u32,
    pub x: f32,
    pub z: f32,
    pub columns: i32,
    pub rows: i32,
    /// The length of a cell's diagonal, as the game's library rounds it.
    pub diagonal: f32,
    /// The first node of each cell, and the number of nodes at the end.
    pub first: Vec<usize>,
    /// The cell of each node.
    pub cell: Vec<i32>,
    pub height: Vec<f32>,
    /// The free space around each node in centimetres.
    pub clearance: Vec<u8>,
}

#[derive(Clone, Copy)]
pub struct Query {
    pub grid: u32,
    pub from: Vec3,
    pub to: Vec3,
    pub radius: f32,
}

fn magnitude(a: f32) -> f32 {
    if a < 0.0 { -a } else { a }
}

impl Grid {
    fn cell_at(&self, x: f32, z: f32) -> Option<i32> {
        let column = ((x - self.x) / CELL).floor() as i32;
        let row = ((z - self.z) / CELL).floor() as i32;
        if column < 0 || row < 0 || column >= self.columns || row >= self.rows {
            None
        } else {
            Some(row * self.columns + column)
        }
    }

    fn centre(&self, node: usize) -> Vec3 {
        let cell = self.cell[node];
        vec3(
            self.x + ((cell % self.columns) as f32 + 0.5) * CELL,
            self.height[node],
            self.z + ((cell / self.columns) as f32 + 0.5) * CELL,
        )
    }

    /// The floor nearest in height, in the cell of `feet` or in one of the cells around it.
    fn node_at(&self, feet: Vec3, space: f32) -> usize {
        let (mut best, mut nearest) = (NONE, REACH);
        for dz in [0.0, -CELL, CELL] {
            for dx in [0.0, -CELL, CELL] {
                let aside = if dx == 0.0 && dz == 0.0 {
                    0.0
                } else if dx == 0.0 || dz == 0.0 {
                    CELL
                } else {
                    self.diagonal
                };
                if let Some(cell) = self.cell_at(feet.x + dx, feet.z + dz) {
                    let at = cell as usize;
                    for node in self.first[at]..self.first[at + 1] {
                        let gap = magnitude(self.height[node] - feet.y) + aside;
                        if gap < nearest && self.clearance[node] as f32 >= space {
                            nearest = gap;
                            best = node;
                        }
                    }
                }
            }
        }
        best
    }

    /// The node that can be stepped onto in the cell `dx`, `dz` away.
    fn neighbour(&self, from: usize, dx: i32, dz: i32, space: f32) -> usize {
        let cell = self.cell[from];
        let (column, row) = (cell % self.columns + dx, cell / self.columns + dz);
        if column < 0 || row < 0 || column >= self.columns || row >= self.rows {
            return NONE;
        }
        let height = self.height[from];
        let at = (row * self.columns + column) as usize;
        let (mut best, mut least) = (NONE, STEP);
        for node in self.first[at]..self.first[at + 1] {
            let gap = magnitude(self.height[node] - height);
            if gap <= least && self.clearance[node] as f32 >= space {
                least = gap;
                best = node;
            }
        }
        best
    }

    /// A lower bound of the way that is left.
    fn estimate(&self, node: usize, target: Vec3) -> f32 {
        let at = self.centre(node);
        let (x, z) = (magnitude(at.x - target.x), magnitude(at.z - target.z));
        if x < z { z + 0.41421 * x } else { x + 0.41421 * z }
    }
}

#[derive(Clone, Copy)]
struct Entry {
    priority: f32,
    node: usize,
}

fn before(a: Entry, b: Entry) -> bool {
    a.priority < b.priority || (a.priority == b.priority && a.node < b.node)
}

/// The nodes to visit, as a binary heap with the best one first.
struct Open(Vec<Entry>);

impl Open {
    fn push(&mut self, entry: Entry) {
        let mut at = self.0.len();
        self.0.push(entry);
        while at > 0 {
            let above = (at - 1) / 2;
            if !before(entry, self.0[above]) {
                break;
            }
            self.0[at] = self.0[above];
            at = above;
        }
        self.0[at] = entry;
    }

    fn pop(&mut self) -> Option<Entry> {
        let last = self.0.pop()?;
        let count = self.0.len();
        if count == 0 {
            return Some(last);
        }
        let first = self.0[0];
        let mut at = 0;
        while 2 * at + 1 < count {
            let mut below = 2 * at + 1;
            if below + 1 < count && before(self.0[below + 1], self.0[below]) {
                below += 1;
            }
            if !before(self.0[below], last) {
                break;
            }
            self.0[at] = self.0[below];
            at = below;
        }
        self.0[at] = last;
        Some(first)
    }
}

pub struct Navigator {
    pub grid: Grid,
    cost: Vec<f32>,
    parent: Vec<usize>,
    /// The last search that reached each node. The costs and parents of older ones don't count.
    mark: Vec<u32>,
    search: u32,
    open: Open,
}

impl Navigator {
    pub fn new(grid: Grid) -> Navigator {
        let nodes = grid.height.len();
        Navigator {
            grid,
            cost: vec![0.0; nodes],
            parent: vec![NONE; nodes],
            mark: vec![0; nodes],
            search: 0,
            open: Open(Vec::new()),
        }
    }

    fn visit(&mut self, node: usize, parent: usize, cost: f32, target: Vec3) {
        if self.mark[node] == self.search && self.cost[node] <= cost {
            return;
        }
        self.mark[node] = self.search;
        self.cost[node] = cost;
        self.parent[node] = parent;
        let priority = cost + self.grid.estimate(node, target);
        self.open.push(Entry { priority, node });
    }

    fn expand(&mut self, node: usize, target: Vec3, space: f32) {
        let cost = self.cost[node];
        for dz in -1..2 {
            for dx in -1..2 {
                if dx == 0 && dz == 0 {
                    continue;
                }
                let diagonal = dx != 0 && dz != 0;
                // Diagonal steps must not cut the corner of an obstacle.
                if diagonal
                    && (self.grid.neighbour(node, dx, 0, space) == NONE
                        || self.grid.neighbour(node, 0, dz, space) == NONE)
                {
                    continue;
                }
                let next = self.grid.neighbour(node, dx, dz, space);
                if next != NONE {
                    let length = if diagonal { 1.41421 } else { 1.0 };
                    self.visit(next, node, cost + CELL * length, target);
                }
            }
        }
    }

    fn way(&self, start: usize, goal: usize) -> Vec<Vec3> {
        let mut nodes = Vec::new();
        let mut at = goal;
        while at != start {
            nodes.push(at);
            at = self.parent[at];
        }
        let mut way = Vec::new();
        for i in 0..nodes.len() {
            way.push(self.grid.centre(nodes[nodes.len() - 1 - i]));
        }
        way
    }

    /// The way without its start, or nothing if there is none.
    pub fn route(&mut self, query: Query) -> Step<Vec<Vec3>> {
        if query.grid != self.grid.id {
            return Err("Route on a grid that the worker doesn't have");
        }
        let space = query.radius * 100.0;
        let start = self.grid.node_at(query.from, space);
        let goal = self.grid.node_at(query.to, space);
        if start == NONE || goal == NONE {
            return Ok(Vec::new());
        }
        if self.search == u32::MAX {
            self.mark = vec![0; self.grid.height.len()];
            self.search = 0;
        }
        self.search += 1;
        self.open = Open(Vec::new());
        let target = self.grid.centre(goal);
        self.visit(start, NONE, 0.0, target);
        for _ in 0..MOST_EXPANSIONS {
            let entry = match self.open.pop() {
                Some(entry) => entry,
                None => break,
            };
            let node = entry.node;
            if entry.priority > self.cost[node] + self.grid.estimate(node, target) + 0.001 {
                continue; // A cheaper way to this node was found after it was queued.
            }
            if node == goal {
                return Ok(self.way(start, goal));
            }
            self.expand(node, target, space);
        }
        Ok(Vec::new())
    }
}
