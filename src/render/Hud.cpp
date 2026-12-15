#include "render/Hud.h"
#include "levels/Objectives.h"
#include "storage/SaveSlots.h"

#include "game/Items.h"
#include "world/Scene.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <string_view>

gpu::HudPacket hudPacket(const CameraView &view, const FrameState &state, const Scene &scene) {
    gpu::HudPacket packet{};
    packet.uiScale = state.uiScale;
    if (state.preview) {
        static_assert(Thumbnail::width * Thumbnail::height == std::size(packet.preview));
        packet.showPreview = 1;
        std::ranges::copy(state.preview->pixels, packet.preview);
    }

    const int level = sectors[static_cast<std::size_t>(state.room)].level;
    const auto &currentSector = sectors[static_cast<std::size_t>(state.room)];
    const float feetY = view.eye.y - kEyeHeight;
    const float rawStorey = (feetY - floorY) / storeyPitch;
    const float cameraStorey = currentSector.stairwell
                                   ? std::clamp(rawStorey, static_cast<float>(currentSector.storey),
                                                static_cast<float>(currentSector.storey + 1))
                                   : static_cast<float>(currentSector.storey);
    const int activeStorey = currentSector.stairwell
                                 ? std::clamp(static_cast<int>(std::lround(rawStorey)), currentSector.storey,
                                              currentSector.storey + 1)
                                 : currentSector.storey;
    int keyRoom = -1;
    if (scene.arenaLevel < 0)
        for (std::size_t i = 0; i < pickups.size(); ++i) {
            const int room = pickupRooms[i];
            if (pickups[i].item != Item::Keycard || sectors[room].level != level || !state.visited[room] ||
                !scene.placements[scene.slots.items + i].shown)
                continue;
            const auto at = pickups[i].at;
            keyRoom = room;
            packet.keyPin = {at.x, at.z, static_cast<float>(sectors[room].storey),
                             .86f + .14f * std::sin(5.f * state.time)};
            break;
        }
    float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
    int minStorey = activeStorey, maxStorey = activeStorey;
    std::uint32_t rooms = 0, links = 0;
    for (std::size_t j = 0; j < sectors.size(); j++) {
        const Sector &s = sectors[j];
        if (!scene.arenaRooms[j] || s.level != level || rooms == gpu::kMapRooms)
            continue;
        x0 = std::min(x0, s.x0);
        x1 = std::max(x1, s.x1);
        z0 = std::min(z0, s.z0);
        z1 = std::max(z1, s.z1);
        minStorey = std::min(minStorey, s.storey);
        maxStorey = std::max(maxStorey, s.stairwell ? s.storey + 1 : s.storey);
        const auto hall = s.hall();
        packet.nodes[rooms] = {hall.x0, hall.z0, hall.x1, hall.z1};
        packet.bays[rooms] = {s.bay.x0, s.bay.z0, s.bay.x1, s.bay.z1};
        const float seen = int(j) == keyRoom      ? 3.f
                           : int(j) == state.room ? 2.f
                           : state.visited[j]     ? 1.f
                                                  : 0.f;
        packet.visits[rooms++] = {seen, static_cast<float>(s.storey),
                                  static_cast<float>(s.compound()) + (s.stairwell ? 2.f : 0.f),
                                  int(j) == state.room ? 3.2f : 2.35f};
    }
    packet.storey = {static_cast<float>(activeStorey), cameraStorey, static_cast<float>(minStorey),
                     static_cast<float>(maxStorey)};
    for (std::size_t i = 0; i < doors.size(); i++)
        if (scene.arenaRooms[doors[i].a] && scene.arenaRooms[doors[i].b] &&
            sectors[static_cast<std::size_t>(doors[i].a)].level == level && links < gpu::kMapDoors) {
            const int doorStorey =
                std::clamp(static_cast<int>(std::lround((doors[i].base - floorY) / storeyPitch)), -3, 4);
            packet.links[links++] = {doors[i].x, doors[i].z, state.lockedDoors[i] ? 2.f : float(state.openDoors[i]),
                                     2.f * static_cast<float>(doorStorey + 4) + float(doors[i].alongX)};
        }
    packet.navigation = {view.eye.x, view.eye.z, view.forward.x, view.forward.z};
    const float halfSpan = std::max(42.f, .58f * std::max(x1 - x0, z1 - z0) + 14.f);
    if (state.flags & kMapOverview)
        packet.map = {(x0 + x1) * .5f, (z0 + z1) * .5f, halfSpan, cameraStorey};
    else
        packet.map = {view.eye.x, view.eye.z, 46.f, cameraStorey};
    packet.screen = {state.fade, float(state.screen), float(state.chosen),
                     float(std::min(state.lines.size(), std::size_t{gpu::kMenuRows}))};

    auto flashes = std::min(scene.flashes.size(), std::size_t{gpu::kFlashes});
    std::copy_n(scene.flashes.begin(), flashes, packet.flashes);
    const auto &rig = scene.rigs[level];
    if (rig.room == state.room) {
        const auto at = rig.lamp;
        packet.vent = {at.x + 1.13f, at.y + .39f, at.z, state.time + 1};
        if (!(scene.brokenLights & (1u << level)) && !(state.flags & kBlackout)) {
            const float glow = std::sin(state.time * 2.4f) > .88f && std::cos(state.time * 41) < 0 ? .13f : 1.f;
            packet.shaft = {at.x, at.y, at.z, glow};
            if (flashes < gpu::kFlashes)
                packet.flashes[flashes++] = {{at.x, at.y - .21f, at.z, .22f}, {4 * glow, 6 * glow, 8 * glow, 0}, {}};
        }
    }
    packet.counts = {rooms, links, static_cast<std::uint32_t>(flashes), state.dead ? 1u : 0u};
    for (unsigned i = 0; i < kPuffs; ++i) {
        const auto &puff = scene.placements[scene.slots.puffs + i];
        if (!puff.shown)
            continue;
        const auto index = packet.puffCount++;
        packet.puffSphere[index] = {puff.origin.x, puff.origin.y, puff.origin.z, .5f * length(puff.x)};
        packet.puffStage[index] = float(std::min(puff.frame, kPuffAges - 1)) / float(kPuffAges - 1);
    }
    static_assert(doorCapacity <= gpu::kDoorWords * 32);
    for (std::size_t i = 0; i < doors.size(); ++i) {
        packet.transmission[i] = std::clamp(state.lift[i] / doorHeight, 0.f, 1.f);
        const auto bit = 1u << (i % 32);
        if (state.openDoors[i])
            packet.openDoors[i / 32] |= bit;
        if (state.lockedDoors[i])
            packet.lockedDoors[i / 32] |= bit;
    }
    const Vec3 goal = kGoals[level];
    const auto encounter = encounters[level];
    if (scene.arenaLevel < 0 && (state.room == encounter.approach || state.room == encounter.chamber)) {
        unsigned count = 0;
        for (std::size_t i = 0; i < spawns.size() && count < std::size(packet.guards); ++i) {
            if (!spawns[i].portalGuard || spawnRooms[i] != encounter.approach)
                continue;
            const auto &p = scene.placements[scene.slots.enemies + i];
            if (p.shown && scene.collision[scene.firstMovingBox + i].hi.y > sectors[spawnRooms[i]].base - 2.f)
                packet.guards[count++] = {p.origin.x, p.origin.z, static_cast<float>(sectors[sectorAt(p.origin)].storey), 1};
        }
    }
    if (state.markObjective)
        packet.guards[0] = {state.objective.x, state.objective.z,
                            static_cast<float>(sectors[sectorAt(state.objective)].storey), 2.f};
    packet.terminal = scene.activeTerminal;
    const float portalY = sectors[static_cast<std::size_t>(encounter.chamber)].base + (gpu::kPortalY - floorY);
    packet.portal = {goal.x, static_cast<float>(level), portalY, state.portalReady ? 1.f : 0.f};
    packet.prevEye = {view.eye.x, view.eye.y, view.eye.z, 0.f};
    packet.prevForward = {view.forward.x, view.forward.y, view.forward.z, 0.f};
    packet.prevRight = {view.right.x, view.right.y, view.right.z, 0.f};
    packet.prevUp = {view.up.x, view.up.y, view.up.z, 0.f};
    packet.temporal = {0.f, 0.f, static_cast<float>(state.aaMode), 0.f};
    packet.cameraFx = {state.hurtX, state.hurtY, state.dofAperture, state.dofFocus};

    // ---- Ripples: the shader wants the age of each ----
    std::ranges::copy(scene.ripples, packet.ripples);
    for (gpu::vec4 &wave : packet.ripples)
        wave.z = std::fmod(scene.rippleClock - wave.z + 7200.f, 7200.f);

    // ---- Text, four characters to a word; the typeface has capitals, digits and a little punctuation ----
    constexpr std::size_t rowChars = gpu::kTextRowWords * 4;
    const auto line = [&](std::size_t row, std::string_view text) {
        std::string localized;
        if ((row == gpu::kMessageRow || row == gpu::kPromptRow) && state.useKey != "E") {
            localized = translateHint(text, state.language, state.useKey);
            text = localized;
        } else if (state.language != Language::English) {
            localized = translate(text, state.language);
            text = localized;
        }
        std::size_t count = 0;
        for (; !text.empty() && count < rowChars; ++count) {
            auto &word = packet.text[row * gpu::kTextRowWords + count / 4];
            (count % 4 == 0 ? word.x : count % 4 == 1 ? word.y : count % 4 == 2 ? word.z : word.w) = readGlyph(text);
        }
        gpu::uvec4 &lengths = packet.lengths[row / 4];
        (row % 4 == 0   ? lengths.x
         : row % 4 == 1 ? lengths.y
         : row % 4 == 2 ? lengths.z
                        : lengths.w) = static_cast<std::uint32_t>(count);
    };
    const bool photoHud = (state.flags & kPhotoHud) != 0;
    line(gpu::kTitleRow, photoHud && state.screen == Screen::Game ? "PHOTO MODE" : "STAHLHÖLLE");
    if (state.screen == Screen::Game) {
        if (photoHud) {
            line(gpu::kSectorRow, state.photoLens);
            const std::string_view mode = (state.flags & kPathTraced) ? "PATH TRACE" : "LIVE RT";
            const std::string_view tracer = (state.flags & kComputeBvh) ? "  COMPUTE" : "";
            const std::string spp =
                ((state.flags & kPathTraced) || state.dofAperture > 0.f) && state.photoSamples > 0
                    ? std::format("  {} SPP", state.photoSamples)
                    : "";
            line(gpu::kModeRow,
                 std::format("{}{}{}{}", mode, tracer, spp,
                             state.framesPerSecond ? std::format("  {} FPS", state.framesPerSecond) : ""));
            line(gpu::kHintRow, "F / LMB AUTOFOCUS   WHEEL FOCUS   ARROWS DOF");
        } else {
            const auto &sector = sectors[state.room];
            if (!state.matchStatus.empty())
                line(gpu::kSectorRow, state.matchStatus);
            else if (currentLayout >= LayoutVersion::Storeys && scene.arenaLevel < 0)
                line(gpu::kSectorRow, std::format("{} - FLOOR {} - SECTOR {:02}", sector.name, activeStorey, state.room + 1));
            else
                line(gpu::kSectorRow, std::format("{} - SECTOR {:02}", sector.name, state.room + 1));
            const std::string_view mode = (state.flags & kPathTraced) ? "PATH TRACE" : "LIVE RT";
            const std::string_view tracer = (state.flags & kComputeBvh) ? "  COMPUTE" : "";
            const std::string scaleTag = state.renderScale < 100 ? std::format("  {}%", state.renderScale) : "";
            line(gpu::kModeRow,
                 std::format("{}{}{}{}", mode, tracer, scaleTag,
                             state.framesPerSecond ? std::format("  {} FPS", state.framesPerSecond) : ""));
            line(gpu::kHintRow, "F1 CONTROLS");
        }
    } else
        line(gpu::kSectorRow, state.screen == Screen::Ending     ? "THE END"
                              : state.screen == Screen::Settings ? "SETTINGS"
                                                                 : state.menuHeading);
    line(gpu::kHealthRow, std::format("{}", state.health));
    line(gpu::kArmourRow, std::format("{}", state.armour));
    line(gpu::kAmmoRow, std::format("{}", state.ammunition));
    line(gpu::kHealthLabel, "HEALTH");
    line(gpu::kArmourLabel, "ARMOUR");
    line(gpu::kAmmoLabel, state.ammoName);
    line(gpu::kWeaponRow, state.weaponName);
    line(gpu::kMessageRow, state.message);
    line(gpu::kBannerRow, state.banner);
    line(gpu::kSummaryRow, state.summary);
    line(gpu::kPromptRow, state.prompt);
    for (std::size_t i = 0; i < gpu::kWeapons; i++) {
        gpu::uvec4 &group = packet.arsenal[i / 4];
        (i % 4 == 0   ? group.x
         : i % 4 == 1 ? group.y
         : i % 4 == 2 ? group.z
                      : group.w) = static_cast<std::uint32_t>(state.arsenal[i]);
        line(gpu::kRoundsRow + i, i == 0 ? "-" : std::format("{}", state.rounds[i]));
        line(gpu::kKeyRow + i, std::format("{}", i + 1));
    }
    for (std::size_t i = 0; i < std::min(state.lines.size(), std::size_t{gpu::kMenuRows}); i++)
        line(gpu::kMenuRow + i, state.lines[i]);
    static_assert(gpu::kMenuRow + gpu::kMenuRows == gpu::kRoundsRow);
    if (state.flags & kHelpShown)
        for (std::size_t i = 0; i < state.manual.size(); ++i)
            line(gpu::kHelpRow + i, state.manual[i]);
    return packet;
}
