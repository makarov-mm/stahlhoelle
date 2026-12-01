#include "Scene.h"

#include "Builder.h"
#include "Garrison.h"
#include "Items.h"
#include "Model.h"
#include "Navigation.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <span>
#include <stdexcept>
#include <string>

namespace {

constexpr float kSkinGain = 1.5f; // Quake skins are painted dark

// The mesh a fraction `t` of the way from key frame `a` to key frame `b` of the same model.
Mesh blend(const Mesh &a, const Mesh &b, float t) {
    Mesh mesh = a;
    for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
        Vertex &v = mesh.vertices[i];
        const Vertex &to = b.vertices[i];
        v.position = v.position + (to.position - v.position) * t;
        v.normal = normalize(v.normal + (to.normal - v.normal) * t);
    }
    return mesh;
}

// Adds the meshes and instances of everything that moves, one placement each: enemies, items, the player's
// weapons, projectiles, scorch marks, fuel barrels and explosions.
class Cast {
  public:
    Cast(Scene &scene, const std::filesystem::path &assets)
        : scene_{scene}, models_{assets / "models"}, palette_{assets / "palette.lmp"} {}

    struct Loaded {
        std::uint32_t firstMesh;
        unsigned pictures;
        Skin skin;
    };
    // Reads the clips of a model as pictures: every key frame, and after each kSubFrames - 1 blends towards
    // the next one. The first `repeating` clips run in a circle, the others stop at their last key frame.
    Loaded load(const char *file, Stance stance, std::span<const Clip> clips, std::size_t repeating) {
        const Model model = loadModel(models_ / file, palette_, stance);
        const Loaded loaded{static_cast<std::uint32_t>(scene_.meshes.size()),
                            0,
                            {static_cast<std::uint32_t>(scene_.texels.size()), model.width, model.height}};
        scene_.texels.insert(scene_.texels.end(), model.texels.begin(), model.texels.end());
        for (std::size_t c = 0; c < clips.size(); ++c) {
            const Clip clip = clips[c];
            if (clip.first + clip.count > model.frames.size())
                throw std::runtime_error(std::string{"assets/models/"} + file +
                                         " has fewer key frames than the game uses");
            for (unsigned k = 0; k < clip.count; ++k) {
                const unsigned next = c < repeating ? (k + 1) % clip.count : std::min(k + 1, clip.count - 1);
                for (unsigned sub = 0; sub < kSubFrames; ++sub)
                    scene_.meshes.push_back(blend(model.frames[clip.first + k], model.frames[clip.first + next],
                                                  float(sub) / float(kSubFrames)));
            }
        }
        return {loaded.firstMesh, static_cast<unsigned>(scene_.meshes.size() - loaded.firstMesh), loaded.skin};
    }
    // A model that does not move within itself.
    Loaded load(const char *file) {
        constexpr Clip still{0, 1};
        Loaded loaded = load(file, Stance::Held, {&still, 1}, 0);
        scene_.meshes.resize(loaded.firstMesh + 1);
        loaded.pictures = 1;
        return loaded;
    }
    // One instance per picture; placement `slot` shows the one numbered `first` + its index.
    void show(const Loaded &model, unsigned slot, unsigned first = 0) {
        for (unsigned picture = 0; picture < model.pictures; ++picture)
            scene_.instances.push_back({.mesh = model.firstMesh + picture,
                                        .albedo = {kSkinGain, kSkinGain, kSkinGain},
                                        .reflectivity = .04f,
                                        .material = gpu::kPaint,
                                        .mask = 1,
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
    void show(const Parts &parts, unsigned slot) {
        for (Instance instance : parts.instances) {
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
};

// A box of ammunition with a band of `band` and `count` rounds of `round` standing on it.
Cast::Parts ammunition(Cast &cast, Finish body, Finish band, Finish round, int count, float radius) {
    return cast.make([=](Builder &b) {
        b.box(body, {0, .13f, 0}, {.42f, .26f, .3f});
        b.box(band, {0, .13f, 0}, {.43f, .06f, .31f});
        for (int i = 0; i < count; ++i) {
            const float x = (float(i) - float(count - 1) * .5f) * .34f / float(count);
            b.tube(round, {x, .26f, 0}, {x, .36f, 0}, radius, 8);
        }
    });
}

void cast(Scene &scene, const std::filesystem::path &assets) {
    Cast cast{scene, assets};

    // ---- Enemies: a placement and a collision box each ----
    std::array<Cast::Loaded, breeds.size()> bodies;
    std::ranges::transform(breeds, bodies.begin(), [&](const Breed &breed) {
        return cast.load(breed.model, Stance::Standing, breed.clips, static_cast<std::size_t>(Act::Run) + 1);
    });
    scene.slots.enemies = static_cast<unsigned>(scene.placements.size());
    scene.firstMovingBox = scene.collision.size();
    for (const Spawn &spawn : spawns) {
        cast.show(bodies[static_cast<std::size_t>(spawn.kind)], cast.slot());
        for (auto &solids : scene.solids)
            solids.push_back(scene.collision.size());
        scene.collision.push_back({spawn.post, spawn.post});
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
    const Cast::Parts keycard = cast.make([](Builder &b) {
        b.box(Jade, {0, .5f, 0}, {.34f, .22f, .02f});
        b.box(Black, {0, .44f, 0}, {.35f, .04f, .025f});
    });
    const Cast::Loaded armour = cast.load("armor.mdl"), superShotgun = cast.load("g_shot.mdl"),
                       nailgun = cast.load("g_nail.mdl"), launcher = cast.load("g_rock.mdl");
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
        case Item::Armour:
            cast.show(armour, slot);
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
            cast.show(keycard, slot);
            break;
        case Item::Count:
            break;
        }
    }

    // ---- The weapons in the player's hands share one placement; their shot runs back into the rest ----
    scene.slots.weapon = cast.slot();
    for (std::size_t i = 0; i < guns.size(); ++i) {
        const Clip shot{0, guns[i].frames};
        cast.show(cast.load(guns[i].model, Stance::Held, {&shot, 1}, 1), scene.slots.weapon,
                  static_cast<unsigned>(i) * kGunPictures);
    }

    // ---- Enemy fire: picture 0 is a glowing bolt along +X, picture 1 a grenade ----
    const Cast::Parts rod = cast.make([](Builder &b) { b.tube(Amber, {-.35f, 0, 0}, {.35f, 0, 0}, .035f, 8); });
    const Cast::Loaded grenade = cast.load("grenade.mdl");
    scene.slots.bolts = static_cast<unsigned>(scene.placements.size());
    for (unsigned i = 0; i < kBolts; ++i) {
        const unsigned slot = cast.slot();
        cast.show(rod, slot);
        cast.show(grenade, slot, 1);
    }

    // ---- Scorch marks: a dark disc facing +X ----
    scene.slots.marks = cast.slots(cast.make([](Builder &b) {
        b.tube(Black, {-.004f, 0, 0}, {0, 0, 0}, .07f, 10);
        b.tube(Black, {-.003f, 0, 0}, {.002f, 0, 0}, .03f, 8);
    }),
                                   kMarks);

    // ---- Fuel barrels, the player's rockets, and the fireball of an explosion: a ball one metre across ----
    scene.slots.barrels = cast.slots(cast.make([](Builder &b) { barrelParts(b, {}, Crimson); }), scene.barrels.size());
    scene.slots.rockets = cast.slots(cast.load("missile.mdl"), kRockets);
    scene.slots.blasts = cast.slots(cast.make([](Builder &b) { ball(b, Amber, {}, .5f); }), kBlasts);
}

} // namespace

Scene buildBase(const std::filesystem::path &assets) {
    Builder base;
    buildIntake(base);
    buildLoadingBay(base);
    buildReactor(base);
    buildCommandDeck(base);
    buildArmory(base);
    buildHangar(base);
    buildBarracks(base);
    buildGenerator(base);
    buildDepot(base);
    for (int i = 0; i < static_cast<int>(doors.size()); ++i)
        portal(base, i);
    Scene scene = base.finish();
    cast(scene, assets);
    scene.navigation = std::make_shared<const Navigation>(scene);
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

float Scene::castRay(Vec3 origin, Vec3 direction, float limit) const {
    for (std::size_t i = 0; i < firstMovingBox; ++i)
        limit = collision[i].enteredBy(origin, direction, limit);
    return limit;
}

Scene::Hit Scene::strike(Vec3 origin, Vec3 direction, float limit) const {
    Hit hit{limit, {}, 0};
    const Box *struck = nullptr;
    for (std::size_t i = 0; i < firstMovingBox; ++i)
        if (const float distance = collision[i].enteredBy(origin, direction, hit.distance); distance < hit.distance) {
            hit.distance = distance;
            hit.box = i;
            struck = &collision[i];
        }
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
