//! Works for the game in a process of its own. It generates campaigns, builds the navigation grid
//! of a level, finds ways across the last grid, and plans rooms with their furniture and reliefs.
//! Each request gets one reply.

mod architecture;
mod authored;
mod canvas;
mod cells;
mod chamber;
mod dress;
mod facade;
mod furniture;
mod geometry;
mod graph;
mod halls;
mod interior;
mod kit;
mod level;
mod model;
mod navigation;
mod populate;
mod random;
mod reinforce;
mod stairwell;
mod storeys;
mod supplies;
mod survey;
mod wire;

use model::{Request, Step, World};
use navigation::Navigator;
use random::Random;
use std::io::{self, Read, Write};
use wire::Message;

const LARGEST_REQUEST: usize = 1 << 28;

fn generate(request: &Request) -> Step<(World, Vec<u32>)> {
    let mut random = Random::new(request.seed, &request.rolls);
    let mut world = World::new(request);
    let mut first_extra = model::AUTHORED;
    let mut min_z = f32::MIN;
    for stage in 0..model::LEVELS {
        let plan = level::plan(request, &mut world, &mut random, stage, first_extra, min_z)?;
        min_z = level::southern_edge(&world, &plan, min_z);
        let extra = request.rooms_on(stage);
        populate::populate(request, &mut world, &mut random, &plan, first_extra, extra)?;
        world.doors.extend_from_slice(&plan.links);
        first_extra += extra;
    }
    if world.doors.len() != model::DOORS {
        return Err("Campaign door count mismatch");
    }
    reinforce::reinforce(request, &mut world)?;
    Ok((world, random.rolls))
}

fn serve(body: &[u8], navigator: &mut Option<Navigator>) -> Step<Vec<u8>> {
    match wire::read_message(body)? {
        Message::Campaign(request) => {
            let (world, rolls) = generate(&request)?;
            Ok(wire::write_world(&world, &rolls))
        }
        Message::Grid(grid) => {
            *navigator = Some(Navigator::new(grid));
            Ok(wire::write_done())
        }
        Message::Survey(site) => {
            let grid = survey::build(&site)?;
            let reply = wire::write_grid(&grid);
            *navigator = Some(Navigator::new(grid));
            Ok(reply)
        }
        Message::Dress(plans, reliefs) => Ok(wire::write_rooms(&dress::dress(&plans, &reliefs))),
        Message::Furnish(plans, order) => Ok(wire::write_rooms(&interior::furnish(&plans, &order))),
        Message::Route(query) => match navigator {
            Some(navigator) => Ok(wire::write_way(&navigator.route(query)?)),
            None => Err("Route without a grid"),
        },
    }
}

fn main() {
    let mut input = io::stdin();
    let mut output = io::stdout();
    let mut navigator = None;
    let mut header = [0u8; 4];
    while input.read_exact(&mut header).is_ok() {
        let length = u32::from_le_bytes(header) as usize;
        if length > LARGEST_REQUEST {
            break;
        }
        let mut body = vec![0u8; length];
        if input.read_exact(&mut body).is_err() {
            break;
        }
        let reply = match serve(&body, &mut navigator) {
            Ok(reply) => reply,
            Err(why) => wire::write_error(why),
        };
        let size = (reply.len() as u32).to_le_bytes();
        if output.write_all(&size).is_err() || output.write_all(&reply).is_err() || output.flush().is_err() {
            break;
        }
    }
}
