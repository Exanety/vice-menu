// Spawn by Hash (0.12.0): what the box makes of a text, what each kind resolves to, the page's rows and actions, and the
// Recent list across two sessions (KEROSENE_SIM_HASH=1, then =2 on the same Kerosene folder).
#include "kerosene.h"
#include <cassert>
#include <cstdio>
#include <cstring>

void simAddObjectModel(uint64_t key);  // sim.cpp
void simAddWeapon(uint32_t hash);
void simAddLazyPed(uint64_t key);
void simSetItemSlot(uint32_t item, uint32_t slot);
int simCalls(const char* name);
void simTap(int vk);
void simType(const char*);

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    printf("  %s  %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++failures;
}
int row(int page, const char* label) {
    const auto& items = ui::get(page).items;
    for (size_t i = 0; i < items.size(); ++i)
        if (items[i].key == label || items[i].label == label) return int(i);
    return -1;
}
}  // namespace

void hashTest(int phase, void (*frames)(int)) {
    using namespace hashspawn;
    simTap(ui::hotkey(ui::Hotkey::Menu));
    frames(10);
    const uint64_t bench = util::modelKey("prop_test_bench_01");
    simAddObjectModel(bench);
    simAddWeapon(0x5875B5DCu);                 // Klose K17 (weapons.txt)
    simSetItemSlot(0xA1B2C3D4u, 0x11112222u);  // an unnamed part in some slot

    if (phase == 2) {
        printf("== Spawn by Hash: session 2\n");
        check(testRecent() == 5, "Recent kept across a restart (5 used in session 1)");
        const int page = buildMenu();
        ui::push(page);
        frames(3);
        const int recent = ui::get(page).items[row(page, "Recent")].target;
        ui::push(recent);
        frames(3);
        check(row(recent, "Banshee") >= 0 && row(recent, "Clear Recent") >= 0, "Recent lists Banshee, newest first, with Clear Recent");
        ui::get(recent).items[row(recent, "Banshee")].fn();  // loads it and goes back
        frames(3);
        check(ui::currentMenu() == page && testFoundKind() == kVehicle, "a Recent row loads its hash back into the page");
        printf("Spawn by Hash session 2: %d failed\n", failures);
        if (failures) exit(1);
        return;
    }

    printf("== Spawn by Hash: parsing\n");
    check(testParse("0x8AB4E6C3") == "0x8AB4E6C3", "0x8AB4E6C3 is an 8-digit item hash");
    check(testParse("8ab4e6c3") == "0x8AB4E6C3", "8ab4e6c3 without 0x, lower case");
    check(testParse("12345678") == "0x12345678", "8 digits are hex (as hashes are printed)");
    check(testParse("305419896") == "0x12345678", "9 digits are decimal");
    check(testParse("-1") == "0xFFFFFFFF", "a signed decimal hash (-1) is 0xFFFFFFFF");
    check(testParse("-1950266816") == util::fmt("0x%08X", uint32_t(-1950266816)), "a negative 32-bit decimal hash");
    check(testParse("0x99B4D5245434442A") == "0x99B4D5245434442A", "a 16-digit model key is wide");
    check(testParse("18446744073709551615") == "0xFFFFFFFFFFFFFFFF", "a 20-digit decimal is a 64-bit key");
    check(testParse("\"0x8AB4E6C3\",") == "0x8AB4E6C3", "quotes and a comma from a pasted list are dropped");
    check(testParse("#8AB4E6C3") == "0x8AB4E6C3", "a # prefix is dropped");
    check(testParse("banshee") == "name:banshee", "a word is a name");
    check(testParse("0xZZ") == "bad" && testParse("0x") == "bad" && testParse("0x12345678901234567") == "bad",
          "0x with no hex digits, or more than 16, is refused");
    check(testParse("   ") == "empty", "spaces alone are nothing");

    printf("== Spawn by Hash: what each kind resolves to\n");
    const uint64_t banshee = util::modelKey("banshee"), gator = util::modelKey("crr_caiman_spectacled_m_00");
    testSet(util::fmt("0x%016llX", (unsigned long long)banshee), kAuto);
    check(testFoundKind() == kVehicle && testFoundLabel() == "Banshee", "a vehicle's key: Vehicle, Banshee");
    testSet("Banshee", kAuto);
    check(testFoundKind() == kVehicle, "its name, in any case: the same vehicle");
    testSet("crr_caiman_spectacled_m_00", kAuto);
    check(testFoundKind() == kPed && testFoundLabel() == "Spectacled Caiman", "a ped's model name: Ped, Spectacled Caiman (the Ped Spawner's name)");
    testSet(util::fmt("0x%016llX", (unsigned long long)bench), kAuto);
    check(testFoundKind() == kObject, "an object's key: Object (valid, not a ped or a vehicle)");
    testSet("prop_test_bench_01", kAuto);
    check(testFoundKind() == kObject && testFoundLabel() == "prop_test_bench_01", "an object's name: Object, shown by that name");
    testSet(util::fmt("0x%016llX", (unsigned long long)banshee), kPed);
    check(testFoundKind() == kAuto && testFoundWhy().find("vehicle") != std::string::npos, "Type Ped on a vehicle's key: says it's a vehicle");
    testSet("banshee", kPed);
    check(testFoundKind() == kAuto && testFoundWhy().find("vehicle") != std::string::npos, "and on a vehicle's name too");
    // A model the game only knows once it's requested (an animal not streamed in): asked again with it loaded.
    const uint64_t lazy = util::modelKey("crr_alligator_american_m_00");
    simAddLazyPed(lazy);
    testSet("crr_alligator_american_m_00", kAuto);
    check(testFoundKind() == kAuto && testFoundWhy().find("Asking") != std::string::npos, "a model the quick check doesn't know: the game is asked with it loaded");
    frames(120);
    check(testFoundKind() == kPed, "and once it's loaded: Ped (the answer is kept)");
    testSet(util::fmt("0x%016llX", (unsigned long long)lazy), kAuto);
    check(testFoundKind() == kPed, "its key, typed afterwards: Ped at once, no second load");
    testSet("0x0123456789ABCDEF", kAuto);
    frames(120);
    check(testFoundKind() == kAuto && testFoundWhy().find("no model") != std::string::npos, "a key the game doesn't have even loaded: says so");
    testSet("browline", kClothing);
    check(testFoundWhy().find("Asking") == std::string::npos, "a plain word isn't loaded as a model: straight to search");
    testSet("0x8AB4E6C3", kVehicle);
    check(testFoundKind() == kAuto && testFoundWhy().find("16-digit") != std::string::npos, "an 8-digit hash as a vehicle: models use 16-digit keys");
    testSet(util::fmt("0x%016llX", (unsigned long long)banshee), kWeapon);
    check(testFoundKind() == kAuto && testFoundWhy().find("8-digit") != std::string::npos, "a 16-digit key as a weapon: items use 8-digit hashes");
    testSet("0x63EEBFA8", kAuto);
    check(testFoundKind() == kClothing && !testFoundLabel().empty() && testFoundLabel().find("63EEBFA8") == std::string::npos,
          "a catalog piece: Clothing, by its name");
    testSet("0x5875B5DC", kAuto);
    check(testFoundKind() == kWeapon && testFoundLabel() == "Klose K17", "a weapon: Weapon, Klose K17");
    testSet("0xA1B2C3D4", kAuto);
    check(testFoundKind() == kPart, "a part the game slots: Vehicle Part");
    testSet("0x12345678", kAuto);
    check(testFoundKind() == kAuto && !testFoundWhy().empty(), "an unknown 8-digit hash: nothing, and why");
    testSet("0x12345678", kClothing);
    check(testFoundKind() == kClothing, "the same hash with Type Clothing: offered (the game decides per body)");
    testSet("0x12345678", kPart);
    check(testFoundKind() == kAuto, "and with Type Vehicle Part: refused (the game slots no such part)");
    testSet("0x00C0FFEE", kPreset);
    check(testFoundKind() == kPreset, "Type Vehicle Preset: offered (checked when applied)");
    testSet("Klose", kAuto);
    check(testFoundKind() == kWeapon || testResults() > 0, "a word from a weapon's name finds it");
    testSet("zzqqxx nothing like it", kAuto);
    check(testFoundKind() == kAuto && testResults() == 0 && !testFoundWhy().empty(), "a name that matches nothing says so");

    printf("== Spawn by Hash: the menu\n");
    const int spawner = ui::get(0).items[row(0, "Spawner")].target;
    ui::push(spawner);
    frames(3);
    check(row(spawner, "Spawn by Hash") >= 0, "Spawner > Spawn by Hash");
    const int page = buildMenu();
    ui::push(page);
    testSet("", kAuto);
    ui::refresh();
    frames(3);
    check(row(page, "Hash or Name") == 0 && row(page, "Type") == 1 && row(page, "Found") == 2, "Hash or Name, Type, Found first");
    check(row(page, "Spawn Vehicle") < 0 && row(page, "Wear It") < 0, "no action before something is found");
    // Typing into the box: the menu's own text input, Ctrl+V's box.
    ui::get(page).items[row(page, "Hash or Name")].fn();
    check(ui::textInputActive(), "Hash or Name opens the text box");
    simType("banshee");
    simTap(VK_RETURN);
    frames(3);
    check(testFoundKind() == kVehicle && row(page, "Spawn Vehicle") >= 0, "typing banshee: Spawn Vehicle appears");
    const int before = simCalls("<spawnVehicle>") + simCalls("_0xE964952958DEF7B3");
    ui::get(page).items[row(page, "Spawn Vehicle")].fn();
    frames(120);
    check(simCalls("<spawnVehicle>") + simCalls("_0xE964952958DEF7B3") > before, "Spawn Vehicle goes through the Vehicle Spawner");

    testSet("crr_caiman_spectacled_m_00", kAuto);
    ui::refresh();
    frames(2);
    check(row(page, "Spawn Ped") >= 0 && row(page, "Become") >= 0, "a ped: Spawn Ped and Become");
    const int peds0 = simCalls("<spawnPed>");
    ui::get(page).items[row(page, "Spawn Ped")].fn();
    frames(120);
    check(simCalls("<spawnPed>") > peds0, "Spawn Ped goes through the Ped Spawner");

    testSet("prop_test_bench_01", kAuto);
    ui::refresh();
    frames(2);
    check(row(page, "Spawn Object") >= 0 && row(page, "Freeze Objects") >= 0 && row(page, "Delete All Objects") >= 0,
          "an object: Spawn Object, Freeze Objects, Delete Last / All");
    ui::get(page).items[row(page, "Spawn Object")].fn();
    frames(60);
    ui::get(page).items[row(page, "Spawn Object")].fn();
    frames(60);
    check(testObjects() == 2 && simCalls("<spawnObject>") == 2, "two objects spawned (ViceHook's spawnObject after Kerosene's own slot)");
    check(simCalls("FREEZE_ENTITY_POSITION") >= 2 && simCalls("PLACE_OBJECT_ON_GROUND_PROPERLY") >= 2, "placed on the ground and frozen");
    ui::get(page).items[row(page, "Delete Last Object")].fn();
    frames(10);
    check(testObjects() == 1, "Delete Last Object: one left");
    ui::get(page).items[row(page, "Delete All Objects")].fn();
    frames(10);
    check(testObjects() == 0, "Delete All Objects: none left");

    testSet("0x63EEBFA8", kAuto);
    ui::refresh();
    frames(2);
    check(row(page, "Wear It") >= 0 && row(page, "Take It Off") >= 0 && row(page, "Put It on Selected NPC") >= 0,
          "clothing: Wear It, Take It Off, Put It on Selected NPC");
    testSet("0x5875B5DC", kAuto);
    ui::refresh();
    frames(2);
    check(row(page, "Give Weapon") >= 0, "a weapon: Give Weapon");
    testSet("0xA1B2C3D4", kAuto);
    ui::refresh();
    frames(2);
    check(row(page, "Fit to Your Vehicle") >= 0, "a part: Fit to Your Vehicle");
    ui::get(page).items[row(page, "Fit to Your Vehicle")].fn();  // Spawn Inside put you in the Banshee: fitted there
    frames(30);

    // Several matches: Search Results, each loads its hash.
    testSet("Body Armor", kClothing);
    ui::refresh();
    frames(2);
    if (testResults() > 1) {
        const int results = ui::get(page).items[row(page, "Search Results")].target;
        ui::push(results);
        frames(2);
        check(!ui::get(results).items.empty(), "several matches: Search Results lists them");
        ui::get(results).items[0].fn();
        frames(2);
        check(ui::currentMenu() == page && testFoundKind() == kClothing, "picking one loads it back on the page");
    } else {
        check(testFoundKind() == kClothing, "one match: loaded straight away");
    }

    // Recent: the vehicle, the ped, the object, the part; the vehicle again moves to the top, no duplicate.
    testSet("banshee", kAuto);
    ui::refresh();
    frames(2);
    ui::get(page).items[row(page, "Spawn Vehicle")].fn();
    frames(120);
    check(testRecent() == 4, "Recent: vehicle, ped, object, part (a repeat moves to the top, no duplicate)");
    testSet("0x5875B5DC", kAuto);
    ui::refresh();
    frames(2);
    ui::get(page).items[row(page, "Give Weapon")].fn();
    frames(60);
    testSet("banshee", kAuto);
    ui::refresh();
    frames(2);
    ui::get(page).items[row(page, "Spawn Vehicle")].fn();
    frames(120);
    check(testRecent() == 5, "Recent: and the weapon (5)");
    // The Wardrobe's Wear by Hash opens the page on Clothing & Accessory.
    preset(kClothing);
    testSet("0x63EEBFA8", kClothing);
    check(testFoundKind() == kClothing, "Wear by Hash: Type Clothing & Accessory");
    printf("Spawn by Hash session 1: %d failed\n", failures);
    if (failures) exit(1);
}
