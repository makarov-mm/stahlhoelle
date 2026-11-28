#include "Decks.h"

#include "Station.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace {

constexpr float kDeckHeight = 5.4f;                    // between the main deck and a side deck
constexpr float kNorthWall = 10.f, kSouthWall = -16.f; // side walls of the main deck
constexpr float kRoomHalfX = 7.f, kRoomHalfZ = 9.f;
constexpr float kBalconyHeight = 3.15f, kReach = 2.5f;

} // namespace

int branch_index(int room) {
    const auto it = std::ranges::find(junctions, room);
    return it == junctions.end() ? -1 : int(it - junctions.begin());
}

DeckRoom deck_room(int room) {
    const int n = room - mainRooms, slot = n % rooms_per_branch;
    const int side = n % rooms_per_junction < rooms_per_branch ? 1 : -1;
    const int hub = junctions[n / rooms_per_junction], gallery = room - slot;
    // The side doors stand just east of the gate through which the junction is entered.
    const float x = gates[hub - 1].x + 2.14f, z = side > 0 ? kNorthWall : kSouthWall;
    const float deck = floorY + side * kDeckHeight;
    const Vec3 center{x + (slot == 2   ? -14.f
                           : slot == 3 ? 14.f
                                       : 0.f),
                      slot == 0 ? floorY : deck, z + side * (slot == 0 ? 9.f : 27.f)};
    const Vec3 door = slot == 0   ? Vec3{x, floorY, z}
                      : slot == 1 ? Vec3{x, deck, z + side * 18}
                                  : Vec3{x + (slot == 2 ? -7.f : 7.f), deck, center.z};
    const int parent = slot == 0 ? hub : slot == 1 ? gallery : gallery + 1;
    return {room, parent, side, slot, center, door, center.y};
}

int parent_room(int room) { return room < mainRooms ? room - 1 : deck_room(room).parent; }

int graphDistance(int a, int b) {
    // Walk up from `a`; for every ancestor walk up from `b` until the two paths meet.
    for (int da = 0; a >= 0; a = parent_room(a), ++da)
        for (int db = 0, other = b; other >= 0; other = parent_room(other), ++db)
            if (a == other)
                return da + db;
    return totalRooms;
}

int room_at(Vec3 p) {
    const Vec3 bay = p - deck_room(lightWell::room).center;
    if (bay.x >= lightWell::west && bay.x <= lightWell::east && std::abs(bay.z) <= lightWell::endZ)
        return lightWell::room;
    const Vec3 cistern = p - deck_room(mirrorPool::room).center;
    if (cistern.x >= mirrorPool::west && cistern.x <= mirrorPool::east && std::abs(cistern.z) <= 8.88f)
        return mirrorPool::room;
    const Vec3 dock = deck_room(transferPump::dock_room).center;
    if (p.z < dock.z - 9 && p.z >= dock.z - transferPump::gallery_end && std::abs(p.x - dock.x) < 1.85f)
        return transferPump::dock_room;
    if (p.z > kNorthWall || p.z < kSouthWall)
        for (int room = mainRooms; room < totalRooms; room++) {
            const Vec3 c = deck_room(room).center;
            if (std::abs(p.x - c.x) <= kRoomHalfX + .001f && std::abs(p.z - c.z) <= kRoomHalfZ + .001f)
                return room;
        }
    return room_at(p.x);
}

Vec3 room_center(int room) {
    if (room >= mainRooms) {
        const DeckRoom d = deck_room(room);
        Vec3 center = d.center;
        if (d.slot == 0)
            center.y += float(d.side) * kDeckHeight * .5f; // halfway up the stairs
        return center;
    }
    const float west = room ? gates[room - 1].x : -11.f, east = room < mainRooms - 1 ? gates[room].x : wingEnd;
    return {(west + east) * .5f, floorY, room ? -3.f : 0.f};
}

bool Decks::wingsDone(int room) const {
    const int branch = branch_index(room);
    return branch < 0 || ((solved >> (branch * rooms_per_junction)) & 255u) == 255u;
}

Vec3 elevator_position(int room) {
    const Vec3 offset = room == transferPump::lift_room ? Vec3{3.55f, -transferPump::travel, -7.47f} : Vec3{3, 0, -1};
    return deck_room(room).center + offset;
}

Vec3 device_position(int room, int key) {
    const DeckRoom d = deck_room(room);
    if (has_elevator(room) && key == 2)
        return d.center + Vec3{3, kBalconyHeight, -3.45f}; // on the balcony
    const float z = d.slot == 0 ? -6.7f * d.side : d.slot == 1 ? 3.8f * d.side : -4.2f * d.side;
    return d.center + Vec3{(key - 1) * 3.8f, 0, z};
}

int nearDevice(int room, Vec3 feet) {
    if (room < mainRooms)
        return -1;
    if (has_lift(room)) {
        // On the lift its call button wins, except at the top beside the balcony console.
        const Vec3 lift = elevator_position(room);
        const bool onLift = std::hypot(feet.x - lift.x, feet.z - lift.z) < 1.38f;
        const bool atBalconyConsole = has_elevator(room) && feet.y >= deck_room(room).base + 2.7f &&
                                      length(feet - device_position(room, 2)) <= kReach;
        if (onLift && !atBalconyConsole)
            return liftKey;
    }
    int best = -1;
    float nearest = kReach;
    for (int key = 0; key < deviceKeys; ++key) {
        const float distance = length(device_position(room, key) - feet);
        if (!floorInput(room, key) && distance < nearest) {
            best = key;
            nearest = distance;
        }
    }
    return best;
}

bool floorInput(int room, int key) {
    const int i = room - mainRooms;
    return (i == sideRoom::echoVault || i == sideRoom::trackScale || i == sideRoom::footfallCipher ||
            i == sideRoom::tidalAbacus) &&
           key < 2;
}

DeviceResult Decks::use(int room, int key) {
    if (room < mainRooms || room >= totalRooms || key < 0 || key > liftKey)
        return DeviceResult::idle;
    const int i = room - mainRooms;
    if (key == liftKey) {
        ascending[i] = !ascending[i];
        return DeviceResult::adjusted;
    }
    if (complete(room))
        return DeviceResult::idle;
    const auto result = operate(i, meters[i], key, pulsePhase(clock));
    if (result == DeviceResult::solved && room != transferPump::dock_room && room != lightWell::room &&
        room != mirrorPool::room)
        solved |= 1u << i;
    return result;
}

const Instrument &instrument(int room) {
    static constexpr Instrument table[annexCount]{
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
        {"TRACK SCALE",
         "FETCH BOTH SIPHON WEIGHTS. LEFT CARRIES TWICE THE RIGHT.",
         {"LEFT PAN", "RIGHT PAN", "CERTIFY"}},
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
        {"CAPILLARY RACK",
         "FEED THREE UNITS. THE FEED PUMP ALSO RETURNS FLUID FROM C TO A.",
         {"FEED", "A TO B", "B TO C"}},
        {"TIDAL ABACUS", "WALK +3 AND -1 PLATES TO MAKE SEVEN, THEN WEIGH.", {"PLUS 3", "MINUS 1", "WEIGH"}},
        {"FLIGHT RECORDER", "ARCHIVE THREE WORDS IN ORDER: 1:2, 2:0, 3:1.", {"LEFT", "RIGHT", "ARCHIVE"}},
    };
    return table[room - mainRooms];
}

bool rhythmic(int room) {
    int i = room - mainRooms;
    return i == sideRoom::zenithReader || i == sideRoom::echoVault || i == sideRoom::clockEscapement ||
           i == sideRoom::beaconLens;
}
std::string_view instrumentGoal(int room) {
    static constexpr std::string_view goals[]{
        "STOP THE ROTOR ON ITS FOURTH REVOLUTION.",
        "MATCH THE FILTERED LIGHT TO CYAN.",
        "THE TWO SHAFT COUNTS SUM TO SEVEN AND DIFFER BY THREE.",
        "MARK BOTH STELLAR TRANSITS, THEN OBSERVE FROM THE BALCONY.",
        "DELIVER A DRY SAMPLE OF TWO SALT CRYSTALS.",
        "RETURN THE ECHO ON THE BEAT WHERE IT WAS SENT.",
        "CLOSE THE OUTER CONTACTS WHILE THE CENTRE STAYS OPEN.",
        "SOUND THE HORN WITH A FULL, SEALED BELLOWS.",
        "RECOVER CATALOGUE ENTRY SIX.",
        "RELEASE THREE TEETH AT THE START OF A BAR.",
        "SECURE A FULL FROZEN SAMPLE IN THE CATCH.",
        "FOCUS THE LENS: APERTURE PLUS FOCUS IS FIVE; FOCUS LEADS BY ONE.",
        "BRING THE ISOLATED MANIFOLD TO WORKING PRESSURE.",
        "SEND A THREE-UNIT HEAD THROUGH THE SECOND LEG.",
        "FETCH SIX KG FROM THE SIPHON. BALANCE BOTH PANS, THEN CERTIFY.",
        "INSPECT A DOUBLE-FIRED, SINGLE-QUENCHED GLAZE.",
        "SET THE AXES A QUARTER TURN APART, WITH A LEADING.",
        "ADVANCE THE RATCHET THROUGH FOUR TEETH WITHOUT SLIPPING.",
        "READ THE LAMPS, THEN REPEAT THEIR CYCLE.",
        "LATCH THE OUTER HATCH UNDER THREE UNITS OF VACUUM.",
        "EJECT A TABLET OF THREE INDIVIDUALLY PRESSED LAYERS.",
        "MIX ADJACENT FREQUENCIES THAT TOTAL SEVEN. THE HIGH BAND LEADS.",
        "CROSS ZERO FROM NEGATIVE CHARGE AND STABILISE AT PLUS TWO.",
        "TRANSMIT FROM A GROUNDED, TWO-SECTION MAST.",
        "AFTER A LAP, ALIGN BOTH MOONS AT POSITION ONE.",
        "WALK A FOUR-STEP PALINDROME BEGINNING ON THE OUTER PLATE.",
        "SEPARATE TWO LIGHT FRACTIONS BEFORE COLLECTING THE HEAVY FRACTION.",
        "OBSERVE THE BEACON BETWEEN THE SECOND AND FOURTH BEATS.",
        "WEAVE THREE PASSES UNDER THREE UNITS OF TENSION.",
        "DISTRIBUTE ONE RESERVOIR EQUALLY ACROSS THE THREE TUBES.",
        "BRING THE SCALE TO SEVEN USING THE TWO PRESSURE PLATES.",
        "ARCHIVE THE THREE WORDS LOGGED BY THE INSTRUMENTS ON THIS DECK.",
    };
    static_assert(std::size(goals) == annexCount);
    return goals[room - mainRooms];
}
std::string instrumentReadout(int room, Reading value, int beat) {
    static constexpr std::string_view names[][3]{
        {"REVOLUTIONS"},
        {"RED", "GREEN", "BLUE"},
        {"DRIVE", "DRIVEN", "GEAR"},
        {"WEST LOCK", "EAST LOCK"},
        {"BRINE", "CRYSTALS"},
        {"ECHO BEAT"},
        {"LEFT", "CENTRE", "RIGHT"},
        {"INTAKE OPEN", "AIR"},
        {"CARD"},
        {"TEETH"},
        {"SAMPLE", "FROZEN"},
        {"APERTURE", "FOCUS"},
        {"SEALED", "PRESSURE"},
        {"HEAD", "RECEIVER"},
        {"LEFT MASS", "RIGHT MASS"},
        {"HEAT", "QUENCHED"},
        {"AXIS A", "AXIS B"},
        {"TEETH"},
        {"RECORDED"},
        {"INNER SEALED", "VACUUM"},
        {"LOOSE", "", "PRESSED"},
        {"LOW", "HIGH"},
        {"REVERSED", "CHARGE", "PRIMED"},
        {"SECTIONS", "EARTHED"},
        {"FAST MOON", "SLOW MOON", "LAPPED"},
        {"FOOTSTEPS"},
        {"LIGHT FRACTIONS"},
        {"SHUTTER"},
        {"TENSION", "PASSES"},
        {"TUBE A", "TUBE B", "TUBE C"},
        {"WEIGHT"},
        {"LEFT", "RIGHT", "WORDS LOGGED"},
    };
    static_assert(std::size(names) == annexCount);
    std::string result;
    int values[]{value.a, value.b, value.c};
    for (int i = 0; i < 3; ++i) {
        auto name = names[room - mainRooms][i];
        if (!name.empty())
            result += std::format("{}{} {}", result.empty() ? "" : "   ", name, values[i]);
    }
    if (rhythmic(room))
        result += std::format("   BEAT {}/4", beat + 1);
    return result;
}

DeviceResult operate(int index, Reading &v, int k, int phase) {
    const auto submit = [](bool ok) { return ok ? DeviceResult::solved : DeviceResult::rejected; };
    const auto advance = [](bool done) { return done ? DeviceResult::solved : DeviceResult::adjusted; };
    const Reading before = v;
    int &a = v.a;
    int &b = v.b;
    int &c = v.c;
    switch (index) {
    case sideRoom::dynamoBrake: // a: revolutions. Crank to four, then brake.
        if (k == 0)
            a = (a + 1) % 7;
        else if (k == 1)
            return submit(a == 4);
        else
            a = 0;
        break;
    case sideRoom::spectralMixer: // a, b, c: red, green and blue filters. Cyan is green and blue.
        if (k == 0)
            a ^= 1;
        else if (k == 1)
            b ^= 1;
        else
            c ^= 1;
        return advance(!a && b && c);
    case sideRoom::differential: // a: drive shaft, b: driven shaft, c: gear engaged. The driven shaft only follows in
                                 // gear.
        if (k == 0) {
            a = (a + 1) % 7;
            b = (b + c) % 5;
        } else if (k == 1)
            c ^= 1;
        else
            return submit(a == 5 && b == 2);
        break;
    case sideRoom::zenithReader: // a, b: the west and east stars were marked on their beats.
        if (k == 0) {
            a = phase == 0;
            return a ? DeviceResult::adjusted : DeviceResult::rejected;
        } else if (k == 1) {
            b = phase == 2;
            return b ? DeviceResult::adjusted : DeviceResult::rejected;
        } else
            return submit(a && b);
        break;
    case sideRoom::saltSeparator: // a: brine, b: dry crystals. Heating turns one brine into one crystal.
        if (k == 0) {
            a = std::min(4, a + 1);
        } else if (k == 1 && a) {
            --a;
            b = std::min(4, b + 1);
        } else if (k == 2) {
            a = 0;
            if (b == 2)
                return DeviceResult::solved;
            b = 0; // a spoilt batch is poured away with the brine
            return DeviceResult::rejected;
        }
        break;
    case sideRoom::echoVault: // a: beat of the pulse + 1. The echo has to be received on the same beat.
        if (k == 0) {
            a = phase + 1;
        } else if (k == 1)
            return submit(a == phase + 1);
        else
            a = 0;
        break;
    case sideRoom::relayLoom: // a, b, c: contacts. The outer pair has to stay closed alone.
        if (k == 0) {
            a ^= 1;
            b ^= 1;
        } else if (k == 1) {
            b ^= 1;
            c ^= 1;
        } else
            v = {b, c, a};
        return advance(a && !b && c);
    case sideRoom::bellowsLoft: // a: inlet open, b: strokes. Three strokes, close the inlet, sound the horn.
        if (k == 0)
            a ^= 1;
        else if (k == 1 && a)
            b = std::min(3, b + 1);
        else if (k == 2)
            return submit(!a && b == 3);
        break;
    case sideRoom::binaryIndex: // a: the number set on three binary switches.
        a ^= 1 << k;
        return advance(a == 6);
    case sideRoom::clockEscapement: // a: teeth wound. Release three teeth on the first beat.
        if (k == 0)
            a = (a + 1) % 5;
        else if (k == 1)
            a = std::max(0, a - 1);
        else
            return submit(a == 3 && phase == 0);
        break;
    case sideRoom::cryostat: // a: sample portions, b: frozen. Only a full sample of two freezes.
        if (k == 0 && !b)
            a = std::min(2, a + 1);
        else if (k == 1) {
            b = a == 2;
            if (!b)
                return DeviceResult::rejected;
        } else if (k == 2)
            return submit(b == 1);
        break;
    case sideRoom::lensTower: // a: aperture, b: focus.
        if (k == 0)
            a = (a + 1) % 4;
        else if (k == 1)
            b = (b + 1) % 5;
        else
            return submit(a == 2 && b == 3);
        break;
    case sideRoom::airManifold: // a: leak sealed, b: pressure. Pumping into an open leak loses everything.
        if (k == 0)
            a ^= 1;
        else if (k == 1) {
            if (!a) {
                b = 0;
                return DeviceResult::rejected;
            }
            b = std::min(3, b + 1);
        } else
            b = 0;
        return advance(a && b == 3);
    case sideRoom::siphon: // a: head in the first leg, b: volume carried over. The siphon starts at a head of three.
        if (k == 0)
            a = (a + 1) % 5;
        else if (k == 1 && a >= 3) {
            b = a;
            a = 0;
        } else if (k == 2) {
            if (b == 3)
                return DeviceResult::solved;
            b = 0;
            return DeviceResult::rejected;
        }
        break;
    case sideRoom::trackScale: // Registers are live readings from the physical pans.
        return k == 2 ? submit(a == 4 && b == 2) : DeviceResult::idle;
    case sideRoom::kilnGallery: // a: heat cycles, b: quenched after exactly two of them.
        if (k == 0) {
            a = std::min(3, a + 1);
            b = 0;
        } else if (k == 1) {
            b = a == 2;
            a = 0;
        } else
            return submit(b == 1);
        break;
    case sideRoom::polarizer: // a, b: the two axes in quarter turns; A has to lead B by one.
        if (k == 0)
            a = (a + 1) % 4;
        else if (k == 1)
            b = (b + 1) % 4;
        else
            return submit(((a - b + 4) % 4) == 1);
        break;
    case sideRoom::ratchet: // a: teeth advanced. The pawls have to alternate, left first.
        if (k == 2)
            a = 0;
        else if (k == a % 2)
            ++a;
        else {
            a = 0;
            return DeviceResult::rejected;
        }
        return advance(a == 4);
    case sideRoom::lensMemory: { // a: lamps repeated so far, in the order they pulse.
        constexpr int order[]{2, 0, 1};
        if (k != order[a]) {
            a = 0;
            return DeviceResult::rejected;
        }
        ++a;
        if (a == 3) {
            a = 0;
            return DeviceResult::solved;
        }
        break;
    }
    case sideRoom::vacuumLock: // a: inner hatch sealed, b: vacuum. Opening the inner hatch lets the air back in.
        if (k == 0) {
            a ^= 1;
            if (!a)
                b = 0;
        } else if (k == 2)
            b = a ? std::min(4, b + 1) : 0;
        else {
            if (a && b == 3)
                return DeviceResult::solved;
            b = 0;
            return DeviceResult::rejected;
        }
        break;
    case sideRoom::sedimentPress: // a: loose layers, c: pressed layers. Only a single loose layer compacts.
        if (k == 0)
            a = std::min(2, a + 1);
        else if (k == 1) {
            if (a != 1) {
                a = c = 0;
                return DeviceResult::rejected;
            }
            c = std::min(4, c + 1);
            a = 0;
        } else {
            if (a == 0 && c == 3)
                return DeviceResult::solved;
            a = c = 0;
            return DeviceResult::rejected;
        }
        break;
    case sideRoom::carrierWave: // a: low dial, b: high dial; the low dial drags the high one along by two.
        if (k == 0) {
            a = (a + 1) % 5;
            b = (b + 2) % 6;
        } else if (k == 1)
            b = (b + 1) % 6;
        else
            return submit(a == 3 && b == 4);
        break;
    case sideRoom::fluxInverter: // a: polarity reversed, b: charge, c: the negative pole has been charged.
        if (k == 0) {
            b = std::clamp(b + (a ? 1 : -1), -3, 3);
            if (b <= -1)
                c = 1;
        } else if (k == 1)
            a ^= 1;
        else
            b = 0;
        return advance(c && b == 2);
    case sideRoom::aerialMast: // a: sections extended, b: earthed at two sections.
        if (k == 0)
            a = (a + 1) % 4;
        else if (k == 1)
            b = a == 2;
        else
            return submit(a == 2 && b);
        break;
    case sideRoom::orrery: { // a: fast moon on 3 positions, b: slow moon on 5, c: the fast moon has lapped.
        if (k == 2)
            return submit(a == 1 && b == 1 && c);
        const int delta = k == 0 ? 1 : -1;
        const int next = (a + delta + 3) % 3;
        if (next < a && delta > 0)
            c = 1;
        a = next;
        b = (b + delta + 5) % 5;
        break;
    }
    case sideRoom::footfallCipher: { // a: plates of the palindrome walked so far.
        constexpr int order[]{0, 1, 1, 0};
        if (k == 2)
            a = 0;
        else if (k == order[a])
            ++a;
        else {
            a = 0;
            return DeviceResult::rejected;
        }
        if (a == 4) {
            a = 0;
            return DeviceResult::solved;
        }
        break;
    }
    case sideRoom::gasChromatograph: // a: light samples passed. The heavy fraction follows exactly two.
        if (k == 0)
            a = (a + 1) % 4;
        else if (k == 1) {
            if (a == 2)
                return DeviceResult::solved;
            a = 0;
            return DeviceResult::rejected;
        } else
            a = 0;
        break;
    case sideRoom::beaconLens: // a: shutter opened on beat two. The plate is taken on beat four.
        if (k == 0) {
            a = phase == 1;
            return a ? DeviceResult::adjusted : DeviceResult::rejected;
        } else if (k == 1)
            a = 0;
        else
            return submit(a && phase == 3);
        break;
    case sideRoom::loomTension: // a: warp tension, b: passes woven at tension three.
        if (k == 0)
            a = (a + 1) % 5;
        else if (k == 1)
            b = a == 3 ? b + 1 : 0;
        else
            b = 0;
        return advance(b == 3);
    case sideRoom::capillaryRack: // a, b, c: tubes. One unit moves at a time; each tube has to hold one.
        // The reservoir supplies three units. Once full, the feed pump returns fluid from C to A.
        if (k == 0 && a + b + c < 3)
            ++a;
        else if (k == 0 && c) {
            --c;
            ++a;
        } else if (k == 1 && a) {
            --a;
            ++b;
        } else if (k == 2 && b) {
            --b;
            ++c;
        } else
            return DeviceResult::rejected;
        return advance(a == 1 && b == 1 && c == 1);
    case sideRoom::tidalAbacus: // a: weight on the abacus.
        if (k == 0)
            a = (a + 3) % 12;
        else if (k == 1)
            a = std::max(0, a - 1);
        else
            return submit(a == 7);
        break;
    case sideRoom::flightRecorder: // a, b: registers, c: words archived. Word n is a = n, b = (n + 1) mod 3.
        if (k == 0)
            a = (a + 1) % 4;
        else if (k == 1)
            b = (b + 1) % 3;
        else {
            if (a == c + 1 && b == (c + 2) % 3) {
                if (++c == 3)
                    return DeviceResult::solved;
            } else {
                c = 0;
                return DeviceResult::rejected;
            }
        }
        break;
    }
    if (before == v &&
        ((index == sideRoom::saltSeparator && k == 1) || (index == sideRoom::bellowsLoft && k == 1 && !a) ||
         (index == sideRoom::siphon && k == 1 && a < 3) || (index == sideRoom::loomTension && k == 1 && a != 3)))
        return DeviceResult::rejected;
    return before == v ? DeviceResult::idle : DeviceResult::adjusted;
}
