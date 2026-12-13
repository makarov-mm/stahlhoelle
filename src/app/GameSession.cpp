#include "app/GameSession.h"
#include "levels/Objectives.h"
#include <algorithm>

void GameSession::reset(Scene &scene) {
    player = Player{};
    station = Station{};
    countedKills = 0;
    scene.exhibits = {};
    scene.ripples = {};
    scene.rippleHead = 0;
    scene.flashes.clear();
    scene.activeTerminal = {};
    for (unsigned slot = 0; slot < scene.placements.size(); slot++)
        scene.place(slot, {});
}

void GameSession::start(Scene &scene, Modifier modifier) {
    run.begin(station, scene, modifier);
    if (run.arena())
        station.match.emplace(scene, run.stage, run.seed, run.type == GameType::Infection, arenaRules);
    const auto &arrival = kArrivals[run.stage];
    station.tick(scene, arrival.feet, 0);
    player.arrive(station.match ? *station.match->playerSpawn : arrival.feet, arrival.yaw);
    if (station.match)
        station.match->playerSpawn.reset();
}

void GameSession::countKills() {
    if (station.kills > countedKills) {
        records.kills += station.kills - countedKills;
        countedKills = station.kills;
        records.dirty = true;
    }
}

void GameSession::recordResult() {
    if (station.match) {
        const auto &match = *station.match;
        const bool infection = run.type == GameType::Infection;
        const bool won = match.playerWon();
        const unsigned points = unsigned(std::max(0, match.frags(0))) + (infection && won ? 100u : 0u);
        records.record(run, points, won);
    } else
        records.record(run, run.score(), run.victory);
}
