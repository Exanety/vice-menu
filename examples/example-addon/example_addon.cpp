// Example Addon: a small Kerosene addon with one of each kind of item, events, a changing list, its data folder and
// an added vehicle. See docs\ADDONS.md. By NaVAWU (github.com/NaVAWU), pull request #30.
// Build with build.bat, then copy ExampleAddon.asi next to Kerosene.asi in the mods folder.
#include "kerosene_addon.h"

#include <stdio.h>
#include <string.h>

namespace {
const KeroseneApiV1* g_api = nullptr;
double g_seconds = 0;
bool g_counting = true;
int g_speed = 1;
int g_unit = 0;  // 0 seconds, 1 minutes
char g_name[64] = "Timer";
KeroMenu g_eventsPage = 0;
char g_recent[5][96];  // the latest events, newest first
int g_recentCount = 0;

void onHello(void*) { g_api->notify(g_api->context, "Hello from the example addon"); }
void onCounting(void*, int32_t v) { g_counting = v != 0; }
void onSpeed(void*, int32_t v) { g_speed = v; }
void onUnit(void*, int32_t v) { g_unit = v; }
void onName(void*, const char* v) { snprintf(g_name, sizeof g_name, "%s", v); }
void onReset(void*) { g_seconds = 0; }

void onTick(void*, double dt) {
    if (g_counting) g_seconds += dt * g_speed;
}

void onCounterText(void*, char* out, uint32_t capacity) {
    if (g_unit == 0) snprintf(out, capacity, "%s: %.1f s", g_name, g_seconds);
    else snprintf(out, capacity, "%s: %.2f min", g_name, g_seconds / 60.0);
}

// Runs on the worker fiber, where a job could call natives and wait for the game.
void job(void*) { g_api->log(g_api->context, KEROSENE_LOG_INFO, "the job ran on the worker fiber"); }

void onJob(void*) {
    if (g_api->post_job(g_api->context, "Example job", job, nullptr) == KEROSENE_QUEUE_FULL)
        g_api->notify(g_api->context, "Too many jobs waiting");
}

// Events arrive on the UI fiber, like every callback. The page lists the latest few.
void showRecent() {
    g_api->menu_clear(g_api->context, g_eventsPage);  // a list that changes is rebuilt this way
    for (int i = 0; i < g_recentCount; ++i) g_api->add_info(g_api->context, g_eventsPage, g_recent[i], "", nullptr, nullptr);
    if (!g_recentCount) g_api->add_info(g_api->context, g_eventsPage, "Nothing yet: teleport or spawn a car.", "", nullptr, nullptr);
}

void onEvent(void*, const KeroEventV1* e) {
    char line[96] = "";
    if (e->type == KEROSENE_EVENT_ENTITY_SPAWNED) snprintf(line, sizeof line, "Spawned a %s", static_cast<const KeroEntitySpawnedV1*>(e->data)->kind == KEROSENE_ENTITY_VEHICLE ? "vehicle" : "ped");
    else if (e->type == KEROSENE_EVENT_TELEPORTED) {
        const KeroTeleportedV1* t = static_cast<const KeroTeleportedV1*>(e->data);
        snprintf(line, sizeof line, "Teleported to %.0f, %.0f", t->x, t->y);
    } else if (e->type == KEROSENE_EVENT_EFFECTS_OFF) snprintf(line, sizeof line, "Everything switched off");
    else return;
    memmove(g_recent[1], g_recent[0], sizeof g_recent - sizeof g_recent[0]);
    snprintf(g_recent[0], sizeof g_recent[0], "%s", line);
    if (g_recentCount < 5) ++g_recentCount;
    showRecent();
}

// Crashes this addon on purpose. Kerosene catches it; the third one inside 30 seconds switches the addon off.
void onCrash(void*) { *static_cast<volatile int*>(nullptr) = 1; }
}  // namespace

extern "C" {
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out) {
    out->abi_major = KEROSENE_ADDON_ABI_MAJOR;
    out->abi_minor = 1;
    snprintf(out->id, sizeof out->id, "example.example-addon");
    snprintf(out->name, sizeof out->name, "Example Addon");
    snprintf(out->version, sizeof out->version, "1.0");
    return KEROSENE_OK;
}

KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* api) {
    if (api->size < sizeof(KeroseneApiV1)) return KEROSENE_UNSUPPORTED_ABI;
    g_api = api;
    void* c = api->context;

    api->register_tick(c, onTick, nullptr);
    const KeroMenu page = api->menu_create(c, "Example Addon");
    const KeroMenu more = api->menu_create(c, "More");

    // Headings, a text prompt and saved values need the newer API table: check it, so the addon still loads on an older Kerosene.
    const bool newer = KEROSENE_API_HAS(api, item_set_saved);
    if (newer) api->add_header(c, page, "Counter");
    api->add_action(c, page, "Say Hello", "Shows a message in the corner.", onHello, nullptr);
    const KeroItem count = api->add_toggle(c, page, "Count", "Counts while on.", 1, onCounting, nullptr);
    const KeroItem speed = api->add_int(c, page, "Speed", "How fast the counter runs.", 1, 1, 10, 1, "x%d", onSpeed, nullptr);
    const char* units[] = {"Seconds", "Minutes"};
    const KeroItem unit = api->add_list(c, page, "Unit", "What the counter shows.", units, 2, 0, onUnit, nullptr);
    api->add_info(c, page, "Counter", "The time counted.", onCounterText, nullptr);
    api->add_action(c, page, "Reset Counter", "Back to zero.", onReset, nullptr);
    if (newer) {
        const KeroItem name = api->add_text_input(c, page, "Counter Name", "A name shown with the counter.", "Name the counter:", g_name, onName, nullptr);
        // These keep their values between sessions: Kerosene stores them and calls the callbacks with them on the next tick.
        const KeroItem saved[] = {count, speed, unit, name};
        for (KeroItem h : saved) api->item_set_saved(c, h, 1);
        api->add_header(c, page, "Tools");
    }
    api->add_action(c, page, "Run a Job", "Runs a function on the worker fiber (see ViceHook.log).", onJob, nullptr);
    api->add_link(c, page, "More", "A second page.", more);

    // Newer features: check the table has them, so the addon still loads on an older Kerosene.
    if (KEROSENE_API_HAS(api, get_data_dir)) {
        g_eventsPage = api->menu_create(c, "Events");
        api->add_link(c, page, "Events", "The latest events Kerosene told this addon about.", g_eventsPage);
        showRecent();
        const uint32_t events[] = {KEROSENE_EVENT_ENTITY_SPAWNED, KEROSENE_EVENT_TELEPORTED, KEROSENE_EVENT_EFFECTS_OFF};
        for (uint32_t t : events) api->subscribe(c, t, onEvent, nullptr);

        char dir[512];
        if (api->get_data_dir(c, dir, sizeof dir) == KEROSENE_OK) api->add_info(c, more, "Data folder", dir, nullptr, nullptr);
        if (KEROSENE_API_HAS(api, add_data)) api->add_data(c, KEROSENE_DATA_VEHICLE, "Examples", "buffalo", 0);  // shows as "Example Addon: Examples"
    }

    api->add_action(c, more, "Crash This Addon", "Tests the fault guard: three crashes in 30 seconds switch the addon off.", onCrash, nullptr);
    return KEROSENE_OK;
}

KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown(void) { g_api = nullptr; }
}
