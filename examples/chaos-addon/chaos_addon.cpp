// Chaos Addon: every few seconds a random effect hits you, most of them for a short time and then undone.
// By NaVAWU (github.com/NaVAWU), pull request #30.
// An example of an addon that changes the game itself: it calls ViceHook's natives from its tick (they run on
// Kerosene's UI fiber, where natives are fine but WAIT is not), stops its effects on "Turn Everything Off" (an
// event), and draws its own overlay unless clean recording mode is on (get_state). See docs\ADDONS.md.
// Build with build.bat (it needs the ViceHook SDK), then copy ChaosAddon.asi next to Kerosene.asi.
#define NOMINMAX  // windows.h (through the SDK) would turn std::max into a macro
#include "kerosene_addon.h"

#include <algorithm>
#include <stdio.h>
#include <stdlib.h>

#include "natives.h"  // ViceHook SDK: the natives, and main.h for drawRect and drawText

namespace {
const KeroseneApiV1* g_api = nullptr;
KeroItem g_masterItem = 0;
bool g_on = false;
int g_interval = 30;    // seconds between effects
int g_lengthPct = 100;  // how long timed effects last, in percent of their normal length
int g_pick = 0;         // the effect "Trigger Selected Effect" fires
double g_now = 0, g_next = 0;

struct Effect {
    const char* name;
    const char* desc;
    float seconds;  // 0: instant, nothing to undo
    void (*start)();
    void (*stop)();  // may be null
};

Ped self() { return PLAYER::PLAYER_PED_ID(); }
Entity mover() {
    const Vehicle v = PED::GET_VEHICLE_PED_IS_USING(self(), FALSE);
    return v.valid() ? v : self();
}
Vector3 vec(float x, float y, float z) { return Vector3{x, y, z, 0.f}; }

const Effect kEffects[] = {
    {"Low Gravity", "Gravity drops to the Low level.", 30.f, [] { MISC::SET_GRAVITY_LEVEL(1); }, [] { MISC::SET_GRAVITY_LEVEL(0); }},
    {"Zero Gravity", "Gravity off.", 20.f, [] { MISC::SET_GRAVITY_LEVEL(3); }, [] { MISC::SET_GRAVITY_LEVEL(0); }},
    {"Slow Motion", "The game runs at a third of its speed.", 20.f, [] { MISC::SET_TIME_SCALE(0.35f); }, [] { MISC::SET_TIME_SCALE(1.0f); }},
    {"Fast Forward", "The game runs one and a half times faster.", 20.f, [] { MISC::SET_TIME_SCALE(1.5f); }, [] { MISC::SET_TIME_SCALE(1.0f); }},
    {"Launch Into The Air", "You (or your vehicle) are thrown upwards.", 0.f, [] { ENTITY::SET_ENTITY_VELOCITY(mover(), vec(0.f, 0.f, 28.f)); }, nullptr},
    {"Explosion Ahead", "A small explosion 15 m in front of you.", 0.f,
     [] { FIRE::ADD_EXPLOSION(ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(self(), vec(0.f, 15.f, 0.f)), 0, 1.0f, TRUE, FALSE, 1.0f); }, nullptr},
    {"Midnight", "It becomes midnight.", 0.f, [] { CLOCK::SET_CLOCK_TIME(0, 0, 0, FALSE); }, nullptr},
    {"High Noon", "It becomes noon.", 0.f, [] { CLOCK::SET_CLOCK_TIME(12, 0, 0, FALSE); }, nullptr},
    {"Invisible", "You can't be seen.", 20.f, [] { ENTITY::SET_ENTITY_VISIBLE(self(), FALSE); }, [] { ENTITY::SET_ENTITY_VISIBLE(self(), TRUE); }},
    {"Full Heal", "Health back to full.", 0.f,
     [] { const Ped p = self(); ENTITY::SET_ENTITY_HEALTH(p, ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE), Entity{}, FALSE, FALSE); }, nullptr},
    {"Low Health", "Health drops to a fifth.", 0.f,
     [] { const Ped p = self(); ENTITY::SET_ENTITY_HEALTH(p, std::max(1, ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE) / 5), Entity{}, FALSE, FALSE); }, nullptr},
};
constexpr int kCount = int(sizeof(kEffects) / sizeof(kEffects[0]));
bool g_enabled[kCount];

struct Active { int idx; double end; };
Active g_active[kCount];
int g_activeCount = 0;
const char* g_last = nullptr;
double g_lastAt = -100;

bool isActive(int i) {
    for (int k = 0; k < g_activeCount; ++k) if (g_active[k].idx == i) return true;
    return false;
}

void startEffect(int i) {
    if (isActive(i)) return;
    const Effect& e = kEffects[i];
    e.start();
    g_last = e.name;
    g_lastAt = g_now;
    char msg[96];
    snprintf(msg, sizeof msg, "Chaos: %s", e.name);
    g_api->notify(g_api->context, msg);
    if (e.seconds > 0.f && e.stop) g_active[g_activeCount++] = {i, g_now + double(e.seconds) * g_lengthPct / 100.0};
}

void stopAll() {
    for (int k = 0; k < g_activeCount; ++k) kEffects[g_active[k].idx].stop();
    g_activeCount = 0;
}

void triggerRandom() {
    int pool[kCount], n = 0;
    for (int i = 0; i < kCount; ++i)
        if (g_enabled[i] && !isActive(i) && g_last != kEffects[i].name) pool[n++] = i;
    if (!n) return g_api->notify(g_api->context, "Chaos: no effect is switched on");
    startEffect(pool[rand() % n]);
}

void onMaster(void*, int32_t v) {
    g_on = v != 0;
    g_next = g_now + g_interval;
    if (!g_on) stopAll();
}
void onInterval(void*, int32_t v) { g_interval = v; }
void onLength(void*, int32_t v) { g_lengthPct = v; }
void onEnabled(void* user, int32_t v) { g_enabled[reinterpret_cast<intptr_t>(user)] = v != 0; }
void onPick(void*, int32_t v) { g_pick = v; }
void onTrigger(void*) { startEffect(g_pick); }
void onRandom(void*) { triggerRandom(); }
void onStop(void*) { stopAll(); }
void onNext(void*, char* out, uint32_t cap) { snprintf(out, cap, g_on ? "%.0f s" : "off", std::max(0.0, g_next - g_now)); }

// "Turn Everything Off" in Kerosene: undo what this addon applied and switch it off too.
void onEffectsOff(void*, const KeroEventV1*) {
    stopAll();
    g_on = false;
    g_api->item_set_toggle(g_api->context, g_masterItem, 0);
}

void onTick(void*, double dt) {
    g_now += dt;
    for (int k = 0; k < g_activeCount;) {
        if (g_now >= g_active[k].end) {
            kEffects[g_active[k].idx].stop();
            g_active[k] = g_active[--g_activeCount];
        } else {
            ++k;
        }
    }
    if (g_on && g_now >= g_next) {
        g_next = g_now + g_interval;
        triggerRandom();
    }
    // Top centre: a bar that drains until the next effect, then each running effect with its time left in numbers and
    // a small bar that drains too. Nothing in clean recording mode.
    if ((!g_on && !g_activeCount) || (g_api->get_state(g_api->context) & KEROSENE_STATE_CLEAN_MODE)) return;
    const float x0 = 0.38f, w = 0.24f, x1 = x0 + w;
    float y = 0.012f;
    if (g_on) {
        const double left = std::max(0.0, g_next - g_now);
        const float frac = std::max(0.f, std::min(1.f, float(left / g_interval)));
        drawRect(x0, y, w, 0.012f, 0x0A0713C8);
        drawRect(x0, y, w * frac, 0.012f, 0xB46CFFFF);
        char line[48];
        snprintf(line, sizeof line, "Next effect in %.0f s", left);
        drawText(line, 0.5f, y + 0.016f, 0.015f, 0xFFFFFFFF, 1);
        y += 0.045f;
    }
    if (g_last && g_now - g_lastAt < 4.0) {
        drawText(g_last, 0.5f, y, 0.022f, 0xFFFFFFFF, 1);
        y += 0.034f;
    }
    for (int k = 0; k < g_activeCount; ++k) {
        const Active& a = g_active[k];
        const double left = std::max(0.0, a.end - g_now);
        const float frac = std::max(0.f, std::min(1.f, float(left / (kEffects[a.idx].seconds * g_lengthPct / 100.0))));
        char num[24];
        snprintf(num, sizeof num, "%.0f s", left);
        drawRect(x0, y - 0.002f, w, 0.030f, 0x0A0713B0);
        drawRect(x0, y + 0.024f, w * frac, 0.004f, 0xFFD27AFF);
        drawText(kEffects[a.idx].name, x0 + 0.006f, y, 0.0155f, 0xFFFFFFFF, 0);
        drawText(num, x1 - 0.006f, y, 0.0155f, 0xFFD27AFF, 2);
        y += 0.036f;
    }
}
}  // namespace

extern "C" {
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out) {
    out->abi_major = KEROSENE_ADDON_ABI_MAJOR;
    out->abi_minor = 1;
    snprintf(out->id, sizeof out->id, "example.chaos-addon");
    snprintf(out->name, sizeof out->name, "Chaos Addon");
    snprintf(out->version, sizeof out->version, "1.0");
    return KEROSENE_OK;
}

KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* api) {
    if (api->abi_major != KEROSENE_ADDON_ABI_MAJOR || !KEROSENE_API_HAS(api, item_set_saved)) return KEROSENE_UNSUPPORTED_ABI;
    g_api = api;
    void* c = api->context;
    // init runs again when the addon is switched back on: start from a clean state (Chaos Mod off, nothing running).
    g_on = false;
    g_activeCount = 0;
    g_last = nullptr;
    g_next = g_now + g_interval;
    for (bool& b : g_enabled) b = true;
    api->register_tick(c, onTick, nullptr);
    api->subscribe(c, KEROSENE_EVENT_EFFECTS_OFF, onEffectsOff, nullptr);

    const KeroMenu page = api->menu_create(c, "Chaos Addon");
    const KeroMenu effects = api->menu_create(c, "Chaos Effects");
    const char* names[kCount];
    for (int i = 0; i < kCount; ++i) {
        names[i] = kEffects[i].name;
        const KeroItem t = api->add_toggle(c, effects, kEffects[i].name, kEffects[i].desc, 1, onEnabled, reinterpret_cast<void*>(intptr_t(i)));
        api->item_set_saved(c, t, 1);  // which effects are on is kept between sessions
    }
    api->add_header(c, page, "Chaos");
    g_masterItem = api->add_toggle(c, page, "Chaos Mod", "Every few seconds a random effect happens. Offline story mode only.", 0, onMaster, nullptr);
    api->add_header(c, page, "Timing");
    // The two numbers are kept between sessions. The Chaos Mod switch is not: it starts off every time, on purpose.
    api->item_set_saved(c, api->add_int(c, page, "New Effect Every", "Seconds between effects.", g_interval, 5, 120, 5, "%d s", onInterval, nullptr), 1);
    api->item_set_saved(c, api->add_int(c, page, "Timed Effect Length", "How long timed effects last, relative to normal.", g_lengthPct, 25, 300, 25, "%d%%", onLength, nullptr), 1);
    api->add_header(c, page, "Effects");
    api->add_info(c, page, "Next Effect In", "Time until the next random effect.", onNext, nullptr);
    api->add_link(c, page, "Effects", "Switch individual effects on or off.", effects);
    api->add_list(c, page, "Effect", "Pick one to fire by hand.", names, kCount, 0, onPick, nullptr);
    api->add_action(c, page, "Trigger Selected Effect", "Fire the effect above right now.", onTrigger, nullptr);
    api->add_action(c, page, "Trigger Random Effect", "Fire a random enabled effect right now.", onRandom, nullptr);
    api->add_action(c, page, "Stop All Effects", "Undo every running timed effect now.", onStop, nullptr);
    return KEROSENE_OK;
}

// Kerosene is unloading or the addon is switched off: leave the game as it was.
KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown(void) {
    if (g_api) stopAll();
    g_on = false;
    g_api = nullptr;
}
}
