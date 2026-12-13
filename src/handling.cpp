// Kerosene - Handling: grip, drift, brakes, handbrake, steering and ride height of the vehicle you drive.
//
// No native reaches these, so they're the game's own numbers in memory, found by static research of build 1.0.2.1 (the
// code that reads each one is named below). Nothing here runs on any other build, the routines that are called are
// checked by their first bytes, every read and write is range-checked and under SEH, and a fault ends it for the session.
//
//   wheels component   0x0515D910(CVehicle +0x9C)        +0x64 count / +0x68 array of suspensions, +0x94 / +0x98 of wheels
//   a wheel            +0x1160 its vehicle, +0x1170 its model's wheel data, +0x1290 / +0x1294 its grip now (max, min), set
//                      by 0x005EF6F0(wheel, max, min); the tyre friction code reads them live (0x0513A0E0, 0x0518E0C0)
//   wheel data         +0x08 steering lock (radians; +0x0C one over it), +0xB4 brake force, +0xCC handbrake force, +0x108 how
//                      much grip wheelspin costs, +0x10C how soon it comes back with speed (0x0031A160)
//   a suspension       +0x48, +0x4C this vehicle's own raise in metres, on top of the model's (0x05194230); +0x94 bit 0 asks
//                      for a refresh, which 0x005ED160(component) does for all of them
//
// Grip and ride height belong to the one vehicle. The wheel data is the model's: every car of that model shares it, so it's
// changed only while you drive and put back the moment you get out. Grip goes back then too; the ride height stays on the
// car you leave (it would hop otherwise) until you move a slider in it again or switch everything off.
// The car's mass is worked into its physics when it spawns, so a Weight slider would do nothing: there isn't one.
#include "kerosene.h"

#include <cstring>

namespace handling {
namespace {
struct Sliders { int grip = 100, drift = 0, brakes = 100, handbrake = 100, steering = 100, height = 0; } S;  // percent; cm
bool stock() { return S.grip == 100 && S.drift == 0 && S.brakes == 100 && S.handbrake == 100 && S.steering == 100 && S.height == 0; }

#if defined(_WIN32) && defined(_MSC_VER)
constexpr uint32_t kImageSize = 0x0B06D000u;
constexpr uint64_t kWheelsRva = 0x0515D910;   // component* (uint32 ecs)
constexpr uint64_t kSetGripRva = 0x005EF6F0;  // void (wheel*, float max, float min)
constexpr uint64_t kRefreshRva = 0x005ED160;  // void (component*)
const uint8_t kWheelsSig[] = {0x89, 0xC8, 0x25, 0x00, 0x00, 0x3E, 0x00, 0x3D, 0x00, 0x00, 0x04, 0x00, 0x75, 0x3A};
const uint8_t kSetGripSig[] = {0xC5, 0xF8, 0x57, 0xC0, 0xC5, 0xF8, 0x2E, 0xC8, 0x76, 0x2E, 0xC5, 0xF8, 0x2E, 0xD0,
                               0xC5, 0xFA, 0x11, 0x89, 0x90, 0x12, 0x00, 0x00};
const uint8_t kRefreshSig[] = {0x83, 0x79, 0x64, 0x00, 0x0F, 0x8E};

constexpr uint64_t kWheelVehicle = 0x1160, kWheelData = 0x1170, kWheelGripMax = 0x1290, kWheelGripMin = 0x1294;
constexpr uint64_t kLock = 0x08, kLockInv = 0x0C, kBrake = 0xB4, kHand = 0xCC, kSpin = 0x108, kRecover = 0x10C;
constexpr uint64_t kRaise = 0x4C, kSuspFlags = 0x94;

uint64_t g_base = 0;
int g_state = 0;        // 0 not checked, 1 usable, -1 not this build
bool g_faulted = false;
bool g_dirty = false;   // a slider moved: apply on the next frame

struct Grip { uint64_t wheel; float baseMax, baseMin, wroteMax, wroteMin; };
struct Data { uint64_t at; float lock, lockInv, brake, hand, spin, recover; };  // as the game had it
struct Raise { uint64_t susp; float base, wrote; };
struct Lifted { Vehicle veh; uint64_t vehicle; std::vector<Raise> list; };  // a vehicle whose ride height is ours

uint64_t g_vehicle = 0;  // the CVehicle being driven with changes on it, 0 none
std::vector<Grip> g_grip;
std::vector<Data> g_data;
std::vector<Lifted> g_lifted;

bool readable(uint64_t p, size_t n, bool write = false) {
    if (p < 0x10000 || p + n < p) return false;
    MEMORY_BASIC_INFORMATION mi;
    for (uint64_t q = p & ~0xFFFull; q < p + n; q += 0x1000)
        if (!VirtualQuery(reinterpret_cast<void*>(q), &mi, sizeof(mi)) || mi.State != MEM_COMMIT ||
            (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) || !(mi.Protect & (write ? 0xCC : 0xEE)))
            return false;
    return true;
}
bool copyIn(void* out, uint64_t p, size_t n) {
    __try { memcpy(out, reinterpret_cast<const void*>(p), n); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool copyOut(uint64_t p, const void* in, size_t n) {
    __try { memcpy(reinterpret_cast<void*>(p), in, n); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool peek(uint64_t p, void* out, size_t n) { return readable(p, n) && copyIn(out, p, n); }
bool getF(uint64_t p, float* v) { return peek(p, v, 4) && std::isfinite(*v); }
bool setF(uint64_t p, float v) { return std::isfinite(v) && readable(p, 4, true) && copyOut(p, &v, 4); }
bool same(float a, float b) { return std::fabs(a - b) <= 1e-4f * std::max(1.f, std::fabs(a)); }

bool check() {
    if (g_state) return g_state > 0;
    g_state = -1;
    g_base = reinterpret_cast<uint64_t>(getGameBase());
    uint32_t pe = 0, stamp = 0, size = 0;
    if (!g_base || !peek(g_base + 0x3C, &pe, 4) || pe < 0x40 || pe > 0x1000 || !peek(g_base + pe + 8, &stamp, 4) ||
        !peek(g_base + pe + 0x18 + 0x38, &size, 4))
        return false;
    if (stamp != KEROSENE_GAME_BUILD || size != kImageSize) {
        util::log("handling: off: game build %u isn't 1.0.2.1", stamp);
        return false;
    }
    auto sig = [](uint64_t rva, const uint8_t* want, size_t n) {
        uint8_t got[32] = {};
        return peek(g_base + rva, got, n) && memcmp(got, want, n) == 0;
    };
    if (!sig(kWheelsRva, kWheelsSig, sizeof kWheelsSig) || !sig(kSetGripRva, kSetGripSig, sizeof kSetGripSig) ||
        !sig(kRefreshRva, kRefreshSig, sizeof kRefreshSig)) {
        util::log("handling: off: the wheel code isn't where 1.0.2.1 has it");
        return false;
    }
    g_state = 1;
    return true;
}

uint64_t callWheels(uint32_t ecs, bool* ok) {
    __try { return reinterpret_cast<uint64_t(__fastcall*)(uint32_t)>(g_base + kWheelsRva)(ecs); }
    __except (EXCEPTION_EXECUTE_HANDLER) { *ok = false; return 0; }
}
bool callSetGrip(uint64_t wheel, float mx, float mn) {
    __try { reinterpret_cast<void(__fastcall*)(uint64_t, float, float)>(g_base + kSetGripRva)(wheel, mx, mn); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool callRefresh(uint64_t comp) {
    __try { reinterpret_cast<void(__fastcall*)(uint64_t, int)>(g_base + kRefreshRva)(comp, 0); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

void fault(const char* what) {
    g_faulted = true;
    util::log("handling: switched off for this session (%s)", what);
    util::notify("Handling switched itself off: the game didn't take it (ViceHook.log)");
}

struct Car { uint64_t vehicle = 0, comp = 0; std::vector<uint64_t> wheels, susp; };

// The wheels and suspensions of a vehicle; false when it has none (a boat, a plane in some cases) or anything looks off.
bool resolve(const Vehicle& v, Car* out) {
    *out = Car{};
    vmods::Info info;
    if (!vmods::inspect(v, &info) || !info.vehicle || !info.ecs) return false;
    bool ok = true;
    const uint64_t comp = callWheels(info.ecs, &ok);
    if (!ok) { fault("wheels lookup"); return false; }
    int32_t nw = 0, ns = 0;
    uint64_t aw = 0, as = 0;
    if (!comp || !peek(comp + 0x94, &nw, 4) || !peek(comp + 0x98, &aw, 8) || nw < 1 || nw > 16) return false;
    for (int i = 0; i < nw; ++i) {
        uint64_t w = 0, owner = 0;
        if (!peek(aw + 8ull * i, &w, 8) || !peek(w + kWheelVehicle, &owner, 8) || owner != info.vehicle) return false;
        out->wheels.push_back(w);
    }
    if (peek(comp + 0x64, &ns, 4) && peek(comp + 0x68, &as, 8) && ns >= 1 && ns <= 16)
        for (int i = 0; i < ns; ++i) {
            uint64_t s = 0;
            float r = 0;
            if (!peek(as + 8ull * i, &s, 8) || !getF(s + kRaise, &r) || std::fabs(r) > 2.f) { out->susp.clear(); break; }
            out->susp.push_back(s);
        }
    out->vehicle = info.vehicle;
    out->comp = comp;
    return true;
}

bool stillWheel(const Grip& g, uint64_t vehicle) {
    uint64_t owner = 0;
    return peek(g.wheel + kWheelVehicle, &owner, 8) && owner == vehicle;
}

void restoreData() {
    for (const Data& d : g_data) {
        float brake = 0, hand = 0;
        if (!getF(d.at + kBrake, &brake) || !getF(d.at + kHand, &hand)) continue;
        setF(d.at + kLock, d.lock);
        setF(d.at + kLockInv, d.lockInv);
        setF(d.at + kBrake, d.brake);
        setF(d.at + kHand, d.hand);
        setF(d.at + kSpin, d.spin);
        setF(d.at + kRecover, d.recover);
    }
    g_data.clear();
}

// Plain writes, no game call: also used while the plugin unloads.
void restoreGrip() {
    for (const Grip& g : g_grip) {
        float mx = 0, mn = 0;
        if (!stillWheel(g, g_vehicle) || !getF(g.wheel + kWheelGripMax, &mx) || !getF(g.wheel + kWheelGripMin, &mn)) continue;
        if (same(mx, g.wroteMax)) setF(g.wheel + kWheelGripMax, g.baseMax);
        if (same(mn, g.wroteMin)) setF(g.wheel + kWheelGripMin, g.baseMin);
    }
    g_grip.clear();
}

void leave() {
    restoreGrip();
    restoreData();
    g_vehicle = 0;
}

void applyGrip(const Car& c) {
    const float k = float(S.grip) / 100.f;
    for (uint64_t w : c.wheels) {
        float mx = 0, mn = 0;
        if (!getF(w + kWheelGripMax, &mx) || !getF(w + kWheelGripMin, &mn) || mx <= 0.f || mn <= 0.f || mx > 50.f) continue;
        auto it = std::find_if(g_grip.begin(), g_grip.end(), [w](const Grip& g) { return g.wheel == w; });
        if (it == g_grip.end()) {
            if (S.grip == 100) continue;
            g_grip.push_back({w, mx, mn, mx, mn});
            it = g_grip.end() - 1;
        } else if (!same(mx, it->wroteMax) || !same(mn, it->wroteMin)) {
            it->baseMax = mx;  // the game set it: a burst tyre, a repair, other tyres
            it->baseMin = mn;
        }
        const float wantMax = std::max(0.05f, std::min(5.f, it->baseMax * k)), wantMin = std::max(0.04f, std::min(4.99f, it->baseMin * k));
        if (!same(mx, wantMax) || !same(mn, wantMin)) {
            if (!callSetGrip(w, wantMax, wantMin)) return fault("grip");
        }
        if (!getF(w + kWheelGripMax, &it->wroteMax) || !getF(w + kWheelGripMin, &it->wroteMin)) return fault("grip read");
    }
}

void applyData(const Car& c) {
    const bool any = S.drift != 0 || S.brakes != 100 || S.handbrake != 100 || S.steering != 100;
    if (!any) return restoreData();
    for (uint64_t w : c.wheels) {
        uint64_t at = 0;
        if (!peek(w + kWheelData, &at, 8) || !readable(at, 0x210)) continue;
        auto it = std::find_if(g_data.begin(), g_data.end(), [at](const Data& d) { return d.at == at; });
        if (it == g_data.end()) {
            Data d{};
            d.at = at;
            // What every vehicle's data looks like (the ranges of all 352 of them, with room): anything else isn't it.
            if (!getF(at + kLock, &d.lock) || !getF(at + kLockInv, &d.lockInv) || !getF(at + kBrake, &d.brake) || !getF(at + kHand, &d.hand) ||
                !getF(at + kSpin, &d.spin) || !getF(at + kRecover, &d.recover) || d.lock < 0.f || d.lock > 1.6f || d.brake < 0.f ||
                d.brake > 10.f || d.hand < 0.f || d.hand > 10.f || d.spin < 0.f || d.spin > 10.f || d.recover < 0.f || d.recover > 100.f)
                continue;
            g_data.push_back(d);
            it = g_data.end() - 1;
        }
        const Data& d = *it;
        const float drift = float(S.drift) / 100.f;
        const float lock = std::min(1.3f, d.lock * float(S.steering) / 100.f);
        const bool inv = d.lock > 0.01f && same(d.lockInv, 1.f / d.lock);
        bool ok = setF(at + kLock, S.steering == 100 ? d.lock : std::max(lock, 0.f));
        ok = setF(at + kLockInv, inv && S.steering != 100 && lock > 0.01f ? 1.f / lock : d.lockInv) && ok;
        ok = setF(at + kBrake, d.brake * float(S.brakes) / 100.f) && ok;
        ok = setF(at + kHand, d.hand * float(S.handbrake) / 100.f) && ok;
        ok = setF(at + kSpin, S.drift ? std::max(d.spin, 0.5f) * (1.f + 4.f * drift) : d.spin) && ok;
        ok = setF(at + kRecover, d.recover / (1.f + 3.f * drift)) && ok;
        if (!ok) return fault("wheel data");
    }
}

void applyHeight(const Vehicle& v, const Car& c) {
    if (c.susp.empty()) return;
    auto it = std::find_if(g_lifted.begin(), g_lifted.end(), [&](const Lifted& l) { return l.veh == v && l.vehicle == c.vehicle; });
    if (it == g_lifted.end()) {
        if (S.height == 0) return;
        if (g_lifted.size() >= 24) g_lifted.erase(g_lifted.begin());
        g_lifted.push_back({v, c.vehicle, {}});
        it = g_lifted.end() - 1;
    }
    bool changed = false;
    for (uint64_t s : c.susp) {
        float now = 0;
        if (!getF(s + kRaise, &now)) continue;
        auto r = std::find_if(it->list.begin(), it->list.end(), [s](const Raise& x) { return x.susp == s; });
        if (r == it->list.end()) { it->list.push_back({s, now, now}); r = it->list.end() - 1; }
        else if (!same(now, r->wrote)) r->base = now;  // the game set it since
        const float want = r->base + float(S.height) / 100.f;
        if (!same(now, want)) {
            if (!setF(s + kRaise, want)) return fault("ride height");
            changed = true;
        }
        r->wrote = want;
    }
    if (changed && !callRefresh(c.comp)) return fault("ride height refresh");
    if (S.height == 0) g_lifted.erase(it);
}

// Every ride height back. refresh: ask the game to take it at once (script thread only); else it does at its next refresh.
void restoreHeights(bool refresh) {
    for (const Lifted& l : g_lifted) {
        Car c;
        if (refresh && (!game::exists(l.veh) || !resolve(l.veh, &c) || c.vehicle != l.vehicle)) continue;
        for (const Raise& r : l.list) {
            if (refresh && std::find(c.susp.begin(), c.susp.end(), r.susp) == c.susp.end()) continue;
            float now = 0;
            uint8_t flags = 0;
            if (!getF(r.susp + kRaise, &now) || now != r.wrote) continue;
            setF(r.susp + kRaise, r.base);
            if (!refresh && peek(r.susp + kSuspFlags, &flags, 1) && readable(r.susp + kSuspFlags, 1, true)) {
                flags |= 1;
                copyOut(r.susp + kSuspFlags, &flags, 1);
            }
        }
        if (refresh && !callRefresh(c.comp)) return fault("ride height refresh");
    }
    g_lifted.clear();
}
#endif

void moved() {
#if defined(_WIN32) && defined(_MSC_VER)
    g_dirty = true;
    static double s_said = 0;
    const double now = util::now();
    if (now - s_said < 8.0 || stock()) return;
    const char* why = g_faulted ? "Handling is off for this session (ViceHook.log)"
                      : !check() ? "Handling needs game version 1.0.2.1"
                      : !game::driverSeat() ? "Saved: it works in the next car you drive"
                                            : nullptr;
    if (why) { s_said = now; util::notify("%s", why); }
#endif
}
}  // namespace

int buildMenu() {
    const int id = ui::create("Handling");
    ui::get(id)
        .section("Tyres")
        .integer("Grip", &S.grip, 20, 300, 10, "%d%%", "How well the tyres hold the road. Only the vehicle you're in. Low: it slides everywhere.", moved).exp()
        .integer("Drift", &S.drift, 0, 100, 10, "%d%%", "The wheels spin loose when you floor it, so the car slides out of corners. 0%: as the game has it.", moved).exp()
        .section("Brakes & Steering")
        .integer("Brakes", &S.brakes, 20, 500, 20, "%d%%", "How hard the brakes bite.", moved).exp()
        .integer("Handbrake", &S.handbrake, 20, 500, 20, "%d%%", "How hard the handbrake locks the wheels.", moved).exp()
        .integer("Steering", &S.steering, 50, 200, 5, "%d%%", "How far the front wheels turn.", moved).exp()
        .section("Body")
        .integer("Ride Height", &S.height, -15, 40, 1, "%+d cm", "Lifts or drops the body on its wheels. Only the vehicle you're in.", moved).exp()
        .action("Reset Handling", "Every slider here back to the car's own handling.", [] {
            S = Sliders{};
            moved();
            util::notify("Handling reset");
        });
    return id;
}

// Every frame, but it only looks at the car ten times a second (or the frame after a slider moved).
void tick(double now) {
#if defined(_WIN32) && defined(_MSC_VER)
    static double next = 0;
    if (g_faulted || (stock() && !g_vehicle && !g_dirty) || (!g_dirty && now < next)) return;
    next = now + 0.1;
    if (!check()) { g_dirty = false; return; }
    const Vehicle v = game::vehicle();
    Car c;
    if (!game::exists(v) || !game::driverSeat() || !resolve(v, &c)) {
        if (g_vehicle) leave();
        g_dirty = false;
        return;
    }
    if (c.vehicle != g_vehicle) { leave(); g_vehicle = c.vehicle; }
    applyGrip(c);
    if (!g_faulted) applyData(c);
    // The ride height isn't re-applied by itself: getting back into a car you changed leaves it as it is.
    if (!g_faulted && (g_dirty || S.height != 0)) applyHeight(v, c);
    g_dirty = false;
    if (g_faulted || stock()) leave();
#else
    (void)now;
#endif
}

void off() {
    S = Sliders{};
#if defined(_WIN32) && defined(_MSC_VER)
    g_dirty = false;
    if (g_state <= 0) return;
    leave();
    if (!g_faulted) restoreHeights(true);
#endif
}

void shutdown() {
#if defined(_WIN32) && defined(_MSC_VER)
    if (g_state <= 0) return;
    leave();
    restoreHeights(false);
#endif
}
}  // namespace handling
