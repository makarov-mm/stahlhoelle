//! The game's random draws: `std::mt19937`, with the draws of a saved campaign replayed first.

const SIZE: usize = 624;
const MIDDLE: usize = 397;

pub struct Random {
    state: [u32; SIZE],
    next: usize,
    saved: Vec<u32>,
    pub rolls: Vec<u32>,
}

impl Random {
    pub fn new(seed: u32, saved: &[u32]) -> Random {
        let mut state = [0u32; SIZE];
        state[0] = seed;
        for i in 1..SIZE {
            let last = state[i - 1];
            state[i] = (last ^ (last >> 30)).wrapping_mul(1812433253).wrapping_add(i as u32);
        }
        Random { state, next: SIZE, saved: saved.to_vec(), rolls: Vec::new() }
    }

    fn twist(&mut self) {
        for i in 0..SIZE {
            let joined = (self.state[i] & 0x8000_0000) | (self.state[(i + 1) % SIZE] & 0x7fff_ffff);
            let odd = if joined & 1 == 1 { 0x9908_b0df } else { 0 };
            self.state[i] = self.state[(i + MIDDLE) % SIZE] ^ (joined >> 1) ^ odd;
        }
        self.next = 0;
    }

    fn generate(&mut self) -> u32 {
        if self.next >= SIZE {
            self.twist();
        }
        let mut value = self.state[self.next];
        self.next += 1;
        value ^= value >> 11;
        value ^= (value << 7) & 0x9d2c_5680;
        value ^= (value << 15) & 0xefc6_0000;
        value ^ (value >> 18)
    }

    /// From 0 to `count` - 1. The engine advances even when a saved draw takes its place.
    pub fn draw(&mut self, count: usize) -> usize {
        let generated = self.generate();
        let at = self.rolls.len();
        let value = if at < self.saved.len() { self.saved[at] } else { generated };
        self.rolls.push(value);
        value as usize % count
    }

    /// The same draw as a distance in metres.
    pub fn metres(&mut self, count: usize) -> f32 {
        self.draw(count) as f32
    }

    pub fn shuffle<T: Copy>(&mut self, items: &mut Vec<T>) {
        let mut end = items.len();
        while end > 1 {
            let other = self.draw(end);
            let held = items[end - 1];
            items[end - 1] = items[other];
            items[other] = held;
            end -= 1;
        }
    }
}
