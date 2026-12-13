// extras.cpp: features ported by idea (not code) from other trainers' feature lists, on natives Kerosene already has.
//   Player                 damage proofs, vitals, never drown, clean up, super jump, seatbelt, gravity
//   Vehicle > Options      engine, doors, locks, lights, siren, handling, auto-drive, car hop
//   World > Bookmarks      forward teleport, nearest / last vehicle, sky dive, auto-teleport to waypoint
//   NPCs > Inspector       orders, chaos, cuffs and arms for the peds and vehicles around you
// Old path (kerosene.h, natives directly). Rows whose natives are not confirmed in GTA VI carry the EXP badge.
#include "kerosene.h"

namespace extras {
namespace {
struct State {
    bool bulletProof = false, fireProof = false, explosionProof = false, meleeProof = false, collisionProof = false;
    bool neverDrown = false, superJump = false, fullVitals = false, seatbelt = false, noGravity = false;
    bool leftInd = false, rightInd = false, highBeams = false, mutedSiren = false, superBrake = false, carNoGravity = false,
         burnout = false;
    bool autoWaypoint = false;
    int lights = 0;  // 0 game decides, 1 off, 2 on
    float jumpHeight = 10.f;  // Super Jump, metres
} S;

// SET_ENTITY_PROOFS takes one bit set. The bits follow the RAGE order (bullet, fire, explosion, collision, melee);
// unconfirmed in GTA VI, so these rows are EXP.
int proofBits() {
    return (S.bulletProof ? 1 : 0) | (S.fireProof ? 2 : 0) | (S.explosionProof ? 4 : 0) | (S.collisionProof ? 8 : 0) |
           (S.meleeProof ? 16 : 0);
}
int g_lastBits = -1;
Vehicle g_lastVehicle{};
Vector3 g_lastWaypoint{};
bool g_hadWaypoint = false;

Vehicle myVehicleOrSay() {
    Vehicle v = game::vehicle();
    if (!game::exists(v)) util::notify("Get in a vehicle first");
    return v;
}
// The peds within 25 m (never you or your bodyguards).
template <class F> void eachPed(const char* done, F fn) {
    int n = 0;
    for (const Ped& p : game::nearbyPeds(25.f, 40))
        if (game::exists(p) && !bodyguards::isBodyguard(p)) { fn(p); ++n; }
    util::notify("%s: %d %s", done, n, n == 1 ? "ped" : "peds");
}
// The vehicles within 40 m (never the one you're in).
template <class F> void eachVehicle(const char* done, F fn) {
    const Vehicle mine = game::vehicle();
    int n = 0;
    for (const Vehicle& v : game::nearbyVehicles(40.f, 30)) {
        if (!game::exists(v) || (game::exists(mine) && v == mine)) continue;
        fn(v);
        ++n;
    }
    util::notify("%s: %d %s", done, n, n == 1 ? "vehicle" : "vehicles");
}
void launch(Entity e, float up) {
    ENTITY::APPLY_FORCE_TO_ENTITY(e, 1, game::vec(0.f, 0.f, up), game::vec(0.f, 0.f, 0.f), 0, false, true, true, false, true);
}
}  // namespace

// ---- Player ----
void proofsRow(ui::Menu& m) {
    m.multi("Immune To", {{"Bullets", &S.bulletProof, "Bullets don't hurt you. Kept on every half second."},
                              {"Fire", &S.fireProof, "Fire doesn't hurt you."},
                              {"Explosions", &S.explosionProof, "Explosions don't hurt you."},
                              {"Melee", &S.meleeProof, "Punches and melee weapons don't hurt you."},
                              {"Crashes & Falls", &S.collisionProof, "Crashes and falls don't hurt you."}},
            "What can't hurt you: bullets, fire, explosions, melee, crashes and falls. God Mode covers them all.").exp();
}
void jumpRow(ui::Menu& m) {
    m.toggle("Super Jump", &S.superJump, "Your jumps go this high and you land without getting hurt. Left / Right set about how "
             "high, in metres.")
        .with(&S.jumpHeight, 2.f, 50.f, 1.f, "%.0f m").exp();
}
ui::Menu::Opt vitalsOpt() {
    return {"Vitals", &S.fullVitals, "Hunger, tiredness and the other vitals stay full (topped up twice a second)."};
}
std::vector<ui::Menu::Opt> bodyOpts() {
    return {{"Never Drown", &S.neverDrown, "Stay under water as long as you like."},
            {"Seatbelt", &S.seatbelt, "You don't fly off bikes or through the windscreen in a crash.", [] {
                PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(game::me(), S.seatbelt ? 1 : 0);
            }, true},
            {"No Gravity", &S.noGravity, "You float: jump and you drift up.", [] {
                PED::SET_PED_GRAVITY(game::me(), !S.noGravity);
            }, true}};
}
std::vector<ui::Menu::Act> playerActs() {
    return {{"Clean Up", "Washes off blood and sweat and makes you dry.", [] {
                const Ped me = game::me();
                PED::CLEAR_PED_BLOOD_DAMAGE(me);
                PED::CLEAR_PED_WETNESS(me);
                PED::SET_PED_SWEAT(me, 0.f);
                util::notify("Cleaned up");
            }},
            {"Max All Skills", "Sets your character's attribute ranks (strength, stamina and the rest) to the top.", [] {
                const Ped me = game::me();
                for (int a = 0; a < 8; ++a) ATTRIBUTE::SET_ATTRIBUTE_BASE_RANK(me, a, 100);
                util::notify("Skills maxed");
            }, true}};
}

// ---- Vehicle > Options ----
void carHop() {
    Vehicle v = myVehicleOrSay();
    if (game::exists(v)) launch(v, 7.f);
}
void wash() {
    Vehicle v = myVehicleOrSay();
    if (!game::exists(v)) return;
    VEHICLE::SET_VEHICLE_DIRT_LEVEL(v, 0.f);
    util::notify("Washed");
}
void controlRows(ui::Menu& m) {
    static const std::vector<std::string> lightOpts = {"Game Decides", "Off", "On"};
    m.acts("Engine & Doors", {
                {"Engine On / Off", "Starts or stops the engine of the vehicle you're in.", [] {
                    Vehicle v = myVehicleOrSay();
                    if (!game::exists(v)) return;
                    static bool on = true;
                    on = !on;
                    VEHICLE::SET_VEHICLE_ENGINE_ON(v, on, true, true);
                    util::notify(on ? "Engine on" : "Engine off");
                }},
                {"Open All Doors", "Every door, the hood and the trunk.", [] {
                    Vehicle v = myVehicleOrSay();
                    if (!game::exists(v)) return;
                    for (int d = 0; d < 6; ++d) VEHICLE::SET_VEHICLE_DOOR_OPEN(v, d, false, false);
                    util::notify("Doors open");
                }},
                {"Close All Doors", "Shuts everything.", [] {
                    Vehicle v = myVehicleOrSay();
                    if (!game::exists(v)) return;
                    VEHICLE::SET_VEHICLE_DOORS_SHUT(v, false);
                    util::notify("Doors shut");
                }},
                {"Open Hood", "Just the hood.", [] {
                    Vehicle v = myVehicleOrSay();
                    if (game::exists(v)) VEHICLE::SET_VEHICLE_DOOR_OPEN(v, 4, false, false);
                }},
                {"Open Trunk", "Just the trunk.", [] {
                    Vehicle v = myVehicleOrSay();
                    if (game::exists(v)) VEHICLE::SET_VEHICLE_DOOR_OPEN(v, 5, false, false);
                }},
                {"Rip Off All Doors", "Every door, the hood and the trunk fall off.", [] {
                    Vehicle v = myVehicleOrSay();
                    if (!game::exists(v)) return;
                    for (int d = 0; d < 6; ++d) VEHICLE::SET_VEHICLE_DOOR_BROKEN(v, d, false);
                    util::notify("Doors gone");
                }},
                {"Lock Doors", "Nobody gets in (or out).", [] {
                    Vehicle v = myVehicleOrSay();
                    if (!game::exists(v)) return;
                    VEHICLE::SET_VEHICLE_DOORS_LOCKED(v, 2);
                    util::notify("Locked");
                }},
                {"Unlock Doors", "Anyone can get in again.", [] {
                    Vehicle v = myVehicleOrSay();
                    if (!game::exists(v)) return;
                    VEHICLE::SET_VEHICLE_DOORS_LOCKED(v, 1);
                    util::notify("Unlocked");
                }}},
            "Start or stop the engine; open, shut, lock or rip off the doors.")
        .list("Headlights", &S.lights, lightOpts, "Off, on, or left to the game.", [] {
            Vehicle v = myVehicleOrSay();
            if (game::exists(v)) VEHICLE::SET_VEHICLE_LIGHTS(v, S.lights == 0 ? 0 : S.lights == 1 ? 1 : 2);
        })
        .multi("Lights & Siren", {
                {"High Beams", &S.highBeams, "Full beam headlights.", [] {
                    Vehicle v = myVehicleOrSay();
                    if (game::exists(v)) VEHICLE::SET_VEHICLE_FULLBEAM(v, S.highBeams);
                }},
                {"Left Indicator", &S.leftInd, "Blinks the left indicator.", [] {
                    Vehicle v = myVehicleOrSay();
                    if (game::exists(v)) VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(v, true, S.leftInd);
                }},
                {"Right Indicator", &S.rightInd, "Blinks the right indicator.", [] {
                    Vehicle v = myVehicleOrSay();
                    if (game::exists(v)) VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(v, false, S.rightInd);
                }},
                {"Mute Siren", &S.mutedSiren, "Emergency lights without the noise.", [] {
                    Vehicle v = myVehicleOrSay();
                    if (game::exists(v)) VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(v, S.mutedSiren);
                }, true}},
            "High beams, indicators, and emergency lights without the noise.")
        .multi("Tricks", {
                {"Super Brake", &S.superBrake, "Holding S stops you in a car length."},
                {"Burnout", &S.burnout, "The rear wheels spin on the spot.", [] {
                    Vehicle v = myVehicleOrSay();
                    if (game::exists(v)) VEHICLE::SET_VEHICLE_BURNOUT(v, S.burnout);
                }},
                {"No Gravity", &S.carNoGravity, "Your vehicle floats off the ground.", [] {
                    Vehicle v = myVehicleOrSay();
                    if (game::exists(v)) VEHICLE::SET_VEHICLE_GRAVITY(v, !S.carNoGravity);
                }}},
            "Brakes that stop you in a car length, burnouts on the spot, and a car that floats.").exp()
        .acts("Auto-Drive", {
                {"To Waypoint", "You sit back; your character drives to the waypoint and obeys traffic.", [] {
                    Vehicle v = myVehicleOrSay();
                    if (!game::exists(v)) return;
                    if (!HUD::IS_WAYPOINT_ACTIVE()) return util::notify("No waypoint set");
                    const Vector3 to = MAP::_GET_WAYPOINT_COORDS();
                    TASK::TASK_VEHICLE_DRIVE_TO_COORD(game::me(), v, to, 25.f, 0, 0, 786603, 6.f, 0.f);
                    util::notify("Driving to the waypoint");
                }, true},
                {"Cruise Around", "Your character drives around the map on their own.", [] {
                    Vehicle v = myVehicleOrSay();
                    if (!game::exists(v)) return;
                    TASK::TASK_VEHICLE_DRIVE_WANDER(game::me(), v, 20.f, 786603, false);
                    util::notify("Cruising");
                }, true},
                {"Stop", "You take the wheel again.", [] {
                    TASK::CLEAR_PED_TASKS(game::me(), true, true);
                    util::notify("You're driving");
                }}},
            "Your character drives: to the waypoint, or around the map.");
}

// ---- World > Bookmarks ----
void addTeleportRows(ui::Menu& m) {
    m.acts("Into a Vehicle", {
                {"Nearest", "Puts you in the driver's seat of the closest vehicle (its driver gets out).", [] {
                    for (const Vehicle& v : game::nearbyVehicles(40.f, 8)) {
                        if (!game::exists(v)) continue;
                        PED::SET_PED_INTO_VEHICLE(game::me(), v, -1);
                        return util::notify("In the nearest vehicle");
                    }
                    util::notify("No vehicle nearby");
                }},
                {"As Passenger", "Rides along in the front passenger seat of the closest vehicle.", [] {
                    for (const Vehicle& v : game::nearbyVehicles(40.f, 8)) {
                        if (!game::exists(v)) continue;
                        PED::SET_PED_INTO_VEHICLE(game::me(), v, 0);
                        return util::notify("Riding along");
                    }
                    util::notify("No vehicle nearby");
                }},
                {"Your Last Vehicle", "Puts you back behind the wheel of the last vehicle you drove, wherever it is.", [] {
                    if (!game::exists(g_lastVehicle)) return util::notify("No last vehicle");
                    bookmarks::rememberSpot();
                    PED::SET_PED_INTO_VEHICLE(game::me(), g_lastVehicle, -1);
                    util::notify("Back in your vehicle");
                }}},
            "Puts you in the closest vehicle, or back in the last one you drove.")
        .acts("Quick Moves", {
                {"Forward 5 m", "Steps you five metres ahead (with your vehicle when you drive).", [] {
                    Entity e = game::mover();
                    bookmarks::rememberSpot();
                    game::teleport(e, game::offset(e, 0.f, 5.f, 0.f));
                }},
                {"Sky Dive", "Up 500 m above where you are, ready to dive.", [] {
                    const Ped me = game::me();
                    bookmarks::rememberSpot();
                    game::teleport(me, game::offset(me, 0.f, 0.f, 500.f));
                    TASK::TASK_SKY_DIVE(me, true);
                }, true}},
            "Five metres ahead, or 500 m up.")
        .toggle("Auto-Teleport to Waypoint", &S.autoWaypoint, "Set a waypoint on the map and you're there.");
}

// ---- NPCs > Inspector: everyone around you ----
void nearbyRows(ui::Menu& m) {
    m.section("Everyone Within 25 m")
        .acts("Order Them", {
                {"Hands Up", "Everyone within 25 m puts their hands up.", [] {
                    eachPed("Hands up", [](Ped p) { TASK::TASK_HANDS_UP(p, 10000, game::me(), -1, 0); });
                }, true},
                {"Cower", "They crouch and cover their heads.", [] {
                    eachPed("Cowering", [](Ped p) { TASK::TASK_COWER(p, 10000, game::me(), 0); });
                }, true},
                {"Follow Me", "They walk after you.", [] {
                    eachPed("Following", [](Ped p) {
                        TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY(p, game::me(), game::vec(0.f, -2.f, 0.f), 2.f, -1, 1.f, true, false, false, false, false);
                    });
                }, true},
                {"Attack Me", "Everyone around turns on you.", [] {
                    eachPed("Attacking you", [](Ped p) { TASK::TASK_COMBAT_PED(p, game::me(), 0, 0, 0, 0); });
                }, true},
                {"Brawl", "Each of them attacks the next one.", [] {
                    std::vector<Ped> list;
                    for (const Ped& p : game::nearbyPeds(25.f, 40))
                        if (game::exists(p) && !bodyguards::isBodyguard(p)) list.push_back(p);
                    for (size_t i = 0; i + 1 < list.size(); i += 2) {
                        TASK::TASK_COMBAT_PED(list[i], list[i + 1], 0, 0, 0, 0);
                        TASK::TASK_COMBAT_PED(list[i + 1], list[i], 0, 0, 0, 0);
                    }
                    util::notify("Brawl: %zu peds", list.size());
                }, true},
                {"Wander Off", "They go about their day somewhere else.", [] {
                    eachPed("Wandering off", [](Ped p) { TASK::TASK_WANDER_STANDARD(p, 10.f, 10); });
                }},
                {"Calm Down", "Clears what they're doing: fights, fleeing, hands up.", [] {
                    eachPed("Calmed", [](Ped p) { TASK::CLEAR_PED_TASKS(p, true, true); });
                }}},
            "What everyone within 25 m does (never your bodyguards).")
        .acts("Arm or Cuff", {
                {"Arm", "Gives everyone within 25 m the game's rifle loadout.", [] {
                    eachPed("Armed", [](Ped p) { game::giveWeaponSet(p, 1); });
                }},
                {"Cuff", "Everyone within 25 m gets handcuffed.", [] {
                    eachPed("Cuffed", [](Ped p) { TASK::CUFF_PED(p); });
                }, true},
                {"Uncuff", "Takes the handcuffs off again.", [] {
                    eachPed("Uncuffed", [](Ped p) { TASK::UNCUFF_PED(p); });
                }, true}},
            "Hands everyone within 25 m a rifle, or handcuffs them.")
        .acts("Chaos", {
                {"Freeze", "Everyone stops dead where they stand.", [] {
                    eachPed("Frozen", [](Ped p) { ENTITY::FREEZE_ENTITY_POSITION(p, true); });
                }},
                {"Unfreeze", "They can move again.", [] {
                    eachPed("Unfrozen", [](Ped p) { ENTITY::FREEZE_ENTITY_POSITION(p, false); });
                }},
                {"Launch", "Sends everyone around flying.", [] {
                    eachPed("Launched", [](Ped p) { launch(p, 25.f); });
                }, true},
                {"Set On Fire", "Sets everyone within 25 m alight.", [] {
                    eachPed("On fire", [](Ped p) { FIRE::START_ENTITY_FIRE(p, 1.f, 0, 0); });
                }, true},
                {"Explode", "An explosion on each of them (you're far enough away at 25 m, mostly).", [] {
                    eachPed("Exploded", [](Ped p) { FIRE::ADD_EXPLOSION(game::coords(p), 2, 1.f, true, false, 0.5f); });
                }, true},
                {"Kill", "Everyone within 25 m drops dead.", [] {
                    eachPed("Killed", [](Ped p) { ENTITY::SET_ENTITY_HEALTH(p, 0, Entity{}, false, false); });
                }},
                {"Revive", "Brings the dead around you back.", [] {
                    eachPed("Revived", [](Ped p) { PED::RESURRECT_PED(p); });
                }, true}},
            "Freeze, launch, burn, explode, kill or revive everyone within 25 m.")
        .acts("Nearby Vehicles", {
                {"Freeze", "Every vehicle within 40 m stops dead (not yours).", [] {
                    eachVehicle("Frozen", [](Vehicle v) { ENTITY::FREEZE_ENTITY_POSITION(v, true); });
                }},
                {"Unfreeze", "They can move again.", [] {
                    eachVehicle("Unfrozen", [](Vehicle v) { ENTITY::FREEZE_ENTITY_POSITION(v, false); });
                }},
                {"Launch", "Throws every vehicle around into the air.", [] {
                    eachVehicle("Launched", [](Vehicle v) { launch(v, 15.f); });
                }, true},
                {"Explode", "Blows up every vehicle within 40 m (not yours).", [] {
                    eachVehicle("Exploded", [](Vehicle v) { VEHICLE::EXPLODE_VEHICLE(v, true, false, Entity{}); });
                }}},
            "Every vehicle within 40 m, not yours.");
}

// Turn Everything Off / Unload: the options that keep acting on you.
void reset() {
    player::superJumpTick(game::me(), false, 2.f, 0.f);
    S.superJump = false;
}

void tick(double now) {
    static double next = 0;
    const Ped me = game::me();
    if (!game::exists(me)) return;
    const Vehicle car = game::vehicle();
    if (game::exists(car) && game::driverSeat()) g_lastVehicle = car;
    // re-applied twice a second, because missions and the game's scripts reset them
    if (now >= next) {
        next = now + 0.5;
        const int bits = proofBits();
        if (bits || g_lastBits > 0) ENTITY::SET_ENTITY_PROOFS(me, bits, false);
        g_lastBits = bits;
        if (S.neverDrown) PED::SET_PED_MAX_TIME_UNDERWATER(me, 99999.f);
        if (S.fullVitals)
            for (int i = 0; i < 6; ++i) {
                const float mx = PED::VI_GET_PED_VITAL_MAX(me, i);
                if (mx > 0) PED::VI_SET_PED_VITAL(me, mx, i);
            }
        if (S.seatbelt) PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(me, 1);
        // Auto-Teleport to Waypoint: a new or moved waypoint takes you there
        const bool has = HUD::IS_WAYPOINT_ACTIVE();
        if (S.autoWaypoint && has && !teleport::busy()) {
            const Vector3 w = MAP::_GET_WAYPOINT_COORDS();
            if (!g_hadWaypoint || game::dist(w, g_lastWaypoint) > 2.f) {
                teleport::Request r;
                r.to = w;
                r.mode = teleport::Mode::Ground;
                r.label = "the waypoint";
                teleport::go(r);
            }
            g_lastWaypoint = w;
        }
        g_hadWaypoint = has;
    }
    static double lastJump = 0;
    player::superJumpTick(me, S.superJump, S.jumpHeight, lastJump > 0 ? float(now - lastJump) : 0.f);
    lastJump = now;
    // Super Brake: only while rolling forwards (the move since last frame points the way the car faces), so S still reverses
    static Vector3 prev{};
    if (game::exists(car)) {
        const Vector3 pos = game::coords(car);
        if (S.superBrake && game::driverSeat() && ui::keyDown('S') && !ui::isOpen()) {
            const Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(car);
            const float along = (pos.x - prev.x) * f.x + (pos.y - prev.y) * f.y;
            const float sp = ENTITY::GET_ENTITY_SPEED(car);
            if (along > 0.f && sp > 1.f) VEHICLE::SET_VEHICLE_FORWARD_SPEED(car, sp * 0.85f, false);
        }
        prev = pos;
    }
}
}  // namespace extras
