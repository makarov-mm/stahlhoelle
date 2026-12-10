#include "Scene.h"
#include "Deathmatch.h"
#include <random>

#include "Builder.h"
#include "CampaignRooms.h"
#include "Garrison.h"
#include "Items.h"
#include "Model.h"
#include "Navigation.h"
#include "Parallel.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <optional>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <tuple>

namespace {

constexpr float kSkinGain = 1.5f; // Quake skins are painted dark
// Skin upscaling factors and PN-triangle subdivision levels:
// held first-person weapons sit 20 cm from the eye and get 8x skins + 2 subdivision passes (16x triangles);
// characters get 4x skins + 1 subdivision pass (4x triangles); single-frame pickups/ordnance get 4x skins + 2 passes.
constexpr unsigned kWeaponSkin = 8, kFineSkin = 4, kCoarseSkin = 4;
constexpr unsigned kCharacterSubdiv = 1, kDetailSubdiv = 2;

// Tensioned cubic Hermite (Catmull-Rom) interpolation at `t` in [0, 1] between `b` and `c` with neighbours `a` and `d`.
Mesh blendCubic(const Mesh &a, const Mesh &b, const Mesh &c, const Mesh &d, float t) {
    if (t <= 0.f || &b == &c)
        return b;
    const float t2 = t * t, t3 = t2 * t;
    const float h00 = 2.f * t3 - 3.f * t2 + 1.f;
    const float h10 = t3 - 2.f * t2 + t;
    const float h01 = -2.f * t3 + 3.f * t2;
    const float h11 = t3 - t2;
    constexpr float kTension = .35f; // gentle curvature without overshooting fast melee swings or floor contacts

    Mesh mesh = b;
    for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
        const Vertex &v0 = a.vertices[i], &v1 = b.vertices[i], &v2 = c.vertices[i], &v3 = d.vertices[i];
        const Vec3 m1 = (v2.position - v0.position) * kTension;
        const Vec3 m2 = (v3.position - v1.position) * kTension;
        mesh.vertices[i].position = v1.position * h00 + m1 * h10 + v2.position * h01 + m2 * h11;

        const Vec3 nm1 = (v2.normal - v0.normal) * kTension;
        const Vec3 nm2 = (v3.normal - v1.normal) * kTension;
        mesh.vertices[i].normal = normalize(v1.normal * h00 + nm1 * h10 + v2.normal * h01 + nm2 * h11);
    }
    return mesh;
}

// Break the grounded pose into patches. Faces in one patch keep their relative
// positions as it settles and shrinks. All skins and bodies reuse the same frames.
Mesh crumble(const Mesh &rest, float time) {
    Mesh mesh = rest;
    constexpr float cell = .23f;
    for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
        const auto a = mesh.indices[i], b = mesh.indices[i + 1], c = mesh.indices[i + 2];
        const Vec3 centre =
            (rest.vertices[a].position + rest.vertices[b].position + rest.vertices[c].position) * (1.f / 3);
        const Vec3 pivot{(std::floor(centre.x / cell) + .5f) * cell, 0, (std::floor(centre.z / cell) + .5f) * cell};
        const float noise = std::sin(pivot.x * 17.1f + pivot.z * 41.3f);
        const float t = std::clamp((time - .16f * (1 + noise)) / .68f, 0.f, 1.f);
        const float scale = std::max(.001f, 1.f - t * t * (3 - 2 * t));
        const Vec3 scatter =
            normalize(Vec3{pivot.x + .08f * noise, 0, pivot.z}) * (.24f * t) + Vec3{0, .20f * t * (1 - t), 0};
        for (auto v : {a, b, c})
            mesh.vertices[v].position = pivot + (rest.vertices[v].position - pivot) * scale + scatter;
    }
    return mesh;
}

// Adds the meshes and instances of everything that moves, one placement each: enemies, items, the player's
// weapons, projectiles, scorch marks, fuel barrels and explosions.
class Cast {
  public:
    Cast(Scene &scene, const std::filesystem::path &assets, bool smoothCharacters)
        : scene_{scene}, models_{assets / "models"}, palette_{assets / "palette.lmp"},
          characterSubdiv_{smoothCharacters ? kCharacterSubdiv : 0u},
          detailSubdiv_{smoothCharacters ? kDetailSubdiv : 1u} {}

    // Subdivision passes of the held weapons and the single-frame models: one fewer at low model detail.
    [[nodiscard]] unsigned detailSubdiv() const { return detailSubdiv_; }

    struct Loaded {
        std::vector<std::uint32_t> pictures;
        Skin skin;
    };
    // Reads the clips of a model as pictures: every key frame, and after each kSubFrames - 1 cubic spline blends
    // towards the next one. The first `repeating` clips run in a circle, the others stop at their last key frame.
    Loaded load(const char *file, Stance stance, std::span<const Clip> clips, std::size_t repeating,
                unsigned detail = kFineSkin, std::optional<unsigned> meshSubdiv = {}) {
        const unsigned needed =
            std::ranges::max(clips | std::views::transform([](Clip c) { return c.first + c.count; }));
        // An animated character unless the caller says otherwise.
        const Model model =
            loadModel(models_ / file, palette_, stance, detail, needed, -1, meshSubdiv.value_or(characterSubdiv_));
        Loaded loaded{{}, {static_cast<std::uint32_t>(scene_.texels.size()), model.width, model.height}};
        std::map<std::tuple<unsigned, unsigned, unsigned, unsigned, unsigned>, std::uint32_t> generated;
        // The pictures are numbered here in order and filled in afterwards, side by side.
        struct Picture {
            std::uint32_t mesh;
            unsigned f0, from, to, f3, sub;
            bool keyframe;
        };
        std::vector<Picture> pending;
        scene_.texels.insert(scene_.texels.end(), model.texels.begin(), model.texels.end());
        for (std::size_t c = 0; c < clips.size(); ++c) {
            const Clip clip = clips[c];
            if (clip.first + clip.count > model.frames.size())
                throw std::runtime_error(std::string{"assets/models/"} + file +
                                         " has fewer key frames than the game uses");
            const bool loops = c < repeating;
            for (unsigned k = 0; k < clip.count; ++k) {
                const unsigned prev = loops ? (k + clip.count - 1) % clip.count : (k > 0 ? k - 1 : 0);
                const unsigned next = loops ? (k + 1) % clip.count : std::min(k + 1, clip.count - 1);
                const unsigned after = loops ? (next + 1) % clip.count : std::min(next + 1, clip.count - 1);
                const unsigned f0 = clip.first + prev, from = clip.first + k, to = clip.first + next,
                               f3 = clip.first + after;
                const unsigned steps = clips.size() == 1 && clip.count == 1 ? 1u : kSubFrames;
                for (unsigned sub = 0; sub < steps; ++sub) {
                    const bool keyframe = !sub || from == to;
                    const auto key =
                        keyframe ? std::tuple{from, from, from, from, 0u} : std::tuple{f0, from, to, f3, sub};
                    const auto [it, inserted] =
                        generated.try_emplace(key, static_cast<std::uint32_t>(scene_.meshes.size()));
                    if (inserted) {
                        scene_.meshes.emplace_back();
                        pending.push_back({it->second, f0, from, to, f3, sub, keyframe});
                    }
                    loaded.pictures.push_back(it->second);
                }
            }
        }
        parallelFor(pending.size(), [&](std::size_t i) {
            const Picture &p = pending[i];
            scene_.meshes[p.mesh] = p.keyframe
                                        ? model.frames[p.from]
                                        : blendCubic(model.frames[p.f0], model.frames[p.from], model.frames[p.to],
                                                     model.frames[p.f3], float(p.sub) / float(kSubFrames));
        });
        return loaded;
    }
    // A model that does not move within itself.
    Loaded load(const char *file) {
        constexpr Clip still{0, 1};
        return load(file, Stance::Held, {&still, 1}, 0, kCoarseSkin, detailSubdiv_);
    }
    // One instance per picture; placement `slot` shows the one numbered `first` + its index.
    // `mask` says which rays meet it: 1 all of them, 8 all but those from the eye, 16 only those from the eye.
    void show(const Loaded &model, unsigned slot, unsigned first = 0, std::uint32_t mask = 1) {
        for (unsigned picture = 0; picture < model.pictures.size(); ++picture)
            scene_.instances.push_back({.mesh = model.pictures[picture],
                                        .albedo = {kSkinGain, kSkinGain, kSkinGain},
                                        .reflectivity = .04f,
                                        .material = gpu::kPaint,
                                        .mask = mask,
                                        .motion = Motion::Placed,
                                        .firstRoom = 0,
                                        .lastRoom = 0,
                                        .motionIndex = slot,
                                        .frame = first + picture,
                                        .skin = model.skin});
    }
    // Procedural parts: what `build` adds to a Builder around the origin.
    struct Parts {
        std::vector<Instance> instances;
    };
    template <typename Build> Parts make(Build build) {
        Builder builder;
        build(builder);
        Scene part = builder.finish();
        Parts parts{std::move(part.instances)};
        for (Instance &instance : parts.instances) {
            instance.mesh += static_cast<std::uint32_t>(scene_.meshes.size());
            instance.motion = Motion::Placed;
        }
        scene_.meshes.insert(scene_.meshes.end(), std::make_move_iterator(part.meshes.begin()),
                             std::make_move_iterator(part.meshes.end()));
        return parts;
    }
    void show(const Parts &parts, unsigned slot, unsigned frame = 0) {
        for (Instance instance : parts.instances) {
            instance.frame = frame;
            instance.motionIndex = slot;
            scene_.instances.push_back(instance);
        }
    }
    unsigned slot() {
        scene_.placements.emplace_back();
        return static_cast<unsigned>(scene_.placements.size() - 1);
    }
    // The first of `count` new placements that all show `what`.
    template <typename What> unsigned slots(const What &what, std::size_t count) {
        const auto first = static_cast<unsigned>(scene_.placements.size());
        for (std::size_t i = 0; i < count; ++i)
            show(what, slot());
        return first;
    }

  private:
    Scene &scene_;
    std::filesystem::path models_, palette_;
    unsigned characterSubdiv_, detailSubdiv_;
};

// A box of ammunition with a band of `band` and `count` rounds of `round` standing on it.
Cast::Parts ammunition(Cast &cast, Finish body, Finish band, Finish round, int count, float radius) {
    return cast.make([=](Builder &b) {
        b.box(body, {0, .13f, 0}, {.42f, .26f, .3f});
        b.box(band, {0, .13f, 0}, {.43f, .06f, .31f});
        for (int i = 0; i < count; ++i) {
            const float x = (float(i) - float(count - 1) * .5f) * .34f / float(count);
            b.tube(round, {x, .26f, 0}, {x, .36f, 0}, radius, 14);
        }
    });
}

// Fit each land patrol to its finished room, including stairs, upper floors, loose props and other defenders.
void fitPatrols(const Scene &scene) {
    std::array<std::vector<std::size_t>, sector::count> stationed;
    for (std::size_t i = 0; i < spawns.size(); ++i) {
        auto &s = spawns[i];
        if (s.kind == Kind::Rotfish)
            continue;
        const int room = spawnRooms[i];
        const auto &breed = breedOf(s.kind);
        const float radius = breed.halfWidth + .08f;
        const auto clear = [&](Vec3 at) {
            if (!sectors[room].contains(at.x, at.z, -radius))
                return false;
            bool floor = false;
            for (auto id : scene.solids[room]) {
                const auto &box = scene.collision[id];
                if (at.x + radius <= box.lo.x || at.x - radius >= box.hi.x || at.z + radius <= box.lo.z ||
                    at.z - radius >= box.hi.z)
                    continue;
                if (box.lo.y < at.y + breed.height && box.hi.y > at.y + .035f)
                    return false;
                floor |= std::abs(box.hi.y - at.y) < .035f && at.x >= box.lo.x && at.x <= box.hi.x &&
                         at.z >= box.lo.z && at.z <= box.hi.z;
            }
            if (!floor)
                return false;
            for (auto prior : stationed[room]) {
                const auto delta = at - spawns[prior].post;
                if (std::abs(delta.y) < 1.9f &&
                    std::hypot(delta.x, delta.z) < radius + breedOf(spawns[prior].kind).halfWidth + .28f)
                    return false;
            }
            for (const auto &prop : scene.props)
                if (std::abs(at.y - prop.base.y) < 1.6f && std::abs(at.x - prop.base.x) < radius + prop.half &&
                    std::abs(at.z - prop.base.z) < radius + prop.half)
                    return false;
            for (const auto &m : scene.machines)
                if (m.kind == Scene::Machine::Kind::SpikeRotor && m.room == room && std::abs(m.hub.y - at.y) < 1.7f &&
                    std::hypot(m.hub.x - at.x, m.hub.z - at.z) < 2.8f + radius)
                    return false;
            return true;
        };
        bool fits = clear(s.post);
        const Vec3 patrol = s.beat - s.post;
        for (const float height : {s.post.y, floorY}) {
            if (fits)
                break;
            for (int ring = 0; ring <= 18 && !fits; ++ring)
                for (int spoke = 0; spoke < 16 && !fits; ++spoke) {
                    const float angle = (spoke + (i % 7) * .13f) * tau / 16;
                    const Vec3 candidate{s.post.x + ring * std::cos(angle), height, s.post.z + ring * std::sin(angle)};
                    if (clear(candidate)) {
                        s.post = candidate;
                        fits = true;
                    }
                }
        }
        if (!fits)
            throw std::logic_error("No clear patrol position in " + std::string(sectors[room].name));
        s.beat = s.post + patrol;
        if (!clear(s.beat) || !clear((s.post + s.beat) * .5f))
            s.beat = s.post;
        stationed[room].push_back(i);
    }
}

void cast(Scene &scene, const std::filesystem::path &assets, bool smoothCharacters,
          const std::function<void(float)> &progress) {
    Cast cast{scene, assets, smoothCharacters};
    // Animated character and weapon models dominate loading time.
    constexpr float animated = float(breeds.size() + guns.size());
    float loaded = 0;

    // ---- Enemies: a placement and a collision box each ----
    scene.firstMovingBox = scene.collision.size();
    scene.slots.enemies = static_cast<unsigned>(scene.placements.size());
    if (scene.arenaLevel >= 0) {
        auto body = cast.load("player.mdl", Stance::Standing, kBodyClips, kBodyClips.size());
        constexpr std::array colours{208, 96, 176, 192, 144};
        static_assert(colours.size() == Deathmatch::botCount);
        std::array<Skin, Deathmatch::participants> uniforms{body.skin};
        int id = 0;
        for (int colour : colours) {
            const auto skin = loadModel(assets / "models/player.mdl", assets / "palette.lmp", Stance::Standing,
                                        kFineSkin, 1, colour, 0);
            body.skin = {static_cast<unsigned>(scene.texels.size()), skin.width, skin.height};
            scene.texels.insert(scene.texels.end(), skin.texels.begin(), skin.texels.end());
            uniforms[++id] = body.skin;
            cast.show(body, cast.slot());
            for (std::size_t r = 0; r < sectors.size(); ++r)
                if (sectors[r].level == scene.arenaLevel)
                    scene.solids[r].push_back(scene.collision.size());
            scene.collision.push_back({{0, -100, 0}, {0, -100, 0}});
        }
        auto corpse = cast.load("player.mdl", Stance::Standing, {&Deathmatch::deathClip, 1}, 0, kCoarseSkin);
        const Mesh rest = scene.meshes[corpse.pictures.back()];
        for (unsigned frame = 1; frame <= Deathmatch::crumbleFrames; ++frame) {
            corpse.pictures.push_back(static_cast<unsigned>(scene.meshes.size()));
            scene.meshes.push_back(crumble(rest, float(frame) / Deathmatch::crumbleFrames));
        }
        scene.slots.corpses = static_cast<unsigned>(scene.placements.size());
        for (Skin uniform : uniforms) {
            corpse.skin = uniform;
            for (int n = 0; n < Deathmatch::bodiesPerFighter; ++n)
                cast.show(corpse, cast.slot());
        }
    } else {
        std::array<Cast::Loaded, breeds.size()> bodies;
        std::ranges::transform(breeds, bodies.begin(), [&](const Breed &breed) {
            progress(loaded++ / animated);
            return cast.load(breed.model, Stance::Standing, breed.clips, static_cast<std::size_t>(Act::Run) + 1);
        });
        for (auto mesh : bodies[static_cast<std::size_t>(Kind::Rotfish)].pictures) {
            const auto &vertices = scene.meshes[mesh].vertices;
            Box b{vertices.front().position, vertices.front().position};
            for (auto &vertex : vertices) {
                const auto v = vertex.position;
                b.lo = {std::min(b.lo.x, v.x), std::min(b.lo.y, v.y), std::min(b.lo.z, v.z)};
                b.hi = {std::max(b.hi.x, v.x), std::max(b.hi.y, v.y), std::max(b.hi.z, v.z)};
            }
            scene.fishFrames.push_back(b);
        }
        for (const Spawn &spawn : spawns) {
            cast.show(bodies[static_cast<std::size_t>(spawn.kind)], cast.slot());
            const int level = sectors[sectorAt(spawn.post)].level;
            for (std::size_t r = 0; r < sectors.size(); ++r)
                if (sectors[r].level == level)
                    scene.solids[r].push_back(scene.collision.size());
            scene.collision.push_back({spawn.post, spawn.post});
        }
    }

    // ---- Items ----
    const Cast::Parts health = cast.make([](Builder &b) {
        b.box(Panel, {0, .16f, 0}, {.5f, .32f, .36f});
        for (const Vec3 size : {Vec3{.3f, .09f, .01f}, Vec3{.09f, .3f, .01f}})
            for (const float z : {-.185f, .185f})
                b.box(Crimson, {0, .16f, z}, size);
        b.box(Crimson, {0, .325f, 0}, {.3f, .01f, .09f});
        b.box(Crimson, {0, .325f, 0}, {.09f, .01f, .3f});
    });
    const Cast::Parts shells = ammunition(cast, Olive, Stripe, Crimson, 4, .035f);
    const Cast::Parts nails = ammunition(cast, Gunmetal, Jade, Pearl, 5, .012f);
    const Cast::Parts rockets = ammunition(cast, Olive, Crimson, Silver, 3, .05f);
    const Cast::Parts cells = ammunition(cast, Gunmetal, Arc, Arc, 2, .06f);
    const Cast::Parts keycard = cast.make([](Builder &b) {
        b.box(Jade, {0, .5f, 0}, {.34f, .22f, .02f});
        b.box(Black, {0, .44f, 0}, {.35f, .04f, .025f});
    });
    const auto shotgun = cast.load("g_shot1.mdl");
    const auto ward = cast.load("invulner.mdl");
    const Cast::Loaded armour = cast.load("armor.mdl"), superShotgun = cast.load("g_shot.mdl"),
                       nailgun = cast.load("g_nail.mdl"), superNailgun = cast.load("g_nail2.mdl"),
                       grenades = cast.load("g_rock.mdl"), launcher = cast.load("g_rock2.mdl"),
                       thunderbolt = cast.load("g_light.mdl"), silverKey = cast.load("m_s_key.mdl"),
                       goldKey = cast.load("m_g_key.mdl");
    scene.slots.items = static_cast<unsigned>(scene.placements.size());
    for (const Pickup &pickup : pickups) {
        const unsigned slot = cast.slot();
        switch (pickup.item) {
        case Item::Health:
            cast.show(health, slot);
            break;
        case Item::Shells:
            cast.show(shells, slot);
            break;
        case Item::Nails:
            cast.show(nails, slot);
            break;
        case Item::Rockets:
            cast.show(rockets, slot);
            break;
        case Item::Cells:
            cast.show(cells, slot);
            break;
        case Item::SuperNailgun:
            cast.show(superNailgun, slot);
            break;
        case Item::GrenadeLauncher:
            cast.show(grenades, slot);
            break;
        case Item::Thunderbolt:
            cast.show(thunderbolt, slot);
            break;
        case Item::Ward:
            cast.show(ward, slot);
            break;
        case Item::Armour:
            cast.show(armour, slot);
            break;
        case Item::Shotgun:
            cast.show(shotgun, slot);
            break;
        case Item::SuperShotgun:
            cast.show(superShotgun, slot);
            break;
        case Item::Nailgun:
            cast.show(nailgun, slot);
            break;
        case Item::RocketLauncher:
            cast.show(launcher, slot);
            break;
        case Item::Keycard:
            // A card where there are machines to read it, a silver key in the foundry, a gold one in the
            // temple and in the inferno.
            if (const int level = sectors[static_cast<std::size_t>(sectorAt(pickup.at))].level;
                level == 0 || level == 3 || level == 4)
                cast.show(keycard, slot);
            else
                cast.show(level == 1 ? silverKey : goldKey, slot);
            break;
        case Item::Count:
            break;
        }
    }

    // ---- The backpacks that fallen enemies leave ----
    const Cast::Loaded pack = cast.load("backpack.mdl");
    scene.slots.packs = static_cast<unsigned>(scene.placements.size());
    for (unsigned i = 0; i < kPacks; ++i)
        cast.show(pack, cast.slot());

    // ---- The weapons in the player's hands share one placement; their shot runs back into the rest ----
    scene.slots.weapon = cast.slot();
    for (std::size_t i = 0; i < guns.size(); ++i) {
        progress(loaded++ / animated);
        const Clip shot{0, guns[i].frames};
        cast.show(cast.load(guns[i].model, Stance::Held, {&shot, 1}, 1, kWeaponSkin, cast.detailSubdiv()), scene.slots.weapon,
                  static_cast<unsigned>(i) * kGunPictures, 16);
    }

    // ---- The player himself, for mirrors ----
    scene.slots.body = cast.slot();
    cast.show(cast.load("player.mdl", Stance::Standing, kBodyClips, kBodyClips.size()), scene.slots.body, 0, 8 | 32);

    // ---- Enemy fire: picture 0 is a glowing bolt along +X, picture 1 a grenade ----
    const Cast::Parts rod = cast.make([](Builder &b) { b.tube(Amber, {-.35f, 0, 0}, {.35f, 0, 0}, .035f, 14); });
    const Cast::Loaded grenade = cast.load("grenade.mdl"), pod = cast.load("v_spike.mdl"),
                       gib = cast.load("zom_gib.mdl");
    scene.slots.bolts = static_cast<unsigned>(scene.placements.size());
    for (unsigned i = 0; i < kBolts; ++i) {
        const unsigned slot = cast.slot();
        cast.show(rod, slot);
        cast.show(grenade, slot, 1);
        cast.show(pod, slot, 2);
        cast.show(gib, slot, 3);
    }

    // ---- Scorch marks: a dark disc facing +X ----
    scene.slots.marks = cast.slots(cast.make([](Builder &b) {
        b.tube(Black, {-.004f, 0, 0}, {0, 0, 0}, .07f, 10);
        b.tube(Black, {-.003f, 0, 0}, {.002f, 0, 0}, .03f, 8);
    }),
                                   kMarks);

    // Three small lobes share one mesh, so each decal costs a single instance.
    scene.slots.stains = cast.slots(cast.make([](Builder &b) {
        b.tube(Blood, {-.002f, 0, 0}, {0, 0, 0}, .12f, 9);
        b.tube(Blood, {-.002f, .105f, .04f}, {0, .105f, .04f}, .065f, 7);
        b.tube(Blood, {-.002f, -.11f, -.095f}, {0, -.11f, -.095f}, .028f, 6);
    }),
                                    kStains);
    scene.slots.drops = cast.slots(cast.make([](Builder &b) { ball(b, Blood, {}, .035f); }), kDrops);

    // ---- Loose props: a crate is a cube of one metre that its placement stretches to size ----
    const Cast::Parts fuel = cast.make([](Builder &b) { barrelParts(b, {}, Crimson); }),
                      drum = cast.make([](Builder &b) { barrelParts(b, {}, Olive); }),
                      box = cast.make([](Builder &b) { crate(b, {}, {1, 1, 1}, Olive); });
    scene.slots.props = static_cast<unsigned>(scene.placements.size());
    for (const Prop &prop : scene.props) {
        const auto slot = cast.slot();
        // Keep placement IDs stable when restoring old checkpoints with removed decorations.
        if (!prop.retiredMineral())
            cast.show(prop.kind == Prop::Kind::Fuel ? fuel : prop.kind == Prop::Kind::Drum ? drum : box, slot);
    }

    // ---- The player's rockets (picture 0) and grenades (picture 1) ----
    const Cast::Loaded missile = cast.load("missile.mdl");
    scene.slots.rockets = static_cast<unsigned>(scene.placements.size());
    for (unsigned i = 0; i < kRockets; ++i) {
        const unsigned slot = cast.slot();
        cast.show(missile, slot);
        cast.show(grenade, slot, 1);
    }

    // ---- Explosions: balls of fire one metre across, one picture for each stage from white heat to thin
    // smoke (the shader reads the stage from the gloss); sparks along +X; bits of wreckage ----
    const Cast::Parts puff = cast.make([](Builder &b) { ball(b, Blaze, {}, .5f); });
    scene.slots.puffs = static_cast<unsigned>(scene.placements.size());
    for (unsigned i = 0; i < kPuffs; ++i) {
        const unsigned slot = cast.slot();
        for (unsigned stage = 0; stage < kPuffAges; ++stage) {
            Instance instance = puff.instances.front();
            instance.motionIndex = slot;
            instance.frame = stage;
            instance.reflectivity = float(stage) / float(kPuffAges - 1);
            scene.instances.push_back(instance);
        }
    }
    scene.slots.sparks =
        cast.slots(cast.make([](Builder &b) { b.tube(Amber, {-.5f, 0, 0}, {.5f, 0, 0}, .012f, 5); }), kSparks);
    scene.slots.debris = cast.slots(cast.make([](Builder &b) {
        b.box(Black, {}, {.16f, .1f, .12f});
        b.box(Gunmetal, {.05f, .03f, 0}, {.1f, .1f, .16f});
    }),
                                    kDebris);

    for (unsigned frame = 1; frame <= 2; ++frame) {
        auto shard = cast.make([&](Builder &b) {
            const auto f = frame == 1 ? Ice : Gold;
            const Vec3 a{-.08f, 0, -.05f}, c{.09f, 0, -.03f}, d{0, .02f, .06f}, tip{.04f, .22f, 0};
            b.triangle(f, a, tip, c);
            b.triangle(f, c, tip, d);
            b.triangle(f, d, tip, a);
            b.triangle(f, a, c, d);
        });
        for (unsigned n = 0; n < kDebris; ++n)
            cast.show(shard, scene.slots.debris + n, frame);
    }
    // ---- The arc of the thunderbolt: one metre along +X, stretched to its length ----
    scene.slots.beam = cast.slot();
    cast.show(cast.make([](Builder &b) {
        b.tube(Arc, {}, {1, 0, 0}, .022f, 6);
        b.tube(Ivory, {}, {1, 0, 0}, .008f, 5);
    }),
              scene.slots.beam);
}

} // namespace

StepSurface Scene::footSurface(Vec3 feet) const {
    const int room = sectorAt(feet);
    const bool wet =
        (std::abs(feet.x) < gpu::kPoolHalfX && std::abs(feet.z) < gpu::kPoolHalfZ && feet.y < gpu::kWaterY) ||
        std::ranges::any_of(pools, [&](const PoolSurface &p) {
            return p.room == room && std::abs(feet.x - p.center.x) < p.w && std::abs(feet.z - p.center.z) < p.d &&
                   feet.y < p.center.y;
        });
    if (wet)
        return StepSurface::Water;
    float closest = .19f;
    auto surface = StepSurface::Air;
    for (auto i : solids[room]) {
        const auto &box = collision[i];
        const float gap = std::abs(feet.y - box.hi.y);
        if (gap >= closest || feet.x < box.lo.x - .06f || feet.x > box.hi.x + .06f || feet.z < box.lo.z - .06f ||
            feet.z > box.hi.z + .06f)
            continue;
        closest = gap;
        surface = std::ranges::binary_search(metalDecks, i) ? StepSurface::Metal : StepSurface::Concrete;
    }
    return surface;
}

Scene buildBase(const std::filesystem::path &assets, const std::function<void(float)> &progress, int arenaLevel,
                bool smoothCharacters) {
    const auto report = [&](float done) {
        if (progress)
            progress(done);
    };
    report(0);
    if (currentLayout >= LayoutVersion::Strongholds)
        spawns = plannedPatrols;
    Builder base;
    base.scene.arenaLevel = arenaLevel;
    if (arenaLevel == 6) {
        auto &rooms = base.scene.arenaRooms;
        rooms.reset();
        std::vector<int> queue{sector::spillway};
        rooms.set(queue.front());
        for (std::size_t i = 0; i < queue.size() && queue.size() < 8; ++i)
            for (auto link : roomDoors[queue[i]]) {
                const auto &door = doors[link];
                const int next = door.a == queue[i] ? door.b : door.a;
                if (!rooms[next] && queue.size() < 8) {
                    rooms.set(next);
                    queue.push_back(next);
                }
            }
    }
    if (currentLayout != LayoutVersion::Wings)
        buildWholeCampaign(base);
    else {
        buildIntake(base);
        buildLoadingBay(base);
        buildReactor(base);
        buildCommandDeck(base);
        buildArmory(base);
        buildHangar(base);
        buildBarracks(base);
        buildGenerator(base);
        buildDepot(base);
        buildLaboratory(base);
        buildPumps(base);
        buildGateway(base);
        buildFoundry(base);
        buildTemple(base);
        buildGlacier(base);
        buildOrbital(base);
        buildInferno(base);
        buildBaseWing(base);
        buildFoundryWing(base);
        buildTempleWing(base);
        buildGlacierWing(base);
        buildOrbitalWing(base);
        buildInfernoWing(base);
        buildReservoirWing(base);
        buildArchiveWing(base);
        buildCitadelWing(base);
        buildGeneratedRooms(base);
    }
    for (int i = 0; i < static_cast<int>(doors.size()); ++i)
    {
        portal(base, i);
        const auto &d = doors[i];
        if (base.scene.arenaRooms[d.a] != base.scene.arenaRooms[d.b]) {
            const Vec3 at{d.x, floorY, d.z};
            const Vec3 half = d.alongX ? Vec3{3,0,.24f} : Vec3{.24f,0,3};
            base.block(at-half, at+half+Vec3{0,doorHeight,0});
        }
    }
    Scene scene = base.finish();
    // Reserve room on both sides of each panel for a player approaching the door sensor.
    for (auto &prop : scene.props) {
        const int room = sectorAt(prop.base);
        const auto obstructsDoor = [&](Vec3 p) {
            return std::ranges::any_of(
                doors, [&](const Door &d) { return (d.a == room || d.b == room) && d.distance(p) < 3.2f + prop.half; });
        };
        const bool blocks = obstructsDoor(prop.base);
        const auto clear = [&](Vec3 p) {
            if (!sectors[room].contains(p.x, p.z, -(prop.half + .5f)) || obstructsDoor(p))
                return false;
            for (const auto &box : scene.collision)
                if (box.hi.y > p.y + .15f && box.lo.y < p.y + prop.height && p.x + prop.half > box.lo.x &&
                    p.x - prop.half < box.hi.x && p.z + prop.half > box.lo.z && p.z - prop.half < box.hi.z)
                    return false;
            return true;
        };
        if (!blocks) {
            if (room < sector::authoredCount && prop.kind <= Prop::Kind::Crate) {
                const unsigned index = static_cast<unsigned>(&prop - scene.props.data());
                // Only rearrange floor props that have a clear, supported footprint at the new location.
                const float a = tau * float((campaignSeed ^ (index * 2654435761u)) % 97) / 97.f;
                const auto p = prop.base + Vec3{1.7f * std::cos(a), 0, 1.7f * std::sin(a)};
                const bool supported = std::ranges::any_of(scene.solids[room], [&](std::size_t id) {
                    const auto &floor = scene.collision[id];
                    return std::abs(floor.hi.y - p.y) < .06f && p.x - prop.half >= floor.lo.x &&
                           p.x + prop.half <= floor.hi.x && p.z - prop.half >= floor.lo.z &&
                           p.z + prop.half <= floor.hi.z;
                });
                if (supported && clear(p) && std::ranges::none_of(scene.props, [&](const Prop &other) {
                        return &other != &prop && length(p - other.base) < prop.half + other.half + .25f;
                    }))
                    prop.base = p;
            }
            continue;
        }
        bool moved = false;
        for (float radius = 1; radius <= 16 && !moved; radius += 1)
            for (int i = 0; i < 16 && !moved; ++i) {
                const auto p = prop.base + Vec3{radius * std::cos(i * tau / 16), 0, radius * std::sin(i * tau / 16)};
                if (clear(p)) {
                    prop.base = p;
                    moved = true;
                }
            }
    }
    // Fit supply drops to solid ground and keep them clear of furniture, door sensors and pits.
    for (std::size_t i = currentLayout != LayoutVersion::Wings ? 0 : authoredPickups.size(); i < pickups.size();
         ++i) {
        auto &p = pickups[i].at;
        if (p.y > floorY + .1f)
            continue;
        const int room = pickupRooms[i];
        const auto clear = [&](Vec3 at) {
            if (!sectors[room].contains(at.x, at.z, -1.2f))
                return false;
            for (const auto &door : doors)
                if ((door.a == room || door.b == room) && door.distance(at) < 2.5f)
                    return false;
            if (currentLayout >= LayoutVersion::Branched) {
                for (std::size_t j = 0; j < i; ++j)
                    if (pickupRooms[j] == room && length(pickups[j].at - at) < 3.f)
                        return false;
            }
            bool floor = false;
            for (auto id : scene.solids[room]) {
                const auto &b = scene.collision[id];
                if (at.x + .42f <= b.lo.x || at.x - .42f >= b.hi.x || at.z + .42f <= b.lo.z || at.z - .42f >= b.hi.z)
                    continue;
                if (b.lo.y < at.y + 1.6f && b.hi.y > at.y + .16f)
                    return false;
                floor |= std::abs(b.hi.y - at.y) < .12f && at.x >= b.lo.x && at.x <= b.hi.x && at.z >= b.lo.z &&
                         at.z <= b.hi.z;
            }
            return floor && std::ranges::none_of(scene.props, [&](const Prop &prop) {
                       return length(prop.base - at) < prop.half + .7f;
                   });
        };
        bool fits = clear(p);
        for (float radius = 1; radius < 34 && !fits; radius += 1.f)
            for (int j = 0; j < 16 && !fits; ++j) {
                auto at = p + Vec3{radius * std::cos(j * tau / 16), 0, radius * std::sin(j * tau / 16)};
                if (clear(at)) {
                    p = at;
                    fits = true;
                }
            }
    }
    scene.arenaLevel = arenaLevel;
    if (arenaLevel >= 0) {
        std::vector<std::size_t> spots;
        for (std::size_t i = 0; i < pickups.size(); ++i)
            if (scene.arenaRooms[pickupRooms[i]] && sectors[pickupRooms[i]].level == arenaLevel)
                spots.push_back(i);
        std::mt19937 rng(campaignSeed);
        std::shuffle(spots.begin(), spots.end(), rng);
        constexpr std::array stock{Item::SuperShotgun, Item::Health, Item::Nailgun, Item::Armour, Item::RocketLauncher,
            Item::Shells, Item::SuperNailgun, Item::Health, Item::GrenadeLauncher, Item::Nails, Item::Thunderbolt,
            Item::Rockets, Item::Health, Item::Cells, Item::Shotgun, Item::Shells};
        for (std::size_t i = 0; i < spots.size(); ++i)
            pickups[spots[i]].item = stock[i % stock.size()];
    }
    if (scene.pump.room >= 0) {
        // Reuse supply slots so saves and item counters keep their indexing.
        const auto place = [&](std::size_t i, Vec3 point) {
            pickups[i].at = point;
            pickupRooms[i] = sectorAt(point);
        };
        bool cache = false, annex = false, bridge = false;
        for (std::size_t i = 0; i < pickups.size(); ++i) {
            if (sectors[pickupRooms[i]].level != 6 || !scene.arenaRooms[pickupRooms[i]])
                continue;
            const auto item = pickups[i].item;
            if (!cache && item == (arenaLevel == 6 ? Item::RocketLauncher : Item::Shells)) {
                place(i, scene.pump.lowerCache);
                cache = true;
            } else if (arenaLevel == 6 && !bridge && item == Item::Nails) {
                place(i, scene.pump.overlook);
                bridge = true;
            } else if (!annex && item == Item::Health) {
                place(i,
                      arenaLevel == 6 ? kArrivals[6].feet + Vec3{0, 0, -3} : scene.pump.lowerCache + Vec3{0, 0, 1.2f});
                annex = true;
            }
        }
    }
    addWallPanels(scene, assets);
    if (currentLayout >= LayoutVersion::Strongholds)
        fitPatrols(scene);
    // Most of the time goes into the models: their skins are refined and their frames blended.
    cast(scene, assets, smoothCharacters, [&](float done) { report(.06f + .84f * done); });
    report(.9f);
    scene.navigation = std::make_shared<const Navigation>(scene);
    report(1);
    return scene;
}

void Scene::disturb(Vec3 point, float strength) {
    ripples[rippleHead++ % ripples.size()] = {point.x, point.z, rippleClock, strength};
}

void Scene::place(unsigned slot, const Placement &placement) {
    if (placements[slot] == placement)
        return;
    placements[slot] = placement;
    ++revision;
}

void Placement::stand(Vec3 at, float yaw) {
    const float c = std::cos(yaw), s = std::sin(yaw);
    origin = at;
    x = {c, 0, s};
    y = {0, 1, 0};
    z = {-s, 0, c};
}

void Placement::aim(Vec3 at, Vec3 direction) {
    origin = at;
    x = normalize(direction);
    z = normalize(cross(x, std::abs(x.y) > .95f ? Vec3{1, 0, 0} : Vec3{0, 1, 0}));
    y = cross(z, x);
}

float Box::enteredBy(Vec3 origin, Vec3 direction, float limit) const {
    float enter = 0, leave = limit;
    const auto slab = [&](float o, float d, float a, float b) {
        if (std::abs(d) < 1e-6f)
            return o >= a && o <= b;
        const float t1 = (a - o) / d, t2 = (b - o) / d;
        enter = std::max(enter, std::min(t1, t2));
        leave = std::min(leave, std::max(t1, t2));
        return enter < leave;
    };
    return slab(origin.x, direction.x, lo.x, hi.x) && slab(origin.y, direction.y, lo.y, hi.y) &&
                   slab(origin.z, direction.z, lo.z, hi.z)
               ? enter
               : limit;
}

namespace {
// Short particle flights, footsteps and nearby sight lines stay inside one convex sector.
template <class Visit> void rayObstacles(const Scene &scene, Vec3 origin, Vec3 direction, float reach, Visit visit) {
    const int room = sectorAt(origin);
    const Vec3 end = origin + direction * reach;
    if (sectors[room].contains(origin.x, origin.z) && sectors[room].contains(end.x, end.z)) {
        for (const auto i : scene.solids[room])
            if (i < scene.firstMovingBox)
                visit(i);
    } else {
        for (std::size_t i = 0; i < scene.firstMovingBox; ++i)
            visit(i);
    }
}
} // namespace
float Scene::castRay(Vec3 origin, Vec3 direction, float limit) const {
    rayObstacles(*this, origin, direction, limit,
                 [&](std::size_t i) { limit = collision[i].enteredBy(origin, direction, limit); });
    return limit;
}

Scene::Hit Scene::strike(Vec3 origin, Vec3 direction, float limit) const {
    Hit hit{limit, {}, 0};
    const Box *struck = nullptr;
    rayObstacles(*this, origin, direction, limit, [&](std::size_t i) {
        if (const float distance = collision[i].enteredBy(origin, direction, hit.distance); distance < hit.distance) {
            hit.distance = distance;
            hit.box = i;
            struck = &collision[i];
        }
    });
    if (!struck)
        return hit;
    // The face that was hit is the one the point of impact lies on.
    const Vec3 p = origin + direction * hit.distance;
    const std::array<float, 6> gaps{p.x - struck->lo.x, struck->hi.x - p.x, p.y - struck->lo.y,
                                    struck->hi.y - p.y, p.z - struck->lo.z, struck->hi.z - p.z};
    constexpr std::array<Vec3, 6> normals{{{-1, 0, 0}, {1, 0, 0}, {0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}}};
    hit.normal = normals[static_cast<std::size_t>(
        std::ranges::min_element(gaps, {}, [](float g) { return std::abs(g); }) - gaps.begin())];
    return hit;
}
