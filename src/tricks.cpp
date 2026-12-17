// VICE: options of VICE's own, after ideas in other story-mode menus' updates (WorkshopVI, palmline, WorldSmith, VImenu,
// GTM and Menyoo; ideas and native hashes only, no code of theirs).
//   Player: Jetpack, Rewind Time.          Vehicle: Flying Car, Announce (0-100, braking, jumps).
//   Weapons: Slow Motion while aiming and on a kill.  World: how long a day takes, waves, flood, cutscenes and retries.
//   Visuals: Hide Game HUD, Thermal Vision.
//   0.12.1: Prone, Auto-Walk, Portals, Time Follows You, Drive on Water, tyres / alarm / radio, Flashmob.
#include "kerosene.h"

#include <algorithm>
#include <cmath>
#include <deque>

namespace tricks {
namespace {
// GET_ENTITY_SPEED_VECTOR in world space, as vehicles.cpp reads it.
Vector3 velocity(const Entity& e) { return vh::invoke<Vector3>(0x95BE623A0D24F67Eull, e, FALSE); }
float axis(SHORT v) { return std::abs(int(v)) < 8000 ? 0.f : float(v) / 32767.f; }
float unit(float v) { return std::max(-1.f, std::min(1.f, v)); }
bool taken() { return noclip::active() || freecam::active() || teleport::busy(); }

// What you hold: forward, sideways and up, from WASD or a pad. `car`: the triggers drive, and A / X are up / down.
struct Wish { float fwd = 0, side = 0, up = 0; bool fast = false; };
Wish wish(bool car) {
    Wish w;
    if (!ui::textInputActive()) {
        w.fwd = (ui::keyDown('W') ? 1.f : 0.f) - (ui::keyDown('S') ? 1.f : 0.f);
        w.side = (ui::keyDown('D') ? 1.f : 0.f) - (ui::keyDown('A') ? 1.f : 0.f);
        w.up = (ui::keyDown(car ? VK_SHIFT : VK_SPACE) ? 1.f : 0.f) - (ui::keyDown(VK_CONTROL) ? 1.f : 0.f);
        w.fast = !car && ui::keyDown(VK_SHIFT);
    }
    util::Pad pad;
    if (!ui::isOpen() && util::padState(&pad)) {
        w.side += axis(pad.lx);
        w.fwd += car ? float(pad.rightTrigger - pad.leftTrigger) / 255.f : axis(pad.ly);
        w.up += ((pad.buttons & 0x1000) ? 1.f : 0.f) - ((pad.buttons & (car ? 0x4000 : 0x2000)) ? 1.f : 0.f);
    }
    w.fwd = unit(w.fwd), w.side = unit(w.side), w.up = unit(w.up);
    return w;
}

// ---- Jetpack: on foot, with collision (Noclip has none) ----
bool g_jet = false, g_jetAir = false;
float g_jetSpeed = 12.f;
Vector3 g_jetVel{};
void jetStop() {
    if (!g_jetAir) return;
    g_jetAir = false;
    const Ped me = game::me();
    if (!game::exists(me)) return;
    PED::SET_PED_GRAVITY(me, TRUE);
    if (!player::state().noRagdoll) PED::SET_PED_CAN_RAGDOLL(me, TRUE);
}
void jetTick(float dt) {
    const Ped me = game::me();
    if (!g_jet || taken() || game::vehicle().valid() || ENTITY::IS_ENTITY_DEAD(me)) return jetStop();
    const Wish w = wish(false);
    const bool air = ENTITY::IS_ENTITY_IN_AIR(me);
    if (!g_jetAir) {
        if (w.up <= 0.f || !air) return;  // a jump, with the key held: it lifts you off
        g_jetAir = true;
        g_jetVel = velocity(me);
        PED::SET_PED_GRAVITY(me, FALSE);
        PED::SET_PED_CAN_RAGDOLL(me, FALSE);
    } else if (!air && w.up <= 0.f) {
        return jetStop();  // landed
    }
    Vector3 f = game::rotToDir(CAM::GET_GAMEPLAY_CAM_ROT(2));
    const float flat = std::max(0.001f, std::sqrt(f.x * f.x + f.y * f.y));
    f.x /= flat, f.y /= flat;
    const float v = g_jetSpeed * (w.fast ? 2.f : 1.f);
    const Vector3 want = game::vec((f.x * w.fwd + f.y * w.side) * v, (f.y * w.fwd - f.x * w.side) * v, w.up * std::min(v, w.up < 0 ? 7.f : 40.f));
    const float k = std::min(1.f, dt * 5.f);  // it gathers speed and glides to a stop
    g_jetVel = game::vec(g_jetVel.x + (want.x - g_jetVel.x) * k, g_jetVel.y + (want.y - g_jetVel.y) * k, g_jetVel.z + (want.z - g_jetVel.z) * k);
    ENTITY::SET_ENTITY_VELOCITY(me, g_jetVel);
}

// ---- Flying Car: the road vehicle you drive ----
bool g_fly = false;
float g_flySpeed = 150.f;  // km/h
Vehicle g_flyCar;
Vector3 g_flyVel{};
void flyStop() {
    if (!g_flyCar.valid()) return;
    if (game::exists(g_flyCar)) VEHICLE::SET_VEHICLE_GRAVITY(g_flyCar, TRUE);
    g_flyCar = Vehicle{};
}
void flyTick(float dt) {
    const Vehicle v = game::vehicle();
    if (!g_fly || taken() || vautodrive::active() || !v.valid() || !game::driverSeat() || !vehicles::isRoad(game::modelOf(v))) return flyStop();
    if (g_flyCar.valid() && g_flyCar != v) flyStop();
    const Wish w = wish(true);
    const bool air = ENTITY::IS_ENTITY_IN_AIR(v);
    if (!g_flyCar.valid()) {
        if (w.up <= 0.f) return;
        g_flyCar = v;
        g_flyVel = velocity(v);
        g_flyVel.z = std::max(g_flyVel.z, 4.f);
        VEHICLE::SET_VEHICLE_GRAVITY(v, FALSE);
    } else if (!air && w.up <= 0.f && g_flyVel.z <= 0.5f) {
        return flyStop();  // wheels down
    }
    const Vector3 rot = CAM::GET_GAMEPLAY_CAM_ROT(2), f = game::rotToDir(rot);
    const float s = g_flySpeed / 3.6f;
    const Vector3 want = game::vec(f.x * w.fwd * s, f.y * w.fwd * s, f.z * w.fwd * s + w.up * std::min(s, 15.f));
    const float k = std::min(1.f, dt * 2.5f);
    g_flyVel = game::vec(g_flyVel.x + (want.x - g_flyVel.x) * k, g_flyVel.y + (want.y - g_flyVel.y) * k, g_flyVel.z + (want.z - g_flyVel.z) * k);
    ENTITY::SET_ENTITY_ROTATION(v, game::vec(w.fwd > 0.f ? rot.x : 0.f, 0.f, rot.z), 2, TRUE);  // the camera steers, in its own units
    ENTITY::SET_ENTITY_VELOCITY(v, g_flyVel);
}

// ---- Rewind Time: back along the way you came ----
struct Spot { Vector3 at; float heading; };
std::deque<Spot> g_path;
Entity g_pathOf;
double g_nextSpot = 0;
float g_back = -1.f;  // how far back it is now, in spots; < 0: not rewinding
float g_backEnd = 0.f;
int g_rewindSecs = 10;
constexpr float kSpotEvery = 0.1f;
constexpr int kMaxSpots = 301;
void rewindTick(double now, float dt) {
    const Entity e = game::mover();
    if (!game::exists(e) || ENTITY::IS_ENTITY_DEAD(game::me())) { g_path.clear(); g_back = -1.f; return; }
    if (e != g_pathOf || taken()) { g_path.clear(); g_pathOf = e; g_back = -1.f; }
    if (g_back >= 0.f) {
        g_back = std::min(g_backEnd, g_back + dt / kSpotEvery * 3.f);  // three times as fast as you came
        const size_t n = g_path.size(), i = size_t(g_back);
        const Spot& a = g_path[n - 1 - std::min(i, n - 1)];
        const Spot& b = g_path[n - 1 - std::min(i + 1, n - 1)];
        const float t = g_back - float(i);
        game::teleport(e, game::vec(a.at.x + (b.at.x - a.at.x) * t, a.at.y + (b.at.y - a.at.y) * t, a.at.z + (b.at.z - a.at.z) * t));
        ENTITY::SET_ENTITY_HEADING(e, a.heading);
        ENTITY::SET_ENTITY_VELOCITY(e, game::vec(0, 0, 0));
        if (g_back >= g_backEnd) {
            g_path.resize(n - std::min(i, n - 1));
            g_back = -1.f;
        }
        return;
    }
    if (now < g_nextSpot) return;
    g_nextSpot = now + kSpotEvery;
    const Vector3 at = game::coords(e);
    if (!g_path.empty() && game::dist(at, g_path.back().at) > 25.f) g_path.clear();  // a teleport or a cutscene: not a way back
    g_path.push_back({at, game::heading(e)});
    if (int(g_path.size()) > kMaxSpots) g_path.pop_front();
}
void rewind() {
    if (g_back >= 0.f) return;
    if (g_path.size() < 10) return util::notify("Nothing to rewind yet");
    g_backEnd = float(std::min(g_path.size() - 1, size_t(float(g_rewindSecs) / kSpotEvery)));
    g_back = 0.f;
}

// ---- Slow motion: while aiming, and for a moment on a kill ----
bool g_slowAim = false, g_slowKill = false;
float g_scale = 1.f;
Ped g_mark;
double g_killUntil = 0;
void slowTick(double now) {
    g_scale = 1.f;
    if (g_slowKill) {
        if (g_mark.valid() && game::exists(g_mark) && ENTITY::IS_ENTITY_DEAD(g_mark)) {
            g_killUntil = now + 1.3;
            g_mark = Ped{};
        }
        const Ped p = game::recentAimedPed(1.0);
        if (p.valid() && game::exists(p) && !ENTITY::IS_ENTITY_DEAD(p)) g_mark = p;
        if (now < g_killUntil) g_scale = 0.25f;
    }
    if (g_slowAim && PLAYER::IS_PLAYER_FREE_AIMING(game::player())) g_scale = std::min(g_scale, 0.35f);
}

// ---- Announce: 0-100, braking from 100, jumps ----
bool g_sayRun = false, g_sayJump = false;
void announceTick(double now) {
    static Vehicle s_car;
    static double s_from = -1, s_airAt = -1;
    static float s_best = 0.f, s_brake = -1.f, s_low = 0.f, s_prev = 0.f, s_top = 0.f;
    static Vector3 s_last{}, s_off{};
    const Vehicle v = game::vehicle();
    if ((!g_sayRun && !g_sayJump) || !v.valid() || !game::driverSeat() || taken() || g_flyCar.valid() || g_back >= 0.f ||
        !vehicles::isRoad(game::modelOf(v))) {
        s_car = Vehicle{};
        return;
    }
    const Vector3 at = game::coords(v);
    const float speed = ENTITY::GET_ENTITY_SPEED(v);
    if (v != s_car || game::dist(at, s_last) > 60.f) {
        if (v != s_car) s_best = 0.f;
        s_car = v;
        s_from = s_airAt = -1;
        s_brake = -1.f;
        s_prev = speed;
    }
    const float moved = game::dist(at, s_last);
    const bool air = ENTITY::IS_ENTITY_IN_AIR(v);
    constexpr float kHundred = 100.f / 3.6f;
    if (g_sayRun) {
        if (speed < 0.5f) s_from = now;
        else if (s_from >= 0 && speed >= kHundred) {
            const float t = float(now - s_from);
            s_from = -1;
            if (t < 30.f) {
                if (s_best <= 0.f || t < s_best) s_best = t;
                util::notify("0-100 km/h in %.1f s (best %.1f s)", t, s_best);
            }
        }
        if (s_brake < 0.f && s_prev >= kHundred && speed < kHundred && !air) s_brake = 0.f, s_low = speed;
        else if (s_brake >= 0.f) {
            s_brake += moved;
            s_low = std::min(s_low, speed);
            if (speed > s_low + 1.f || s_brake > 200.f) s_brake = -1.f;  // you let go of the brake
            else if (speed < 0.5f) {
                util::notify("100-0 km/h in %.0f m", s_brake);
                s_brake = -1.f;
            }
        }
    }
    if (g_sayJump) {
        if (air && s_airAt < 0) s_airAt = now, s_off = at, s_top = at.z;
        else if (air) s_top = std::max(s_top, at.z);
        else if (s_airAt >= 0) {
            const double t = now - s_airAt;
            s_airAt = -1;
            if (t >= 0.8) util::notify("Jump: %.0f m far, %.1f m high, %.1f s in the air", std::hypot(at.x - s_off.x, at.y - s_off.y), s_top - s_off.z, t);
        }
    } else s_airAt = -1;
    s_prev = speed;
    s_last = at;
}

// ---- The world: the clock's pace, the sea, the story's own waits ----
const char* const kDayNames[] = {"Normal", "24 min", "12 min", "5 min", "1 min", "30 s"};
constexpr int kDayMs[] = {0, 1000, 500, 208, 42, 21};  // real milliseconds a game minute
const char* const kSeaNames[] = {"Weather Decides", "Flat", "Gentle", "Rough", "Storm", "Hurricane"};
constexpr int kSea[] = {-1, 0, 3, 6, 9, 12};  // Beaufort
int g_day = 0, g_sea = 0;
float g_flood = 0.f;
bool g_skipScenes = false, g_retry = false, g_noHud = false, g_thermal = false;

void setDay() {
    if (g_day) CLOCK::_SET_MILLISECONDS_PER_GAME_MINUTE(kDayMs[g_day]);
    else vh::invoke<void>(0xD20E6BAF34F4CF18ull);  // the game's own pace
}
void setSea() { vh::invoke<void>(0x077EC09603F21411ull, kSea[g_sea], BOOL(g_sea ? TRUE : FALSE)); }
void setFlood() { vh::invoke<void>(0x0E6AB09603F21411ull, g_flood); }
void setThermal() { vh::invoke<void>(0xC9A1158E603136A2ull, BOOL(g_thermal ? TRUE : FALSE)); }

constexpr uint64_t kPressNextFrame = 0x045C4FA1175DA798ull;  // SET_CONTROL_VALUE_NEXT_FRAME
constexpr uint32_t kSkipScene = 0xCDC4E4E9u, kMenuOption = 0xFBD7B3E6u;
void storyTick(double now) {
    static double s_scene = -1, s_down = -1;
    static bool s_dark = false;
    if (g_skipScenes && vh::invoke<BOOL>(0x5729033625EDA6F2ull)) {  // a cutscene plays: hold skip, letting go now and then
        if (s_scene < 0) s_scene = now;
        if (std::fmod(now - s_scene, 2.5) < 2.0) vh::invoke<BOOL>(kPressNextFrame, 0, kSkipScene, 1.f);
    } else s_scene = -1;
    if (!g_retry) { s_down = -1; return; }
    const Ped me = game::me();
    if (s_down < 0) {
        if (ENTITY::IS_ENTITY_DEAD(me) || PLAYER::IS_PLAYER_BEING_ARRESTED(me, TRUE)) s_down = now, s_dark = false;
        return;
    }
    if (now - s_down > 30.0) { s_down = -1; return; }
    s_dark = s_dark || CAM::IS_SCREEN_FADED_OUT();
    if (!s_dark) return;
    const double t = std::fmod(now - s_down, 1.0);  // the fail screen's first option, on either control set
    if (std::fmod(t, 0.5) < 0.2) vh::invoke<BOOL>(kPressNextFrame, t < 0.5 ? 0 : 2, kMenuOption, 1.f);
}
template <size_t N> std::vector<std::string> list(const char* const (&a)[N]) { return {a, a + N}; }
constexpr const char* kNew = "0.12.0";

// ---- 0.12.1: ideas from worldsmith-prone-firing (Prone), x3Vice (Time Follows You, Auto-Walk, Flashmob, tyres, alarm and
// radio) and Menyoo (Drive on Water, Portals). Ideas and native hashes only, no code of theirs.
constexpr const char* kNew2 = "0.12.1";
float len(Vector3 v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

// Prone: the game's own stance call (0 standing, 1 crouching, 2 prone), down through a crouch (asked for prone straight
// from standing, the game often skips its own lie-down). The game stands you up when you hold something it doesn't allow
// lying down, or get in a vehicle: the switch then goes off.
bool g_prone = false, g_armed = false;
double g_proneAt = 0, g_proneCheck = 0;
void setStance(int s) { vh::invoke<void>(0xD1E1C64DF6DEA04Full, game::me(), s, FALSE); }
int stance() { return vh::invoke<int>(0xC70D608404473FE8ull, game::me()); }
void proneChanged() {
    if (!game::exists(game::me())) return;
    if (g_prone) {
        if (game::vehicle().valid()) { g_prone = false; return util::notify("Get out of the vehicle first"); }
        setStance(1);
        g_proneAt = util::now() + 0.45;
        g_proneCheck = g_proneAt + 2.5;
    } else {
        g_proneAt = 0;
        memtricks::setArmedProne(false);
        setStance(0);
    }
}
void proneTick(double now) {
    if (!g_prone) return memtricks::setArmedProne(false), void();
    if (g_armed && g_proneAt == 0 && !memtricks::setArmedProne(true)) {
        g_armed = false;
        util::notify("Armed While Prone needs game build 1.0.2.1");
    }
    if (!g_armed) memtricks::setArmedProne(false);
    if (g_armed && g_proneAt == 0 && now >= g_proneCheck && stance() == 1) { setStance(2); g_proneCheck = now + 0.5; return; }  // aiming crouched you
    if (g_proneAt > 0 && now >= g_proneAt) { g_proneAt = 0; setStance(2); }
    if (g_proneAt == 0 && now >= g_proneCheck) {
        g_proneCheck = now + 0.5;
        if (game::vehicle().valid() || stance() != 2) { g_prone = false; util::notify("Prone: you got up"); }
    }
}

// Auto-Walk: the game walks you the way the camera looks, as if the stick were held.
bool g_walk = false;
void walkTick(double now) {
    static double next = 0;
    if (!g_walk || taken() || game::vehicle().valid() || now < next) return;
    next = now + 0.5;
    const Vector3 f = game::rotToDir(CAM::GET_GAMEPLAY_CAM_ROT(2));
    vh::invoke<void>(0xBDD3BCAA05F3F9C3ull, game::player(), 1.0f, 1000, std::atan2(-f.x, f.y), FALSE, FALSE);
}

// Time Follows You: the game runs at your speed, a tenth of normal standing still, full speed from 6 m/s.
bool g_follow = false;
void followTick() {
    if (!g_follow || taken()) return;
    const float s = len(velocity(game::mover()));
    g_scale = std::min(g_scale, std::max(0.1f, std::min(1.f, s / 6.f)));
}

// Drive on Water: a road vehicle that touches the water is held on its surface; the camera steers, W / S drive.
bool g_water = false;
void waterTick(float dt) {
    const Vehicle v = game::vehicle();
    if (!g_water || taken() || g_flyCar.valid() || !v.valid() || !game::driverSeat() || !vehicles::isRoad(game::modelOf(v))) return;
    const Vector3 at = game::coords(v);
    alignas(16) float h[4] = {};
    if (!WATER::GET_WATER_HEIGHT_NO_WAVES(game::vec(at.x, at.y, at.z + 3.f), reinterpret_cast<Any>(h))) return;
    const float w = h[0];
    if (!std::isfinite(w) || at.z > w + 1.2f || at.z < w - 6.f) return;
    const Wish wi = wish(true);
    const Vector3 rot = CAM::GET_GAMEPLAY_CAM_ROT(2);
    Vector3 f = game::rotToDir(rot);
    const float flat = std::max(0.001f, std::sqrt(f.x * f.x + f.y * f.y));
    f.x /= flat, f.y /= flat;
    Vector3 vel = velocity(v);
    const float k = std::min(1.f, dt * 1.5f);
    vel.x += (f.x * wi.fwd * 28.f - vel.x) * k;
    vel.y += (f.y * wi.fwd * 28.f - vel.y) * k;
    vel.z = std::max(-3.f, std::min(8.f, (w + 0.55f - at.z) * 5.f));
    if (wi.fwd != 0.f) ENTITY::SET_ENTITY_ROTATION(v, game::vec(0.f, 0.f, rot.z), 2, TRUE);
    ENTITY::SET_ENTITY_VELOCITY(v, vel);
}

// Portals: two rings you put down. Walk or drive into one and you come out of the other.
bool g_portals = false, g_portalSet[2] = {false, false}, g_portalArmed = true;
Vector3 g_portal[2]{};
void placePortal(int i) {
    const Vector3 p = game::coords(game::mover());
    g_portal[i] = game::vec(p.x, p.y, p.z - (game::vehicle().valid() ? 0.5f : 1.0f));
    g_portalSet[i] = true;
    g_portals = true;
    g_portalArmed = false;  // you're standing in it
    util::notify(g_portalSet[1 - i] ? "Portal %s placed: both are open" : "Portal %s placed: now put down the other one", i ? "B" : "A");
}
void portalTick() {
    if (!g_portals || !g_portalSet[0] || !g_portalSet[1] || taken()) return;
    const Entity e = game::mover();
    const Vector3 p = game::coords(e);
    const float reach = game::vehicle().valid() ? 3.5f : 1.6f;
    float gap[2];
    for (int i = 0; i < 2; ++i) gap[i] = game::dist(p, game::vec(g_portal[i].x, g_portal[i].y, g_portal[i].z + 1.f));
    if (!g_portalArmed) { g_portalArmed = gap[0] > reach + 2.f && gap[1] > reach + 2.f; return; }  // step out first
    for (int i = 0; i < 2; ++i) {
        if (gap[i] > reach) continue;
        const Vector3 to = g_portal[1 - i];
        game::teleport(e, game::vec(to.x, to.y, to.z + (game::vehicle().valid() ? 0.8f : 1.1f)));
        g_portalArmed = false;
        return;
    }
}
void drawPortals() {
    if (!g_portals || ui::hidden() || !game::exists(game::me())) return;
    const float aspect = ui::winAspect();
    const Vector3 me = game::coords(game::me());
    for (int i = 0; i < 2; ++i) {
        if (!g_portalSet[i] || game::dist(me, g_portal[i]) > 150.f) continue;
        const uint32_t c = i ? 0xFF8A3DE0u : 0x3DC8FFE0u;
        for (int ring = 0; ring < 3; ++ring)
            for (int k = 0; k < 24; ++k) {
                const float a = float(k) * 6.2831853f / 24.f, r = 1.3f - 0.15f * float(ring);
                float sx, sy;
                if (!game::worldToScreen(game::vec(g_portal[i].x + std::cos(a) * r, g_portal[i].y + std::sin(a) * r,
                                                   g_portal[i].z + 0.05f + 0.9f * float(ring)), &sx, &sy)) continue;
                const float s = 0.005f;
                ui::rect(sx - s / aspect * 0.5f, sy - s * 0.5f, s / aspect, s, c);
            }
    }
}

// Flashmob: everyone on foot near you plays the dance you pick (the game's own scenarios, men's and women's).
const std::vector<std::string> kDances = {"Stop Dancing", "Hip-Hop", "Techno", "Hands in the Air", "Rock", "Latin", "Twerk",
                                          "Awkward", "Drunk", "Yoga", "Sit-Ups", "Cheer"};
const uint32_t kDanceHash[][2] = {{0, 0}, {0xA9227024u, 0xA9227024u}, {0xFC243571u, 0xFC243571u}, {0x456735B1u, 0x456735B1u},
    {0x2FA1F412u, 0x2FA1F412u}, {0x562CB17Du, 0x562CB17Du}, {0xF9532E23u, 0x07A03705u}, {0x431C74E2u, 0x554C8154u},
    {0x49BEC0A6u, 0x3F43F172u}, {0xEF7C9ECAu, 0xEF7C9ECAu}, {0x30CF8238u, 0x30CF8238u}, {0x739EC644u, 0x739EC644u}};  // women, men
int g_dance = 1;
std::vector<Ped> g_dancers;
void flashmob() {
    if (g_dance == 0) {
        for (const Ped& p : g_dancers) if (game::exists(p)) TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);
        g_dancers.clear();
        return util::notify("They stopped dancing");
    }
    int n = 0;
    for (const Ped& p : game::nearbyPeds(35.f, 30)) {
        if (!game::exists(p) || ENTITY::IS_ENTITY_DEAD(p) || PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE)) continue;
        const uint32_t s = kDanceHash[g_dance][PED::IS_PED_MALE(p) ? 1 : 0];
        TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);
        TASK::TASK_START_SCENARIO_IN_PLACE_HASH(p, s, -1, TRUE, 0, -1.f, FALSE);
        g_dancers.push_back(p);
        ++n;
    }
    util::notify(n ? "%d people dance" : "Nobody on foot near you", n);
}

Vehicle carOrSay() {
    const Vehicle v = game::vehicle();
    if (!v.valid()) util::notify("Get in a vehicle first");
    return v;
}
}  // namespace

float timeScale() { return g_scale; }
bool jetpack() { return g_jet; }

void movementRows(ui::Menu& m) {
    m.toggle("Jetpack", &g_jet, "Jump and keep Space (A) held to take off. WASD flies where you look, Shift faster, Ctrl (B) down; let go and you hover. "
             "You still bump into things, unlike Noclip. Switched off in the air, you fall.", [] { if (!g_jet) jetStop(); })
        .with(&g_jetSpeed, 4.f, 40.f, 2.f, "%.0f m/s").noSave().markNew(kNew)
        .integer("Rewind Time", &g_rewindSecs, 2, 30, 1, "%d s", "Enter takes you (or the vehicle you drive) back along the way you came, this many seconds. "
                 "Bind it to a key under Settings > Key Bindings.")
        .onEnter([] { rewind(); }).markNew(kNew)
        .toggle("Prone", &g_prone, "Lie down and crawl, the game's own way. Without Armed While Prone the game stands you up when you hold a "
                "weapon, and the switch goes off. Bind it to a key under Settings > Key Bindings.", proneChanged)
        .noSave().exp().markNew(kNew2)
        .toggle("Armed While Prone", &g_armed, "Lying down, you keep your weapon: aim and fire from the ground. Changes two checks in the "
                "game's code while you're prone (game build 1.0.2.1 only), put back when you get up.")
        .noSave().exp().markNew(kNew2);
    if (!memtricks::armedProneSupported()) m.na();
    m.toggle("Auto-Walk", &g_walk, "You keep walking the way the camera looks, hands free. Sprint and jump as usual.")
        .noSave().exp().markNew(kNew2)
        .acts("Portals", {
            {"Place Portal A", "A blue ring where you stand. Walk or drive into it to come out of the orange one.", [] { placePortal(0); }},
            {"Place Portal B", "An orange ring where you stand, the way back to the blue one.", [] { placePortal(1); }},
            {"Close Portals", "Both rings go.", [] { g_portals = g_portalSet[0] = g_portalSet[1] = false; util::notify("Portals closed"); }}},
            "Put down two rings anywhere: walk or drive into one and you come out of the other.").markNew(kNew2);
}
void vehicleRows(ui::Menu& m) {
    m.toggle("Flying Car", &g_fly, "The car you drive takes off when you hold Shift (A). The camera steers, W / S (the triggers) fly and brake, Ctrl (X) goes down; "
             "touch the ground to drive again.", [] { if (!g_fly) flyStop(); })
        .with(&g_flySpeed, 50.f, 500.f, 25.f, "%.0f km/h").noSave().exp().markNew(kNew)
        .multi("Announce", {
            {"0-100 & Braking", &g_sayRun, "Tells you how fast you got from a standstill to 100 km/h, and how many metres you needed to stop from it."},
            {"Jumps", &g_sayJump, "Tells you how far, how high and how long each jump was."}},
            "Times your car's sprints and stops, and measures your jumps.").markNew(kNew)
        .toggle("Drive on Water", &g_water, "Your car stays on top of the sea, rivers and canals instead of sinking. The camera steers, W / S "
                "(the triggers) drive and reverse.").noSave().exp().markNew(kNew2)
        .acts("Tyres & Radio", {
            {"Burst All Tyres", "Every tyre of the vehicle you're in goes flat.", [] {
                const Vehicle v = carOrSay();
                if (v.valid()) for (int i = 0; i < 8; ++i) VEHICLE::SET_VEHICLE_TYRE_BURST(v, i, TRUE, 1000.f);
            }},
            {"Fix All Tyres", "Every tyre whole again.", [] {
                const Vehicle v = carOrSay();
                if (v.valid()) for (int i = 0; i < 8; ++i) VEHICLE::SET_VEHICLE_TYRE_FIXED(v, i);
            }},
            {"Silence Alarm", "Stops the car alarm.", [] {
                const Vehicle v = carOrSay();
                if (v.valid()) VEHICLE::SET_VEHICLE_ALARM(v, FALSE);
            }, true},
            {"Next Radio Station", "Skips to the next station.", [] { AUDIO::SKIP_RADIO_FORWARD(); }, true}},
            "Burst or fix the tyres, stop the alarm, or change the station.").markNew(kNew2);
}
void weaponRows(ui::Menu& m) {
    m.multi("Slow Motion", {
            {"While Aiming", &g_slowAim, "Time slows down to a third while you aim."},
            {"On a Kill", &g_slowKill, "Time slows down for a moment when someone you aimed at dies."}},
            "Bullet time, while you aim or when a shot kills.").markNew(kNew);
}
void timeRows(ui::Menu& m) {
    m.list("A Day Takes", &g_day, list(kDayNames), "How long a whole day lasts in real time: 30 s makes a time-lapse of the sky. Normal is the game's own pace.", setDay)
        .noSave().exp().markNew(kNew)
        .toggle("Time Follows You", &g_follow, "The world moves only as fast as you do: almost frozen while you stand still, full speed "
                "from a run or a drive.").noSave().exp().markNew(kNew2);
}
void peopleRows(ui::Menu& m) {
    m.list("Flashmob", &g_dance, kDances, "Pick a dance, then Enter: everyone on foot near you starts it. Stop Dancing ends it.")
        .onEnter(flashmob).noSave().exp().markNew(kNew2);
}
void seaRows(ui::Menu& m) {
    m.section("Sea")
        .list("Waves", &g_sea, list(kSeaNames), "How high the sea runs, from flat to a hurricane.", setSea).noSave().exp().markNew(kNew)
        .real("Flood", &g_flood, 0.f, 25.f, 1.f, "%.0f m", "Raises the sea this many metres: the beaches and low streets go under. 0 puts it back.", setFlood)
        .noSave().exp().markNew(kNew);
}
void storyRows(ui::Menu& m) {
    m.multi("Auto-Skip", {
            {"Cutscenes", &g_skipScenes, "Holds the game's own skip button in every cutscene, so the ones it lets you skip are skipped."},
            {"Fail Screen", &g_retry, "Picks the first option (retry) for you after you're wasted or busted in a mission."}},
            "Skips cutscenes, and retries a failed mission without the wait.").markNew(kNew);
}
void hudRow(ui::Menu& m) {
    m.toggle("Hide Game HUD", &g_noHud, "No map, money or help texts from the game. This menu and its ESP stay.").noSave().markNew(kNew);
}
void thermalRow(ui::Menu& m) {
    m.toggle("Thermal Vision", &g_thermal, "Warm bodies glow, the rest is dark.", setThermal).noSave().exp().markNew(kNew);
}

void draw() { drawPortals(); }

void tick(double now, float dt) {
    if (!game::exists(game::me())) return;
    rewindTick(now, dt);
    jetTick(dt);
    flyTick(dt);
    slowTick(now);
    followTick();
    proneTick(now);
    walkTick(now);
    waterTick(dt);
    portalTick();
    announceTick(now);
    storyTick(now);
    if (g_noHud) vh::invoke<void>(0x21A3A4042A77F3DCull);  // hides it for this frame
    static double s_next = 0;
    if (now < s_next) return;
    s_next = now + 1.0;  // the game's scripts may set these too
    if (g_sea) setSea();
    if (g_flood > 0.f) setFlood();
    if (g_day) setDay();
}

void reset() {
    if (g_prone) { g_prone = false; setStance(0); }
    g_armed = false;
    memtricks::reset();
    g_walk = g_follow = g_water = g_portals = false;
    g_jet = g_fly = g_slowAim = g_slowKill = g_sayRun = g_sayJump = g_skipScenes = g_retry = g_noHud = false;
    g_scale = 1.f;
    g_back = -1.f;
    jetStop();
    flyStop();
    if (g_day) { g_day = 0; setDay(); }
    if (g_sea) { g_sea = 0; setSea(); }
    if (g_flood > 0.f) { g_flood = 0.f; setFlood(); }
    if (g_thermal) { g_thermal = false; setThermal(); }
}
}  // namespace tricks
