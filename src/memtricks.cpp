// VICE: options that change the game's code while they're on (game build 1.0.2.1 only). Every spot is checked byte for byte
// before it's written and put back as it was; on another build, or other bytes, nothing is written and the row says so.
//   Armed While Prone: two 8-byte stores, the item and use checks that stand you up when you hold a weapon lying down.
//     Addresses and bytes from worldsmith-prone-firing by Zyder99 (GPL-3.0, based on worldsmith by worldsmithh), checked
//     against the game exe; this code is VICE's own.
//   Karma Changes: a jump at the start of the function every karma change goes through (apply, 0x2848910: record in rcx,
//     event id in edx, amount in xmm2), the amount scaled there. Method, addresses and the notice events from Karma
//     Control by fartcannon420 (MIT, see THIRD-PARTY.txt).
//   No Idle Camera: one compare in the gameplay camera's idle check (VICE's own find, below).
//   Witness Reports: three numbers in the game's crime report settings (VICE's own find, below; the same object and
//     offsets as Menyoo DX12's police response delay).
#include "kerosene.h"

#include <cstring>

namespace memtricks {
namespace {
bool onBuild() { return getGameVersion() == KEROSENE_GAME_BUILD && getGameBase() != nullptr; }
uintptr_t base() { return reinterpret_cast<uintptr_t>(getGameBase()); }

// One aligned 8-byte compare-and-swap in code: a game thread sees the old or the new bytes, never half of each.
bool swap8(uintptr_t at, const uint8_t* from, const uint8_t* to) {
    LONG64 f, t;
    memcpy(&f, from, 8);
    memcpy(&t, to, 8);
    DWORD old = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(at), 8, PAGE_EXECUTE_READWRITE, &old)) return false;
    bool ok = false;
    __try {
        ok = InterlockedCompareExchange64(reinterpret_cast<volatile LONG64*>(at), t, f) == f;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
    }
    DWORD tmp = 0;
    VirtualProtect(reinterpret_cast<void*>(at), 8, old, &tmp);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(at), 8);
    return ok;
}

bool same(uintptr_t at, const uint8_t* bytes, size_t n) {
    __try {
        return memcmp(reinterpret_cast<const void*>(at), bytes, n) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// ---- Armed While Prone ----
struct Patch { uintptr_t rva; uint8_t orig[8], put[8]; };
const Patch kProne[2] = {
    // the item check: "can this be held lying down?" answers yes (mov al, 1; ret)
    {0x0077D0E0, {0xBA, 0x26, 0x00, 0x00, 0x00, 0x45, 0x31, 0xC0}, {0xB0, 0x01, 0xC3, 0x90, 0x90, 0x45, 0x31, 0xC0}},
    // the use check: its jnz becomes a jmp
    {0x00C7B0E8, {0x59, 0xFF, 0x84, 0xC0, 0x75, 0x40, 0x4C, 0x89}, {0x59, 0xFF, 0x84, 0xC0, 0xEB, 0x40, 0x4C, 0x89}},
};
const uint8_t kItemTail[5] = {0xE9, 0xB3, 0xFB, 0xFF, 0xFF};  // the jmp after the item check's first 8 bytes
bool g_armedOn = false;

// ---- Karma Changes ----
using ApplyFn = void (*)(void*, uint32_t, float);
constexpr uintptr_t kApplyRva = 0x2848910;
const uint8_t kApplyPrologue[19] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53,  // push r15 ... rbx
                                    0x48, 0x81, 0xEC, 0x58, 0x01, 0x00, 0x00};                            // sub rsp, 0x158
constexpr uint32_t kNoticeUp = 0x8A530A2Du, kNoticeDown = 0x483D975Du;  // events of each sign the game takes with any amount
ApplyFn g_apply = nullptr;
volatile LONG g_mode = 0;
bool g_hooked = false, g_hookFailed = false;

void karmaDetour(void* record, uint32_t event, float amount) {
    const LONG mode = g_mode;
    float m = 1.f;
    if (mode == 1) m = 0.f;                            // Never
    else if (mode == 2) m = amount < 0.f ? -1.f : 1.f;  // Only Up: losses become gains
    else if (mode == 3) m = -1.f;                      // Inverted
    const float a = amount * m;
    uint32_t send = event;  // the notice follows the event's sign: a flipped change goes under one of the new sign
    if (amount != 0.f && a != 0.f && ((a > 0.f) != (amount > 0.f))) send = a > 0.f ? kNoticeUp : kNoticeDown;
    g_apply(record, send, a);
}

bool hookKarma() {
    if (g_hooked) return true;
    if (g_hookFailed || !onBuild()) return false;
    auto* target = reinterpret_cast<uint8_t*>(base() + kApplyRva);
    if (!same(uintptr_t(target), kApplyPrologue, sizeof kApplyPrologue)) {
        g_hookFailed = true;
        util::log("memtricks: karma apply has other bytes, not hooked");
        return false;
    }
    // The first 19 bytes (whole instructions, none rip-relative), then a jump back.
    auto* tramp = static_cast<uint8_t*>(VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!tramp) { g_hookFailed = true; return false; }
    memcpy(tramp, kApplyPrologue, sizeof kApplyPrologue);
    uint8_t* j = tramp + sizeof kApplyPrologue;
    j[0] = 0xFF, j[1] = 0x25;
    memset(j + 2, 0, 4);  // jmp [rip+0]
    const uint64_t back = uint64_t(target) + sizeof kApplyPrologue;
    memcpy(j + 6, &back, 8);
    FlushInstructionCache(GetCurrentProcess(), tramp, 64);
    g_apply = reinterpret_cast<ApplyFn>(tramp);

    uint8_t patch[14] = {0xFF, 0x25, 0, 0, 0, 0};
    const uint64_t to = reinterpret_cast<uint64_t>(&karmaDetour);
    memcpy(patch + 6, &to, 8);
    DWORD old = 0;
    if (!VirtualProtect(target, sizeof patch, PAGE_EXECUTE_READWRITE, &old)) { g_hookFailed = true; return false; }
    memcpy(target, patch, sizeof patch);
    DWORD tmp = 0;
    VirtualProtect(target, sizeof patch, old, &tmp);
    FlushInstructionCache(GetCurrentProcess(), target, sizeof patch);
    g_hooked = true;
    util::log("memtricks: karma apply hooked");
    return true;
}
}  // namespace

bool armedProneSupported() {
    if (!onBuild()) return false;
    const uintptr_t b = base();
    for (const Patch& p : kProne)
        if (!same(b + p.rva, g_armedOn ? p.put : p.orig, 8)) return false;
    return same(b + kProne[0].rva + 8, kItemTail, sizeof kItemTail);
}

bool setArmedProne(bool on) {
    if (on == g_armedOn) return true;
    if (!onBuild()) return false;
    const uintptr_t b = base();
    if (on) {
        if (!armedProneSupported()) return false;
        if (!swap8(b + kProne[0].rva, kProne[0].orig, kProne[0].put)) return false;
        if (!swap8(b + kProne[1].rva, kProne[1].orig, kProne[1].put)) {
            swap8(b + kProne[0].rva, kProne[0].put, kProne[0].orig);
            return false;
        }
    } else {
        for (const Patch& p : kProne) swap8(b + p.rva, p.put, p.orig);
    }
    g_armedOn = on;
    return true;
}

bool karmaSupported() {
    if (g_hooked) return true;
    return !g_hookFailed && onBuild() && same(base() + kApplyRva, kApplyPrologue, sizeof kApplyPrologue);
}

int* karmaMode() {
    static int mode = 0;
    return &mode;
}

void karmaChanged() {
    const int mode = *karmaMode();
    if (mode != 0 && !hookKarma()) {
        *karmaMode() = 0;
        return util::notify("Karma Changes needs game build 1.0.2.1");
    }
    InterlockedExchange(&g_mode, mode);
}

// ---- No Idle Camera ----
// The gameplay camera's idle check (0x420DE10, run every frame) counts how long you've done nothing (+0xA7C) and starts
// the slow idle camera (+0xA90) once that passes the camera's limit: cmp edi, [rax+rdx] at 0x420DEF7, then seta. Ours
// is cmp edi, edi, so the answer is always "not yet". The idle time still counts, so with this off again it works as before.
namespace {
constexpr uintptr_t kIdleRva = 0x420DEF8;  // the cmp's operand bytes; its opcode 3B is the byte before
const uint8_t kIdleOp = 0x3B;
const uint8_t kIdleOrig[8] = {0x3C, 0x10, 0x0F, 0x97, 0x86, 0x90, 0x0A, 0x00};  // [rax+rdx]; seta byte [rsi+0xA90]
const uint8_t kIdlePut[8] = {0xFF, 0x90, 0x0F, 0x97, 0x86, 0x90, 0x0A, 0x00};   // edi; nop
bool g_noIdle = false, g_idleOn = false;
}  // namespace

bool idleCamSupported() {
    if (g_idleOn) return true;
    return onBuild() && same(base() + kIdleRva - 1, &kIdleOp, 1) && same(base() + kIdleRva, kIdleOrig, 8);
}
bool* noIdleCam() { return &g_noIdle; }

void idleCamChanged() {
    if (g_noIdle == g_idleOn) return;
    bool ok = onBuild() && same(base() + kIdleRva - 1, &kIdleOp, 1);
    if (ok) ok = g_noIdle ? swap8(base() + kIdleRva, kIdleOrig, kIdlePut) : swap8(base() + kIdleRva, kIdlePut, kIdleOrig);
    if (ok) {
        g_idleOn = g_noIdle;
        util::log("memtricks: idle camera check %s", g_idleOn ? "changed" : "back");
    } else {
        g_noIdle = g_idleOn;
        util::notify("No Idle Camera needs game build 1.0.2.1");
    }
}

// ---- Witness Reports ----
// The crime report settings: an object in .data at 0x7F03270 (its vtable 0x63B81C0 at +0, group hash 0x555CFAE6 at +8),
// found by its parser fields DropOldCrimesDelay (+0x10, 35000 ms), MinReportDelay (+0x1C, 7000) and MaxReportDelay
// (+0x20, 9000), and checked against the code that reads them. A witness calls the police after a random wait between
// the two; a crime older than the first is forgotten. The game's own values are kept and put back.
namespace {
constexpr uintptr_t kCrimeRva = 0x7F03270, kCrimeVtbl = 0x63B81C0;
constexpr uint32_t kCrimeHash = 0x555CFAE6;
int g_witness = 0, g_witnessSet = 0;
int32_t g_vanilla[3] = {};  // drop old, min, max
bool g_haveVanilla = false;
double g_nextWitness = 0;

int32_t* crimeFields() {  // +0x10, or nullptr when the object isn't what we expect
    if (!onBuild()) return nullptr;
    const uintptr_t o = base() + kCrimeRva;
    __try {
        if (*reinterpret_cast<const uintptr_t*>(o) != base() + kCrimeVtbl || *reinterpret_cast<const uint32_t*>(o + 8) != kCrimeHash)
            return nullptr;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
    return reinterpret_cast<int32_t*>(o + 0x10);
}

bool writeCrime(int32_t* f, int32_t drop, int32_t mn, int32_t mx) {
    __try {
        if (f[0] != drop) f[0] = drop;
        if (f[3] != mn) f[3] = mn;
        if (f[4] != mx) f[4] = mx;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool applyWitness(int mode) {
    int32_t* f = crimeFields();
    if (!f) return false;
    if (!g_haveVanilla) {
        __try {
            g_vanilla[0] = f[0], g_vanilla[1] = f[3], g_vanilla[2] = f[4];
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
        g_haveVanilla = true;
        util::log("memtricks: crime reports %d / %d-%d ms", g_vanilla[0], g_vanilla[1], g_vanilla[2]);
    }
    const int32_t drop = g_vanilla[0];
    switch (mode) {
    case 1: return writeCrime(f, drop, 0, 0);                                          // at once
    case 2: return writeCrime(f, (std::max)(drop, int32_t(41000)), 30000, 36000);      // remembered past the wait
    case 3: return writeCrime(f, (std::max)(drop, int32_t(135000)), 120000, 130000);
    case 4: return writeCrime(f, drop, 600000, 600000);                                // forgotten before the call
    default: return writeCrime(f, g_vanilla[0], g_vanilla[1], g_vanilla[2]);
    }
}
}  // namespace

bool witnessSupported() { return crimeFields() != nullptr || (onBuild() && !g_haveVanilla); }
int* witnessMode() { return &g_witness; }

void witnessChanged() {
    if (g_witness == g_witnessSet) return;
    if (!applyWitness(g_witness)) {
        g_witness = g_witnessSet;
        return util::notify("Witness Reports needs game build 1.0.2.1");
    }
    g_witnessSet = g_witness;
}

void tick(double now) {  // twice a second while Witness Reports is ours: the game may load its settings again
    if (!g_witnessSet || now < g_nextWitness) return;
    g_nextWitness = now + 0.5;
    applyWitness(g_witnessSet);
}

// The plugin is going (ViceHook reload, game exit): the game's own bytes back everywhere, so nothing jumps into this DLL.
void shutdown() {
    setArmedProne(false);
    if (g_idleOn) { g_noIdle = false; idleCamChanged(); }
    if (g_witnessSet) { g_witness = 0; witnessChanged(); }
    InterlockedExchange(&g_mode, 0);
    if (!g_hooked) return;
    auto* target = reinterpret_cast<uint8_t*>(base() + kApplyRva);
    DWORD old = 0;
    if (!VirtualProtect(target, 14, PAGE_EXECUTE_READWRITE, &old)) return;
    memcpy(target, kApplyPrologue, 14);
    DWORD tmp = 0;
    VirtualProtect(target, 14, old, &tmp);
    FlushInstructionCache(GetCurrentProcess(), target, 14);
    g_hooked = false;
}

void reset() {
    setArmedProne(false);
    if (g_idleOn) { g_noIdle = false; idleCamChanged(); }
    if (g_witnessSet) { g_witness = 0; witnessChanged(); }
    *karmaMode() = 0;
    InterlockedExchange(&g_mode, 0);  // the hook stays, passing every change through unchanged
}
}  // namespace memtricks
