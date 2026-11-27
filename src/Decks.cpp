#include "Decks.h"
#include "Scene.h"
#include "Station.h"
#include <algorithm>
#include <cmath>
int branchIndex(int r) {
    for (int i = 0; i < 4; i++)
        if (junctions[i] == r)
            return i;
    return -1;
}
DeckRoom deckRoom(int r) {
    int n = r - mainRooms, group = n / 8, side = n % 8 < 4 ? 1 : -1, slot = n % 4, hub = junctions[group];
    float x = gates[hub - 1].x + 2.14f, z = side > 0 ? 10.f : -16.f, deck = floorY + side * 5.4f;
    int foyer = r - slot;
    Vec3 c{x + (slot == 2   ? -14.f
                : slot == 3 ? 14.f
                            : 0),
           slot == 0 ? floorY : deck, z + side * (slot == 0 ? 9.f : 27.f)};
    Vec3 door = slot == 0   ? Vec3{x, floorY, z}
                : slot == 1 ? Vec3{x, deck, z + side * 18}
                            : Vec3{x + (slot == 2 ? -7.f : 7.f), deck, c.z};
    return {r, slot == 0 ? hub : slot == 1 ? foyer : foyer + 1, side, slot, c, door, c.y};
}
int parentRoom(int r) { return r < mainRooms ? r - 1 : deckRoom(r).parent; }
int edgeFor(int child) { return child - 1; }
int graphDistance(int a, int b) {
    int aa = a, da = 0;
    while (aa >= 0) {
        int bb = b, db = 0;
        while (bb >= 0) {
            if (aa == bb)
                return da + db;
            bb = parentRoom(bb);
            ++db;
        }
        aa = parentRoom(aa);
        ++da;
    }
    return totalRooms;
}
int roomAt(Vec3 p) {
    if (p.z > 10.f || p.z < -16.f)
        for (int r = mainRooms; r < totalRooms; r++) {
            auto d = deckRoom(r);
            if (std::abs(p.x - d.center.x) <= 7.001f && std::abs(p.z - d.center.z) <= 9.001f)
                return r;
        }
    return roomAt(p.x);
}
Vec3 roomCenter(int r) {
    if (r >= mainRooms) {
        auto d = deckRoom(r);
        auto center = d.center;
        if (d.slot == 0)
            center.y += float(d.side) * 2.7f;
        return center;
    }
    float l = r ? gates[r - 1].x : -11.f, h = r < 17 ? gates[r].x : wingEnd;
    return {(l + h) * .5f, floorY, r ? -3.f : 0.f};
}
bool Decks::wingsDone(int r) const {
    int i = branchIndex(r);
    return i < 0 || ((solved >> (i * 8)) & 255u) == 255u;
}
bool hasElevator(int r) { return r >= 18 && (r - 18) % 4 == 3; }
Vec3 elevatorPosition(int r) {
    auto d = deckRoom(r);
    return d.center + Vec3{3, 0, -1};
}
Vec3 devicePosition(int r, int key) {
    auto d = deckRoom(r);
    if (hasElevator(r) && key == 2)
        return d.center + Vec3{3, 3.15f, -3.45f};
    float z = d.slot == 0 ? -6.7f * d.side : d.slot == 1 ? 3.8f * d.side : -4.2f * d.side;
    return d.center + Vec3{(key - 1) * 3.8f, 0, z};
}
int nearDevice(int room, Vec3 feet) {
    if (room < mainRooms)
        return -1;
    if (hasElevator(room) && std::hypot(feet.x - elevatorPosition(room).x, feet.z - elevatorPosition(room).z) < 1.38f &&
        (feet.y < deckRoom(room).base + 2.7f || length(feet - devicePosition(room, 2)) > 2.5f))
        return 3;
    int best = -1;
    float dist = 2.5f;
    for (int k = 0; k < 3; ++k) {
        auto d = devicePosition(room, k) - feet;
        if (!floorInput(room, k) && length(d) < dist) {
            best = k;
            dist = length(d);
        }
    }
    return best;
}
int pulsePhase(float t) { return int(t * 1.5f) % 4; }
bool floorInput(int r, int key) {
    int i = r - 18;
    return (i == 5 || i == 14 || i == 25 || i == 30) && key < 2;
}
void Decks::use(int room, int key) {
    if (room < 18 || room >= totalRooms || key < 0)
        return;
    int i = room - 18;
    if (key == 3) {
        ascending[i] = !ascending[i];
        return;
    }
    if (!complete(room) && operate(i, meters[i], key, pulsePhase(clock)))
        solved |= 1u << i;
}

const Instrument &instrument(int room) {
    static constexpr Instrument table[]{
        {"DYNAMO BRAKE", "PRIME THE ROTOR. BRAKE AT 4 REVOLUTIONS.", {"CRANK", "BRAKE", "VENT"}},
        {"SPECTRAL MIXER", "MATCH THE CYAN FILTER: RED 0, GREEN 1, BLUE 1.", {"RED", "GREEN", "BLUE"}},
        {"DIFFERENTIAL", "THE TWO SHAFTS NEED A DIFFERENCE OF THREE AT 5:2.", {"DRIVE", "GEAR", "CLUTCH"}},
        {"ZENITH READER",
         "WEST STAR TRANSITS ON BEAT ONE, EAST ON THREE. SIGHT FROM ABOVE.",
         {"WEST", "EAST", "SIGHT"}},
        {"SALT SEPARATOR", "EVAPORATE BRINE UNTIL TWO CRYSTALS REMAIN DRY.", {"BRINE", "HEAT", "DECANT"}},
        {"ECHO VAULT", "LEFT SENDS A PULSE. STEP RIGHT ON THE SAME BEAT.", {"SEND", "RECEIVE", "DAMP"}},
        {"RELAY LOOM", "INVERT PAIRED CONTACTS TO LEAVE ONLY THE OUTER PAIR.", {"AB", "BC", "ROTATE"}},
        {"BELLOWS LOFT", "FILL THE BELLOWS, CLOSE THE INLET, SOUND THE HORN.", {"INTAKE", "BELLOWS", "HORN"}},
        {"BINARY INDEX", "THE MISSING CATALOGUE CARD IS NUMBER SIX.", {"BIT 1", "BIT 2", "BIT 4"}},
        {"CLOCK ESCAPEMENT", "WIND THREE TEETH; RELEASE ON THE FIRST BEAT.", {"WIND", "UNWIND", "RELEASE"}},
        {"CRYOSTAT", "FREEZE A FULL SAMPLE, THEN OPEN THE CATCH.", {"SAMPLE", "FREEZE", "CATCH"}},
        {"LENS TOWER", "SET APERTURE TO 2 AND FOCUS TO 3 BEFORE EXPOSURE.", {"IRIS", "FOCUS", "EXPOSE"}},
        {"AIR MANIFOLD", "ISOLATE THE LEAK BEFORE PRESSURE REACHES THREE.", {"SEAL", "PUMP", "BLEED"}},
        {"SIPHON", "PRIME A THREE-UNIT HEAD; DRAIN INTO THE OTHER LEG.", {"PRIME", "SIPHON", "DRAIN"}},
        {"TRACK SCALE", "THE BALANCE READS LEFT TWICE AS HEAVY AS RIGHT: 4:2.", {"LEFT +2", "RIGHT +1", "TARE"}},
        {"KILN GALLERY", "GLAZE NEEDS TWO HEAT CYCLES AND ONE QUENCH.", {"FIRE", "QUENCH", "INSPECT"}},
        {"POLARIZER", "CROSS BOTH OPTICAL AXES BY A QUARTER TURN.", {"AXIS A", "AXIS B", "ANALYSE"}},
        {"RATCHET", "ALTERNATE PAWLS TO ADVANCE FOUR TEETH WITHOUT SLIP.", {"PAWL L", "PAWL R", "REWIND"}},
        {"LENS MEMORY", "COPY THE PULSING LAMP ORDER FROM THE THREE LAMPS.", {"ONE", "TWO", "THREE"}},
        {"VACUUM LOCK",
         "SEAL THE INNER HATCH. DRAW THREE UNITS OF VACUUM. SEAL THE OUTER HATCH.",
         {"INNER", "OUTER", "EVACUATE"}},
        {"SEDIMENT PRESS", "COMPACT ONE LAYER AT A TIME. EJECT A THREE-LAYER TABLET.", {"FEED", "COMPACT", "EJECT"}},
        {"CARRIER WAVE", "LOW ALSO SHIFTS HIGH BY TWO. MIX AT LOW 3 AND HIGH 4.", {"LOW", "HIGH", "MIX"}},
        {"FLUX INVERTER", "CHARGE THE NEGATIVE POLE, REVERSE, REACH POSITIVE TWO.", {"CHARGE", "REVERSE", "GROUND"}},
        {"AERIAL MAST", "EXTEND THE MAST TWICE, EARTH IT, TRANSMIT ALOFT.", {"EXTEND", "EARTH", "TRANSMIT"}},
        {"ORRERY", "MAKE THE FAST MOON LAP THE SLOW MOON AT POSITION ONE.", {"FORWARD", "REVERSE", "TRANSIT"}},
        {"FOOTFALL CIPHER", "WALK A PALINDROMIC TRAIL: START OUTSIDE, DOUBLE INSIDE.", {"OUTER", "INNER", "CLEAR"}},
        {"GAS CHROMATOGRAPH", "PASS TWO LIGHT SAMPLES BEFORE THE HEAVY FRACTION.", {"LIGHT", "HEAVY", "FLUSH"}},
        {"BEACON LENS", "OPEN THE SHUTTER ON BEAT TWO; PHOTOGRAPH ON BEAT FOUR.", {"SHUTTER", "CLOSE", "PLATE"}},
        {"LOOM TENSION", "SET WARP TO THREE; WEAVE ACROSS THE ANCHORED FABRIC.", {"TENSION", "WEAVE", "UNPICK"}},
        {"CAPILLARY RACK", "FEED THE FIRST TUBE; EQUALISE THREE AT ONE EACH.", {"FEED", "A TO B", "B TO C"}},
        {"TIDAL ABACUS", "WALK +3 AND -1 PLATES TO MAKE SEVEN, THEN WEIGH.", {"PLUS 3", "MINUS 1", "WEIGH"}},
        {"FLIGHT RECORDER", "ARCHIVE THREE WORDS IN ORDER: 1:2, 2:0, 3:1.", {"LEFT", "RIGHT", "ARCHIVE"}},
    };
    return table[room - mainRooms];
}
bool operate(int i, Reading &v, int k, int phase) {
    int &a = v.a;
    int &b = v.b;
    int &c = v.c;
    switch (i) {
    case 0:
        if (k == 0)
            a = (a + 1) % 7;
        else if (k == 1)
            return a == 4;
        else
            a = 0;
        break;
    case 1:
        if (k == 0)
            a ^= 1;
        else if (k == 1)
            b ^= 1;
        else
            c ^= 1;
        return !a && b && c;
    case 2:
        if (k == 0) {
            a = (a + 1) % 7;
            b = (b + c) % 5;
        } else if (k == 1)
            c ^= 1;
        else
            return a == 5 && b == 2;
        break;
    case 3:
        if (k == 0)
            a = phase == 0;
        else if (k == 1)
            b = phase == 2;
        else
            return a && b;
        break;
    case 4:
        if (k == 0) {
            a = std::min(4, a + 1);
        } else if (k == 1 && a) {
            --a;
            b = std::min(4, b + 1);
        } else if (k == 2) {
            a = 0;
            return b == 2;
        }
        break;
    case 5:
        if (k == 0) {
            a = phase + 1;
        } else if (k == 1)
            return a == phase + 1;
        else
            a = 0;
        break;
    case 6:
        if (k == 0) {
            a ^= 1;
            b ^= 1;
        } else if (k == 1) {
            b ^= 1;
            c ^= 1;
        } else {
            int t = a;
            a = b;
            b = c;
            c = t;
        }
        return a && !b && c;
    case 7:
        if (k == 0)
            a ^= 1;
        else if (k == 1 && a)
            b = std::min(3, b + 1);
        else if (k == 2)
            return !a && b == 3;
        break;
    case 8:
        a ^= 1 << k;
        return a == 6;
    case 9:
        if (k == 0)
            a = (a + 1) % 5;
        else if (k == 1)
            a = std::max(0, a - 1);
        else
            return a == 3 && phase == 0;
        break;
    case 10:
        if (k == 0 && !b)
            a = std::min(2, a + 1);
        else if (k == 1)
            b = a == 2;
        else if (k == 2)
            return b == 1;
        break;
    case 11:
        if (k == 0)
            a = (a + 1) % 4;
        else if (k == 1)
            b = (b + 1) % 5;
        else
            return a == 2 && b == 3;
        break;
    case 12:
        if (k == 0)
            a ^= 1;
        else if (k == 1)
            b = a ? std::min(3, b + 1) : 0;
        else
            b = 0;
        return a && b == 3;
    case 13:
        if (k == 0)
            a = (a + 1) % 5;
        else if (k == 1 && a >= 3) {
            b = a;
            a = 0;
        } else if (k == 2) {
            if (b == 3)
                return true;
            b = 0;
        }
        break;
    case 14:
        if (k == 0)
            a = (a + 2) % 8;
        else if (k == 1)
            b = (b + 1) % 5;
        else {
            a = 0;
            b = 0;
        }
        return a == 4 && b == 2;
    case 15:
        if (k == 0) {
            a = std::min(3, a + 1);
            b = 0;
        } else if (k == 1) {
            b = a == 2;
            a = 0;
        } else
            return b == 1;
        break;
    case 16:
        if (k == 0)
            a = (a + 1) % 4;
        else if (k == 1)
            b = (b + 1) % 4;
        else
            return ((a - b + 4) % 4) == 1;
        break;
    case 17:
        if (k == 2)
            a = 0;
        else
            a = k == (a % 2) ? a + 1 : 0;
        return a == 4;
    case 18: {
        constexpr int order[]{2, 0, 1};
        a = k == order[a] ? a + 1 : 0;
        if (a == 3) {
            a = 0;
            return true;
        }
        break;
    }
    case 19:
        if (k == 0) {
            a ^= 1;
            if (!a)
                b = 0;
        } else if (k == 2)
            b = a ? std::min(4, b + 1) : 0;
        else {
            if (a && b == 3)
                return true;
            b = 0;
        }
        break;
    case 20:
        if (k == 0)
            a = std::min(2, a + 1);
        else if (k == 1) {
            c = a == 1 ? c + 1 : 0;
            a = 0;
        } else {
            if (a == 0 && c == 3)
                return true;
            a = c = 0;
        }
        break;
    case 21:
        if (k == 0) {
            a = (a + 1) % 5;
            b = (b + 2) % 6;
        } else if (k == 1)
            b = (b + 1) % 6;
        else
            return a == 3 && b == 4;
        break;
    case 22:
        if (k == 0) {
            b = std::clamp(b + (a ? 1 : -1), -3, 3);
            if (b <= -1)
                c = 1;
        } else if (k == 1)
            a ^= 1;
        else
            b = 0;
        return c && b == 2;
    case 23:
        if (k == 0)
            a = (a + 1) % 4;
        else if (k == 1)
            b = a == 2;
        else
            return a == 2 && b;
        break;
    case 24:
        if (k == 2)
            return a == 1 && b == 1 && c;
        {
            int delta = k == 0 ? 1 : -1;
            int next = (a + delta + 3) % 3;
            if (next < a && delta > 0)
                c = 1;
            a = next;
            b = (b + delta + 5) % 5;
        }
        break;
    case 25: {
        constexpr int order[]{0, 1, 1, 0};
        a = k == 2 ? 0 : k == order[a] ? a + 1 : 0;
        if (a == 4) {
            a = 0;
            return true;
        }
        break;
    }
    case 26:
        if (k == 0)
            a = (a + 1) % 4;
        else if (k == 1) {
            if (a == 2)
                return true;
            a = 0;
        } else
            a = 0;
        break;
    case 27:
        if (k == 0)
            a = phase == 1;
        else if (k == 1)
            a = 0;
        else
            return a && phase == 3;
        break;
    case 28:
        if (k == 0)
            a = (a + 1) % 5;
        else if (k == 1)
            b = a == 3 ? b + 1 : 0;
        else
            b = 0;
        return b == 3;
    case 29:
        if (k == 0)
            a = std::min(4, a + 1);
        else if (k == 1 && a && b < 4) {
            --a;
            ++b;
        } else if (k == 2 && b && c < 4) {
            --b;
            ++c;
        }
        return a == 1 && b == 1 && c == 1;
    case 30:
        if (k == 0)
            a = (a + 3) % 12;
        else if (k == 1)
            a = std::max(0, a - 1);
        else
            return a == 7;
        break;
    case 31:
        if (k == 0)
            a = (a + 1) % 4;
        else if (k == 1)
            b = (b + 1) % 3;
        else {
            if (a == c + 1 && b == (c + 2) % 3) {
                if (++c == 3)
                    return true;
            } else
                c = 0;
        }
        break;
    }
    return false;
}

void Scene::disturb(Vec3 p, float strength) {
    ripples[rippleHead++ % ripples.size()] = {p.x, p.z, rippleClock, strength};
}
void Scene::animateFabric(float dt, int room) {
    if (dt <= 0)
        return;
    // Verlet integration with pinned suspension and structural / diagonal distance constraints.
    auto pin = [](int x, int y) { return Vec3{x * .62f, -y * .57f, 0}; };
    if (fabric[5].x == 0)
        for (int j = 0; j < 4; j++)
            for (int i = 0; i < 6; i++)
                fabric[j * 6 + i] = previousFabric[j * 6 + i] = pin(i, j);
    float tension = room == 46 ? float(meters[28].a) * .19f : 0.f;
    for (int j = 1; j < 4; j++)
        for (int i = 0; i < 6; i++) {
            int k = j * 6 + i;
            auto p = fabric[k];
            fabric[k] =
                p + (p - previousFabric[k]) * (.992f - .012f * tension) +
                Vec3{.6f, -8.1f, 2.9f + (4.2f - 2.1f * tension) * std::sin(clock * 1.8f + i * .47f + j * .28f)} *
                    (dt * dt);
            previousFabric[k] = p;
        }
    auto constrain = [&](int i, int j, float rest) {
        Vec3 d = fabric[j] - fabric[i];
        float len = length(d);
        if (len < .0001f)
            return;
        Vec3 corr = d * ((len - rest) / len);
        if (i >= 6 && j >= 6) {
            fabric[i] = fabric[i] + corr * .5f;
            fabric[j] = fabric[j] - corr * .5f;
        } else if (i >= 6)
            fabric[i] = fabric[i] + corr;
        else if (j >= 6)
            fabric[j] = fabric[j] - corr;
    };
    for (int pass = 0; pass < 5; pass++)
        for (int y = 0; y < 4; y++)
            for (int x = 0; x < 6; x++) {
                int k = y * 6 + x;
                if (x)
                    constrain(k - 1, k, .62f);
                if (y)
                    constrain(k - 6, k, .57f);
                if (x && y)
                    constrain(k - 7, k, .8422f);
                if (x < 5 && y)
                    constrain(k - 5, k, .8422f);
            }
}
