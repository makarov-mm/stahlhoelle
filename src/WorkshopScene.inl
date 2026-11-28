// Geometry for the service galleries and practical mechanics. Builder is local to Scene.cpp.
void verticalRing(Builder &b, Finish finish, Vec3 c, float r, float width, int n = 32) {
    for (int j = 0; j < n; ++j) {
        float a = tau * j / n, e = tau * (j + 1) / n;
        Vec3 u{std::cos(a), std::sin(a), 0}, v{std::cos(e), std::sin(e), 0};
        b.quad(finish, c + u * (r - width), c + u * r, c + v * r, c + v * (r - width));
    }
}
void blower(Builder &b, int room, Vec3 c, float radius) {
    b.box(Gunmetal, c + Vec3{0, 0, .19f}, {radius * 2.48f, radius * 2.48f, .40f});
    b.tube(Black, c + Vec3{0, 0, -.04f}, c + Vec3{0, 0, .12f}, radius * 1.07f, 40);
    verticalRing(b, Copper, c + Vec3{0, 0, -.14f}, radius * 1.12f, radius * .11f);
    b.group(room, Motion::Fan, -1, 0, c);
    for (int i = 0; i < 7; i++) {
        float a = tau * i / 7;
        Vec3 u{std::cos(a), std::sin(a), 0}, v{-u.y, u.x, 0};
        b.quad(Pearl, u * (radius * .16f), u * (radius * .96f) + v * (radius * .07f),
               u * (radius * .79f) + v * (radius * .40f) + Vec3{0, 0, -.075f},
               u * (radius * .31f) + v * (radius * .18f));
    }
    b.tube(Copper, {0, 0, -.155f}, {0, 0, 0}, radius * .22f, 16);
    b.group(room);
    verticalRing(b, Iron, c + Vec3{0, 0, -.23f}, radius * .71f, .021f);
    for (int j : {-1, 1})
        b.tube(Black, c + Vec3{j * radius * .83f, -radius * .7f, -.24f},
               c + Vec3{-j * radius * .83f, radius * .7f, -.24f}, .027f, 6);
}
void basin(Builder &b, float x, float z, float w, float d, float waterY) {
    const float dy = waterY - 1.81f;
    b.scene.pools.push_back({b.room, {x, waterY, z}, w, d});
    b.box(BasinTile, {x, 1.27f + dy, z}, {2 * w, .14f, 2 * d}, true);
    b.quad(Water, {x - w, waterY, z - d}, {x - w, waterY, z + d}, {x + w, waterY, z + d}, {x + w, waterY, z - d});
    for (float side : {-1.f, 1.f}) {
        b.box(Iron, {x + side * w, 1.57f + dy, z}, {.17f, .76f, 2 * d + .16f}, true);
        b.box(Copper, {x + side * w, 1.98f + dy, z}, {.20f, .075f, 2 * d + .20f});
        b.box(Iron, {x, 1.57f + dy, z + side * d}, {2 * w, .76f, .17f}, true);
        b.box(Jade, {x, 1.88f + dy, z + side * (d - .12f)}, {2 * w - .21f, .065f, .042f});
    }
    for (int j = -3; j <= 3; j++)
        b.box(Walkway, {x + j * .145f, 2.04f + dy, z}, {.12f, .16f, 2 * d + .44f}, true);
}
void serviceGallery(Builder &b, int r) {
    float x0 = gates[r - 1].x, x1 = r < int(gates.size()) ? gates[r].x : wingEnd;
    float x = (x0 + x1) * .5f;
    blower(b, r, {x, 4.9f, 9.51f}, r == 1 ? .84f : 1.14f);
    if (r != 1 && (r % 2 == 0 || r == 5))
        blower(b, r, {x + 3.05f, 4.9f, 9.51f}, .72f);
    for (float y : {2.15f, 2.67f})
        b.tube(y > 2.5f ? Copper : Iron, {x0 + (branch_index(r) >= 0 ? 3.8f : .7f), y, 9.44f}, {x1 - .65f, y, 9.44f},
               .103f);
    if (r == 3 || r == 4 || r == 6 || r == 10 || r == 14 || r == 17)
        basin(b, x, 6.24f, std::min(5.25f, (x1 - x0) * .28f), 1.55f, 1.81f);
    if (r >= 2) {
        b.box(Black, {x - 3.f, 6.18f, 9.51f}, {2.8f, .4f, .22f});
        b.box(r % 2 ? Amber : Jade, {x - 3.f, 6.17f, 9.35f}, {2.5f, .12f, .06f});
        b.light({x - 3.f, 5.9f, 8.95f}, r % 2 ? Vec3{9, 4, 2} : Vec3{1.8f, 8, 9}, .30f);
    }
}
void sphere(Builder &b, Finish f, float r) {
    constexpr int rings = 12, sides = 20;
    auto at = [&](int j, int k) {
        float p = std::numbers::pi_v<float> * (float(j) / rings - .5f), a = tau * (k % sides) / sides;
        return Vec3{r * std::cos(p) * std::cos(a), r * std::sin(p), r * std::cos(p) * std::sin(a)};
    };
    for (int j = 0; j < rings; j++)
        for (int k = 0; k < sides; k++) {
            auto a = at(j, k), c = at(j + 1, k + 1);
            Finish face = (j == 6 || (k == 0 && j > 2 && j < 10)) ? Copper : f;
            if (j > 0)
                b.triangle(face, a, c, at(j, k + 1));
            if (j + 1 < rings)
                b.triangle(face, a, at(j + 1, k), c);
        }
}
void actorGeometry(Builder &b, std::size_t actor) {
    const ActorSpec &s = actorSpecs()[actor];
    const Vec3 h = s.half;
    const auto i = static_cast<unsigned>(actor);
    b.group(s.room, Motion::Actor, -1, i);
    if (s.role == Role::Impeller) {
        b.tube(Iron, {0, -.35f, 0}, {0, .30f, 0}, .11f, 20);
        b.tube(Copper, {0, -.17f, 0}, {0, -.11f, 0}, .35f, 32);
        for (int vane = 0; vane < 7; ++vane) {
            const float a = tau * vane / 7;
            const Vec3 u{std::cos(a), 0, std::sin(a)}, v{-u.z, 0, u.x};
            b.quad(Amber, u * .10f - Vec3{0, .12f, 0}, u * .33f + v * .11f - Vec3{0, .12f, 0},
                   u * .29f + v * .15f + Vec3{0, .16f, 0}, u * .11f + Vec3{0, .20f, 0});
        }
    } else if (s.ball)
        sphere(b,
               s.role == Role::Sample  ? Violet
               : s.role == Role::Bob   ? Copper
               : s.role == Role::Relay ? Amber
               : s.role == Role::Toss  ? Jade
                                       : Pearl,
               h.x);
    else {
        Finish f = s.role == Role::Filter                        ? GlassA
                   : s.role == Role::HeavyStandard               ? Iron
                   : s.role == Role::LightStandard               ? Pearl
                   : s.role == Role::Float                       ? Copper
                   : s.role == Role::Armature                    ? Iron
                   : s.role == Role::Pan || s.role == Role::Step ? Walkway
                                                                 : Gunmetal;
        b.box(f, {0, 0, 0}, h * 2);
        for (float sign : {-1.f, 1.f}) {
            b.box(Copper, {sign * h.x * .76f, 0, 0}, {.075f, h.y * 2 + .024f, h.z * 2 + .025f});
            b.box(s.role == Role::Loose ? Mark : Stripe, {0, h.y * .23f, sign * (h.z + .012f)},
                  {h.x * 1.60f, std::min(.23f, h.y * .64f), .023f});
        }
        if (s.role == Role::Filter || s.role == Role::HeavyStandard || s.role == Role::LightStandard) {
            const bool filter = s.role == Role::Filter;
            for (int side : {-1, 1}) {
                b.box(filter ? Jade : Amber, {0, h.y + .018f, side * h.z * .73f}, {h.x * 1.65f, .038f, .05f});
                const auto label = filter ? "CYAN" : s.role == Role::HeavyStandard ? "4 KG" : "2 KG";
                b.sign(Mark, label, {-.21f * side, -.09f, side * (h.z + .022f)}, .017f, {float(side), 0, 0});
            }
        }
        if (s.role == Role::Step || s.role == Role::Pan)
            for (float edge : {-1.f, 1.f})
                b.box(Jade, {0, h.y + .012f, edge * .80f * h.z}, {1.68f * h.x, .021f, .052f});
    }
    if (s.role == Role::Carriage) {
        b.tube(Black, {0, -.26f, 0}, {0, -1.05f, 0}, .18f);
        b.tube(Copper, {0, -1.04f, 0}, {0, -1.36f, 0}, .70f, 28);
        band(b, Jade, {0, -1.18f, 0}, .72f, .09f);
    }
    if (s.role == Role::Step) {
        b.group(s.room, Motion::Spring, -1, i);
        auto point = [](int j) {
            float t = j / 72.f, a = t * tau * 4.f;
            return Vec3{.53f * std::cos(a), .09f + .82f * t, .53f * std::sin(a)};
        };
        for (int j = 0; j < 72; ++j)
            b.tube(Copper, point(j), point(j + 1), .066f, 7);
        b.tube(Iron, {0, 0, 0}, {0, 1, 0}, .26f);
    }
    if (s.role == Role::Bob) {
        b.group(s.room, Motion::Cable, -1, i, {cellX(s.room), 7.7f, -8});
        b.tube(Iron, {0, 0, 0}, {1, 0, 0}, .045f, 8);
    }
    b.group(s.room);
}
void targetPad(Builder &b, Vec3 p, float r) {
    b.tube(Black, p, p + Vec3{0, .045f, 0}, r, 36);
    band(b, SensorPlate, p + Vec3{0, .059f, 0}, r - .06f, .13f);
    band(b, Copper, p + Vec3{0, .065f, 0}, r * .64f, .048f);
}
// Fixed access balconies, pipework and maintenance lights sit beyond the playable work floor.
void maintenanceBay(Builder &b, int room, float x) {
    int k = room - wingFirst;
    if (k == 9)
        return; // The departure window occupies this entire wall.
    float centre = x + (k % 2 ? 4.9f : -4.9f), z = -13.8f, y = k == 1 ? 6.2f : 5.4f;
    b.box(Iron, {centre, y, z}, {11.f, .39f, 2.4f}, true);
    for (int i = -5; i <= 5; ++i)
        b.box(Walkway, {centre + i, y + .23f, z}, {.80f, .10f, 2.42f});
    for (float side : {-1.f, 1.f}) {
        float edge = z + side * 1.16f;
        for (int j = -2; j <= 2; j++)
            b.tube(Pearl, {centre + j * 2.55f, y + .18f, edge}, {centre + j * 2.55f, y + 1.31f, edge}, .046f, 7);
        for (float h : {.68f, 1.29f})
            b.tube(h > 1 ? Copper : Pearl, {centre - 5.40f, y + h, edge}, {centre + 5.4f, y + h, edge}, .055f, 8);
    }
    for (float offset : {-4.5f, 0.f, 4.5f}) {
        Vec3 toe{centre + offset, 2.25f, -15.48f}, bracket{toe.x, y - .24f, -12.72f};
        b.tube(Iron, toe, bracket, .16f, 8);
        b.box(Black, {toe.x, y - .30f, -12.75f}, {1.38f, .26f, .32f});
        b.box(k % 2 ? Amber : Jade, {toe.x, y - .42f, -12.72f}, {1.06f, .055f, .23f});
    }
    Vec3 fill = k % 2 ? Vec3{13, 4.1f, 1.2f} : Vec3{1.1f, 7.5f, 9.f};
    b.light({centre, y - .72f, -12.61f}, fill, .32f);
    float a = x + (k % 2 ? -8.8f : 8.8f);
    for (int n = 0; n < 3; ++n) {
        float dx = a + n * .46f - .46f;
        b.tube(n == 1 ? Copper : Iron, {dx, 1.22f, -14.2f}, {dx, 5.6f, -14.2f}, .185f, 12);
        b.tube(n == 1 ? Copper : Iron, {dx, 5.6f, -14.2f}, {dx, 6.5f, -15.18f}, .185f, 12);
        for (float h : {1.48f, 3.77f, 5.48f})
            b.tube(Black, {dx, h, -14.2f}, {dx, h + .095f, -14.2f}, .232f, 12);
    }
}
void windDrive(Builder &b, int room, float x) {
    Vec3 c{x - 8.1f, 3.1f, -8};
    b.tube(Gunmetal, c + Vec3{-.82f, 0, 0}, c + Vec3{-.32f, 0, 0}, 1.84f, 36);
    b.box(Iron, c + Vec3{-.51f, -1.39f, 0}, {1.04f, 1.02f, 2.82f}, true);
    b.group(room, Motion::WindRotor, -1, 0, c);
    for (int j = 0; j < 9; ++j) {
        float a = tau * j / 9;
        Vec3 u{0, std::sin(a), std::cos(a)}, t{0, std::cos(a), -std::sin(a)};
        b.quad(Pearl, u * .23f, u * 1.61f + t * .12f, u * 1.49f + t * .52f + Vec3{-.17f, 0, 0}, u * .33f + t * .19f);
    }
    b.tube(Copper, {-.25f, 0, 0}, {.23f, 0, 0}, .34f, 18);
    b.group(room);
    auto ring = [&](float r, float dx, Finish f) {
        for (int j = 0; j < 32; ++j) {
            auto at = [&](int i) { return c + Vec3{dx, r * std::cos(tau * i / 32), r * std::sin(tau * i / 32)}; };
            b.tube(f, at(j), at(j + 1), r > 1.5f ? .087f : .032f, 7);
        }
    };
    ring(1.76f, .10f, Copper);
    ring(1.12f, .29f, Gunmetal);
    for (int j = 0; j < 4; ++j) {
        float a = tau * j / 4 + .28f;
        Vec3 u{0, std::cos(a), std::sin(a)};
        b.tube(Iron, c + u * .28f + Vec3{.31f, 0, 0}, c + u * 1.78f + Vec3{.31f, 0, 0}, .043f, 7);
    }
    for (int j = -1; j <= 1; j++) {
        b.group(room, Motion::Vane, -1, 0, c + Vec3{1.05f, 0, j * .62f});
        b.box(Gunmetal, {0, 0, 0}, {.83f, 2.16f, .072f});
        b.box(WingTrim, {.41f, 0, 0}, {.056f, 2.10f, .080f});
    }
    b.group(room);
    b.light(c + Vec3{1.05f, .9f, .79f}, {8.5f, 6.2f, 2.1f}, .24f);
}
void physicalHall(Builder &b, int room) {
    const int k = room - wingFirst;
    const float x = cellX(room);
    const Vec3 hues[] = {{1, .39f, .12f}, {.14f, .84f, .96f}, {.91f, .23f, .64f}, {.38f, 1, .53f}, {.99f, .68f, .18f},
                         {.10f, .72f, 1}, {1, .32f, .13f},    {.30f, .58f, 1},    {.85f, .31f, 1}, {.16f, .95f, .82f}};
    const auto color = hues[k];
    shell(b, x - 12, x + 12, 11.45f, k % 3 == 0 ? Gunmetal : k % 3 == 1 ? Tile : Walkway);
    float signWidth = float(wingNames[k].size()) * .66f;
    b.box(Black, {x - 8.7f + signWidth * .5f, 9.33f, -14.84f}, {signWidth + .42f, 1.08f, .18f});
    b.sign(Mark, wingNames[k], {x - 8.7f, 9.74f, -14.739f}, .11f);
    for (int i = -1; i <= 1; ++i) {
        float a = x + i * 7.4f;
        b.box(Black, {a, 10.93f, -5.3f}, {.82f, .52f, 12.4f});
        b.box(WingTrim, {a, 10.61f, -5.3f}, {.30f, .085f, 12.1f});
        b.tube(Copper, {a, 10.65f, -12}, {a, 8.65f, -15.3f}, .12f);
        b.light({a, 9.95f, -6.5f}, color * 19.f + Vec3{2, 2, 2}, .40f);
        b.box(Iron, {a, 5.f, -15.4f}, {.55f, 7.5f, .5f});
        b.box(WingTrim, {a, 5.6f, -15.11f}, {.105f, 4.8f, .06f});
        b.light({a, 5.3f, -14.72f}, {3.4f, 5.f, 8.f}, .32f);
    }
    maintenanceBay(b, room, x);
    auto pad = [&](float dx, float z, float r) { targetPad(b, {x + dx, 1.208f, z}, r); };
    auto rail = [&](float x1, float x2, float y, float z) { b.tube(Pearl, {x + x1, y, z}, {x + x2, y, z}, .085f, 10); };
    if (k == 0) {
        pad(4.5f, -6, 1.64f);
        pad(4.5f, -1.6f, 1.64f);
        for (float z : {-7.15f, -4.85f}) {
            b.box(Iron, {x, 7.43f, z}, {16.8f, .36f, .29f});
            for (float a : {-7.3f, 7.3f})
                b.tube(Copper, {x + a, 7.5f, z}, {x + a, 11.26f, z}, .13f);
        }
        b.box(Stripe, {x - 4.1f, 7.08f, -6}, {2.7f, .57f, 2.85f});
        for (float a : {-4.62f, -3.59f})
            b.tube(Iron, {x + a, 4.4f, -6}, {x + a, 7.f, -6}, .048f, 8);
        b.tube(Copper, {x - 4.68f, 4.41f, -6}, {x - 3.52f, 4.41f, -6}, .12f);
        for (int j = 0; j < 8; j++)
            b.box(Stripe, {x - 4 + j * 1.16f, 1.213f, -4.5f}, {.56f, .02f, .19f});
        for (int j = 0; j < 3; j++)
            b.box(Iron, {x - 7 + j * 1.5f, 2.25f, -12.2f}, {1.32f, 2.1f, 1.55f}, true);
    } else if (k == 1) {
        // Flared hopper above the sloping shot bed, with open mouth and exposed support ribs.
        Vec3 c{x - 5.6f, 0, -8};
        for (int j = 0; j < 12; ++j) {
            auto ring = [&](int n, float y, float rad) {
                float a = tau * n / 12;
                return c + Vec3{rad * std::cos(a), y, rad * std::sin(a)};
            };
            b.quad(j % 3 ? Iron : Copper, ring(j, 5.16f, .62f), ring(j + 1, 5.16f, .62f), ring(j + 1, 7.65f, 2.36f),
                   ring(j, 7.65f, 2.36f));
            b.tube(Pearl, ring(j, 7.66f, 2.36f), ring(j + 1, 7.66f, 2.36f), .093f, 8);
            if (j % 3 == 0)
                b.tube(Copper, ring(j, 7.64f, 2.34f), ring(j, 11.3f, 2.34f), .092f, 8);
        }
        b.tube(Iron, c + Vec3{0, 4.78f, 0}, c + Vec3{0, 5.20f, 0}, .64f, 16);
        float x0 = x - 8.1f, x1 = x + 6.2f;
        b.quad(Walkway, {x0, 4.107f, -9.60f}, {x0, 4.107f, -6.40f}, {x1, 1.39f, -6.40f}, {x1, 1.39f, -9.60f});
        for (float z : {-9.68f, -6.32f}) {
            b.box(GlassA, {x - .25f, 3.55f, z}, {16.7f, 4.7f, .12f}, true);
            rail(-8.5f, 8.2f, 5.89f, z);
        }
        b.box(Iron, {x + 8.2f, 2.32f, -8}, {.28f, 2.22f, 3.45f}, true);
        b.box(GlassA, {x - 8.55f, 3.5f, -8}, {.15f, 4.6f, 3.45f}, true);
        pad(6.65f, -8, 1.2f);
    } else if (k == 2) {
        Vec3 c{x + 3, 3.30f, -9};
        band(b, WingTrim, c, 1.24f, .15f);
        for (float dx : {-1.31f, 1.31f})
            b.tube(Copper, {c.x + dx, 1.2f, c.z}, {c.x + dx, 3.45f, c.z}, .095f);
        b.box(GlassB, {c.x, 3.63f, -10.72f}, {3.75f, 2.55f, .11f}, true);
        pad(3, -9, 1.32f);
        for (float dx : {-1.87f, 1.87f})
            b.box(Pearl, {c.x + dx, 3.63f, -10.72f}, {.10f, 2.62f, .19f});
        for (float h : {2.35f, 4.91f})
            b.box(Iron, {c.x, h, -10.72f}, {3.83f, .12f, .19f});
        for (float dx : {-3.f, .8f})
            b.box(Mark, {x + dx, 1.214f, -5.9f}, {.055f, .02f, 3.4f});
        for (int j = 0; j < 5; j++)
            b.box(Mark, {x - 3 + j * .62f, 1.212f, -4.f}, {.34f, .018f, .09f});
    } else if (k == 3) {
        pad(6.4f, -7, 1.47f);
        windDrive(b, room, x);
        b.box(Stripe, {x + 7.51f, 1.52f, -8.9f}, {.26f, .65f, 8.20f}, true);
        for (int j = 0; j < 8; j++)
            b.box(Pearl, {x - 7 + j * 1.6f, 1.212f, -10.15f}, {.61f, .017f, .12f});
        for (float z : {-13.8f, -4.5f})
            rail(-7, 8, 1.54f, z);
    } else if (k == 4) {
        pad(2, -8, 2.6f);
        for (int j = 0; j < 4; j++) {
            float a = tau * j / 4 + .2f;
            Vec3 p{x + 2 + 1.54f * std::cos(a), 1.23f, -8 + 1.33f * std::sin(a)};
            b.tube(Gunmetal, p, p + Vec3{0, .35f, 0}, .22f);
        }
        for (float dx : {-.82f, .82f})
            b.tube(Copper, {x + 2 + dx, 1.2f, -8}, {x + 2 + dx, 1.76f, -8}, .21f);
        for (int j = 0; j < 2; j++)
            b.box(GlassB, {x - 5 + j * 9.f, 3.6f, -12.9f}, {1.1f, 4.8f, 1.1f}, true);
    } else if (k == 5) {
        for (float z : {-11.f, -5.f}) {
            b.box(GlassA, {x + 2, 3.35f, z}, {6.28f, 4.28f, .13f}, true);
            rail(-1.22f, 5.25f, 5.50f, z);
        }
        for (float a : {-1.15f, 5.15f})
            b.box(GlassA, {x + a, 3.35f, -8}, {.14f, 4.28f, 6.02f}, true);
        for (float a : {-1.17f, 5.17f})
            for (float z : {-11.f, -5.f}) {
                b.box(Iron, {x + a, 3.42f, z}, {.19f, 4.45f, .19f});
                b.box(Copper, {x + a, 5.56f, z}, {.34f, .22f, .34f});
            }
        for (float z : {-11.03f, -4.97f})
            b.box(Iron, {x + 2, 1.34f, z}, {6.53f, .29f, .19f});
        b.tube(Copper, {x + 4.72f, 5.63f, -8.7f}, {x + 4.72f, 7.1f, -8.7f}, .21f);
        b.tube(Copper, {x + 4.72f, 7.1f, -8.7f}, {x + 4.72f, 7.10f, -15.65f}, .21f);
        for (int j = 0; j < 8; j++)
            b.box(j == 5 ? Amber : Mark, {x + 4.61f, 1.84f + j * .50f, -4.90f}, {j == 5 ? .72f : .35f, .065f, .03f});
        b.box(BasinTile, {x + 2, 1.245f, -8}, {6.12f, .024f, 5.81f});
        for (float a : {-.84f, 4.84f})
            b.box(Jade, {x + a, 1.28f, -8}, {.08f, .035f, 5.55f});
        b.scene.pools.push_back({room, {x + 2, 1.5f, -8}, 3.06f, 2.905f, true});
        b.group(room, Motion::Flood);
        b.box(Water, {x + 2, .5f, -8}, {6.12f, 1.f, 5.81f});
        b.group(room);
        b.box(SensorPlate, {x + 2, 4.32f, -11.10f}, {5.9f, .09f, .17f});
    } else if (k == 6) {
        basin(b, x, -8, 4.65f, 2.21f, 1.81f);
        for (float dx : {-5.8f, 5.8f})
            b.box(Iron, {x + dx, 4.48f, -8}, {.32f, 6.55f, .42f}, true);
        rail(-5.8f, 5.8f, 7.78f, -8);
        for (int j = 0; j < 5; j++) {
            float px = x + 3.79f + .32f * j;
            b.tube(j % 2 ? Copper : Pearl, {px, 4.12f + .28f * j, -8}, {px, 7.40f, -8}, .118f);
        }
    } else if (k == 7) {
        for (int j = 0; j < 3; j++) {
            float a = x - 3.7f + 3.65f * j, z = -7.f - (j % 2) * 1.05f;
            b.tube(Gunmetal, {a, 1.2f, z}, {a, 1.26f, z}, .83f, 24);
            band(b, Jade, {a, 1.28f, z}, .78f, .055f);
        }
        for (float z : {-11.f, -3.65f})
            rail(-6, 6, 2.02f, z);
    } else if (k == 8) {
        pad(5.5f, -8, 1.62f);
        for (float z : {-9.27f, -6.73f})
            b.box(Copper, {x, 1.53f, z}, {16.f, .65f, .22f}, true);
        for (int i = 0; i < 13; i++)
            b.box(i % 3 ? Mark : WingTrim, {x - 6.2f + i * .96f, 1.877f, -6.73f}, {.045f, .033f, i % 3 ? .14f : .23f});
        b.box(Black, {x + 7.15f, 1.72f, -8}, {.3f, 1.05f, 2.48f}, true);
    } else {
        for (float z : {-9.2f, -6.8f}) {
            rail(-6, 6, 7.08f, z);
            for (float dx : {-6.f, 6.f})
                b.box(Iron, {x + dx, 4.07f, z}, {.30f, 5.73f, .32f}, true);
        }
        pad(4, -8, 1.56f);
        pad(4, -3, 1.56f);
        b.box(Black, {x + 7, 1.96f, 0}, {1.45f, 1.52f, .85f}, true);
        b.sign(Mark, "TRACK", {x + 6.46f, 2.43f, .435f}, .035f);
        for (float a : {-5.8f, 5.8f})
            b.box(Iron, {x + a, 7.13f, -5.5f}, {.36f, .37f, 7.48f});
        for (float z : {-9.2f, -6.8f}) {
            b.box(Gunmetal, {x, 7.37f, z}, {12.5f, .55f, .42f});
            b.box(Amber, {x, 7.35f, z + .22f}, {11.9f, .056f, .04f});
            for (float dx : {-4.f, 0.f, 4.f})
                b.tube(Iron, {x + dx, 7.65f, z}, {x + dx, 11.3f, z}, .098f, 8);
        }
        b.box(Black, {x, 5.62f, -15.57f}, {17.2f, 6.30f, .24f});
        b.box(Dawn, {x, 5.62f, -15.40f}, {16.8f, 5.96f, .08f});
        b.box(Wall, {x + 12, 6.f, -3}, {.52f, 12.f, 26.f}, true);
    }
}
