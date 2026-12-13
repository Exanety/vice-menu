// Kerosene - Camera Distance: the third-person camera brought closer to you, for playing as a small animal or just for
// a tighter view.
//
// No native sets the follow distance in this build, so this is a script camera (the same one the freecam uses, see
// freecam.cpp) that follows the game's own: every frame it takes the gameplay camera's place, turns and zooms the way
// it does, and stands on the line from you to it, at the share of the distance you picked. The line to a camera that
// sees you is clear, so a closer one never ends up inside a wall.
//
// It's only for the plain view on foot. Aiming, a vehicle, first person, the freecam or a faded screen: it slides back
// to the game's camera (where the two pictures are the same) and lets go. A cutscene or a mission that takes the
// screen for its own camera keeps it.
#include "kerosene.h"

namespace closecam {
namespace {
constexpr uint64_t kCreateCamera = 0x15B993B9A8320786ull;
constexpr float kNearest = 0.35f;  // metres: never closer to the middle of the body than this
const wchar_t* kStateFile = L"state.ini";

int g_pct = 100;        // the slider
int g_cam = -1;
float g_k = 1.f;        // the share of the distance now (it slides)
Vector3 g_at{};         // where the camera was put last
uint32_t g_hash = 0;    // the camera type in use; 0: not found yet
std::vector<uint32_t> g_try;
bool g_verified = false, g_flag = false;
bool g_owed = false;    // another camera took the screen from ours: script cameras still to be switched off, once it is gone
double g_verifyAt = 0, g_lostSince = 0, g_retryAt = 0;

// state.ini: our camera may be on screen. After a hot reload while it was, the game's camera is asked back.
void flag(bool on) {
    if (g_flag == on) return;
    g_flag = on;
    util::Ini ini;
    ini.load(util::dataDir() + kStateFile);
    ini.seti("closecam_active", on ? 1 : 0);
    ini.save(util::dataDir() + kStateFile, "# Kerosene runtime state (used to recover after a hot reload)\n");
}

void destroy(bool handBack) {
    if (g_cam >= 0) {
        CAM::SET_CAM_ACTIVE(g_cam, FALSE);
        CAM::DESTROY_CAM(g_cam, FALSE);
        g_owed = !handBack;
        if (handBack) CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0);
    }
    g_cam = -1;
    g_k = 1.f;
    g_lostSince = 0;
}

void place(const Ped& me) {
    const Vector3 gc = CAM::GET_GAMEPLAY_CAM_COORD(), c = game::coords(me);
    const Vector3 d = game::vec(gc.x - c.x, gc.y - c.y, gc.z - c.z);
    const float len = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    const float k = len > 0.01f ? std::min(1.f, std::max(g_k, kNearest / len)) : 1.f;
    g_at = game::vec(c.x + d.x * k, c.y + d.y * k, c.z + d.z * k);
    CAM::SET_CAM_COORD(g_cam, g_at, FALSE);
    CAM::SET_CAM_ROT(g_cam, CAM::GET_GAMEPLAY_CAM_ROT(2), 2, FALSE);
    CAM::SET_CAM_FOV(g_cam, CAM::GET_GAMEPLAY_CAM_FOV());
}

bool create(const Ped& me, double now) {
    if (!game::nativeOk(kCreateCamera)) return false;
    if (!g_hash) {
        if (g_try.empty()) {
            util::Ini ini;
            ini.load(util::dataDir() + L"settings.ini");
            for (uint32_t h : {uint32_t(strtoul(ini.get("freecam_cam_hash", "0").c_str(), nullptr, 0)),
                               util::joaat("DEFAULT_SCRIPTED_CAMERA"), util::joaat("DEFAULT_SCRIPTED_FLY_CAMERA")})
                if (h && std::find(g_try.begin(), g_try.end(), h) == g_try.end()) g_try.push_back(h);
        }
        g_hash = g_try.front();
    }
    const int cam = CAM::CREATE_CAMERA(g_hash, FALSE);
    if (cam < 0) return false;
    g_cam = cam;
    g_k = 1.f;  // starts exactly where the game's camera is
    place(me);
    CAM::SET_CAM_ACTIVE(g_cam, TRUE);
    CAM::RENDER_SCRIPT_CAMS(TRUE, FALSE, 0, TRUE, FALSE, 0);
    g_verifyAt = now + 0.4;
    flag(true);
    return true;
}

bool onScreen() { return CAM::IS_CAM_RENDERING(g_cam) || game::dist(CAM::GET_FINAL_RENDERED_CAM_COORD(), g_at) < 2.f; }

// This camera type doesn't render: the next one, or none of them does.
void nextType() {
    destroy(true);
    if (!g_try.empty()) g_try.erase(g_try.begin());
    g_hash = 0;
    if (!g_try.empty()) return;
    g_pct = 100;
    flag(false);
    util::notify("Camera Distance: the game didn't take the closer camera");
}

bool wanted(const Ped& me) {
    return g_pct < 100 && game::exists(me) && !game::exists(game::vehicle()) && PED::IS_PED_ON_FOOT(me) && !ENTITY::IS_ENTITY_DEAD(me) &&
           !CAM::IS_AIM_CAM_ACTIVE() && !CAM::IS_FIRST_PERSON_AIM_CAM_ACTIVE() && !firstperson::on() && firstperson::mode() != 2 &&
           !CAM::IS_SCREEN_FADED_OUT();
}
}  // namespace

void row(ui::Menu& m) {
    m.integer("Camera Distance", &g_pct, 20, 100, 5, "%d%%",
              "Brings the camera closer on foot: handy when you're a small animal. 100%: the game's own camera.",
              [] { g_retryAt = 0; })
        .exp();
}

void release() {
    if (g_cam >= 0) destroy(true);
}

// The other camera is gone (the picture is the game's again, or stuck where ours was): hand back what we owe.
void settle() {
    const Vector3 seen = CAM::GET_FINAL_RENDERED_CAM_COORD();
    if (!CAM::IS_GAMEPLAY_CAM_RENDERING() && game::dist(seen, CAM::GET_GAMEPLAY_CAM_COORD()) > 0.5f && game::dist(seen, g_at) > 0.05f) return;
    g_owed = false;
    CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0);
}

void off() {
    release();
    if (g_owed) CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0);
    g_owed = false;
    g_pct = 100;
    flag(false);
}

void recoverAfterReload() {
    util::Ini ini;
    if (!ini.load(util::dataDir() + kStateFile) || ini.geti("closecam_active", 0) == 0) return;
    CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0);
    g_flag = true;
    flag(false);
    util::log("recovered the camera after an unload with Camera Distance on");
}

void tick(double now, float dt) {
    if (freecam::active()) {  // its script camera has the screen, and its end hands the view back
        if (g_cam >= 0) destroy(false);
        g_owed = false;
        return;
    }
    if (g_owed && now >= g_retryAt) { settle(); g_retryAt = now + 0.5; }
    if (g_cam < 0 && g_pct >= 100 && !g_owed) return flag(false);
    const Ped me = game::me();
    const bool want = wanted(me);
    if (g_cam < 0) {
        // Only from the plain gameplay view: a cutscene's or a mission's own camera stays on screen.
        if (!want || g_owed || now < g_retryAt || !CAM::IS_GAMEPLAY_CAM_RENDERING()) return;
        if (!create(me, now)) {
            g_retryAt = now + 1.0;
            nextType();
        }
        return;
    }
    if (!game::exists(me)) return destroy(true);
    // Closer within a third of a second, back a little faster.
    const float to = want ? float(g_pct) / 100.f : 1.f;
    g_k += (to - g_k) * (1.f - std::exp(-(want ? 8.f : 14.f) * std::max(0.f, std::min(0.1f, dt))));
    if (!want && (g_k > 0.97f || game::exists(game::vehicle()))) return destroy(true);
    place(me);
    if (!g_verified) {
        if (now < g_verifyAt) return;
        if (!onScreen()) return nextType();
        g_verified = true;
        util::log("closecam: camera type 0x%08X renders", g_hash);
        return;
    }
    if (onScreen()) { g_lostSince = 0; return; }
    if (g_lostSince == 0) g_lostSince = now;
    if (now - g_lostSince > 0.25) {  // another camera has the screen: let it, and look again in a second
        destroy(false);
        g_retryAt = now + 1.0;
    }
}
}  // namespace closecam
