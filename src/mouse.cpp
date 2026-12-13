// The menu's mouse cursor, only there while something in the menu is picked with the mouse (the colour picker).
//
// In game the layer holds the mouse for the camera: the cursor is hidden and, in some layers, put back in the middle of
// the window all the time. So while the picker is open a low-level mouse hook takes the mouse's moves, buttons and wheel
// before the window gets them: the moves push a cursor of Kerosene's own (drawn by ui.cpp), and the camera, the weapon
// and the weapon wheel get nothing. A layer that reads raw input as well (Vodka) is covered by pads::kBlockMouse.
// If Windows' own cursor is showing already (the layer let it go: Vodka's F6), that one is used and left free to move;
// only its clicks are kept.
//
// Safe by itself: the hook exists only while the picker is open, runs on its own thread, and takes nothing once the
// game's frames stop (0.4 s) or another program's window is in front.
#include "core.h"

#ifdef _WIN32
#include <algorithm>
#include <atomic>

namespace mouse {
namespace {
std::atomic<bool> g_on{false};           // asked for by the last frame
std::atomic<ULONGLONG> g_until{0};       // ... which counts until then
std::atomic<bool> g_running{false};
std::atomic<bool> g_ready{false};        // the hook is in
std::atomic<bool> g_free{false};         // Windows' own cursor is showing: it moves, ours isn't drawn
std::atomic<float> g_x{0.5f}, g_y{0.5f}; // in the window: 0 to 1
std::atomic<float> g_cx{0.f}, g_cy{0.f}; // where the last click was
std::atomic<bool> g_left{false};
std::atomic<int> g_clicks{0};
int g_kept = 0;                          // hook thread: the buttons whose press was kept (their release is kept too)
HWND g_wnd = nullptr;                    // hook thread: the window in front, when it's the game's

bool ours() {
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    if (fg) GetWindowThreadProcessId(fg, &pid);
    g_wnd = fg && pid == GetCurrentProcessId() ? fg : nullptr;
    return g_wnd != nullptr;
}
bool holding() { return g_on.load() && GetTickCount64() < g_until.load() && ours(); }
bool cursorShows() {
    CURSORINFO ci{};
    ci.cbSize = sizeof(ci);
    return GetCursorInfo(&ci) && (ci.flags & CURSOR_SHOWING) && ci.hCursor;
}
float unit(float v) { return std::max(0.f, std::min(1.f, v)); }
bool windowSize(float* w, float* h) {
    RECT rc{};
    if (!g_wnd || !GetClientRect(g_wnd, &rc) || rc.right < 1 || rc.bottom < 1) return false;
    *w = float(rc.right);
    *h = float(rc.bottom);
    return true;
}
void place(POINT screen) {  // the free cursor
    float w, h;
    if (!windowSize(&w, &h) || !ScreenToClient(g_wnd, &screen)) return;
    g_x = unit(float(screen.x) / w);
    g_y = unit(float(screen.y) / h);
}

// The button of a message (bit), and whether it is a press.
int buttonOf(WPARAM m, DWORD data, bool* down) {
    *down = m == WM_LBUTTONDOWN || m == WM_RBUTTONDOWN || m == WM_MBUTTONDOWN || m == WM_XBUTTONDOWN;
    switch (m) {
    case WM_LBUTTONDOWN: case WM_LBUTTONUP: return 1;
    case WM_RBUTTONDOWN: case WM_RBUTTONUP: return 2;
    case WM_MBUTTONDOWN: case WM_MBUTTONUP: return 4;
    case WM_XBUTTONDOWN: case WM_XBUTTONUP: return HIWORD(data) == XBUTTON2 ? 16 : 8;
    default: return 0;
    }
}

LRESULT CALLBACK hookProc(int code, WPARAM m, LPARAM l) {
    if (code != HC_ACTION) return CallNextHookEx(nullptr, code, m, l);
    const auto& e = *reinterpret_cast<const MSLLHOOKSTRUCT*>(l);
    bool down = false;
    const int b = buttonOf(m, e.mouseData, &down);
    if (b && !down) {  // a release: ours if the press was, whatever happened since
        if (b == 1) g_left = false;
        if (!(g_kept & b)) return CallNextHookEx(nullptr, code, m, l);
        g_kept &= ~b;
        return 1;
    }
    if (!holding()) return CallNextHookEx(nullptr, code, m, l);
    if (b) {
        g_kept |= b;
        if (b == 1) {
            if (g_free.load()) place(e.pt);
            g_cx = g_x.load();
            g_cy = g_y.load();
            g_left = true;
            ++g_clicks;
        }
        return 1;
    }
    if (m == WM_MOUSEMOVE) {
        if (g_free.load()) {
            place(e.pt);
            return CallNextHookEx(nullptr, code, m, l);
        }
        // e.pt is where Windows' cursor would go; it stays where it is, and ours moves as far.
        POINT at{};
        float w, h;
        if (GetCursorPos(&at) && windowSize(&w, &h)) {
            g_x = unit(g_x.load() + float(e.pt.x - at.x) / w);
            g_y = unit(g_y.load() + float(e.pt.y - at.y) / h);
        }
        return 1;
    }
    if (m == WM_MOUSEWHEEL || m == WM_MOUSEHWHEEL) return 1;
    return CallNextHookEx(nullptr, code, m, l);
}

DWORD WINAPI threadMain(void* self) {
    // The hook's coordinates are in real pixels: measure the window the same way.
    using DpiFn = HANDLE(WINAPI*)(HANDLE);
    if (auto dpi = reinterpret_cast<DpiFn>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetThreadDpiAwarenessContext")))
        dpi(reinterpret_cast<HANDLE>(intptr_t(-4)));  // per monitor, v2
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);  // every mouse move on the PC waits for a hook
    g_kept = 0;
    if (ours()) {
        g_free = cursorShows();
        POINT p{};
        if (g_free.load()) {
            if (GetCursorPos(&p)) place(p);
        } else {
            // In the middle, so no edge of the screen (or of the layer's cursor clip) cuts a move short.
            RECT rc{};
            GetClientRect(g_wnd, &rc);
            p = {rc.right / 2, rc.bottom / 2};
            if (ClientToScreen(g_wnd, &p)) SetCursorPos(p.x, p.y);
        }
    }
    HHOOK hook = SetWindowsHookExW(WH_MOUSE_LL, hookProc, static_cast<HINSTANCE>(self), 0);
    if (!hook) util::log("mouse: no cursor for the colour picker (error %lu); the keys still work it", GetLastError());
    g_ready = hook != nullptr;
    while (hook && g_on.load() && GetTickCount64() < g_until.load() + 1000) {
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 30, QS_ALLINPUT);
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
        if (g_free.load() && ours() && !cursorShows()) g_free = false;  // the layer took its cursor back: ours from here
    }
    // A button still down: its release is ours too (for a moment; a release alone does nothing to the game).
    for (const ULONGLONG end = GetTickCount64() + 1500; hook && g_kept && GetTickCount64() < end;) {
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 30, QS_ALLINPUT);
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
    }
    g_ready = false;
    if (hook) UnhookWindowsHookEx(hook);
    g_left = false;
    if (!hook) Sleep(1000);  // not again every frame
    g_running = false;
    FreeLibraryAndExitThread(static_cast<HMODULE>(self), 0);
}
}  // namespace

void hold(float x, float y) {
    g_until = GetTickCount64() + 400;
    if (!g_on.exchange(true)) {
        g_x = x;
        g_y = y;
        g_clicks = 0;
        g_left = false;
        g_free = false;
    }
    if (g_running.load()) return;
    HMODULE self = nullptr;  // the thread's own reference to Kerosene.asi, so it is never unmapped under the hook
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&threadMain), &self)) return;
    g_running = true;
    if (HANDLE t = CreateThread(nullptr, 0, threadMain, self, 0, nullptr)) CloseHandle(t);
    else {
        g_running = false;
        FreeLibrary(self);
    }
}
void release() { g_on = false; }

State peek() {
    State s;
    s.on = g_on.load() && g_ready.load();
    s.draw = s.on && !g_free.load();
    s.x = g_x.load();
    s.y = g_y.load();
    s.down = g_left.load();
    s.cx = g_cx.load();
    s.cy = g_cy.load();
    return s;
}
State read() {
    State s = peek();
    s.clicked = g_clicks.exchange(0) > 0;
    return s;
}
}  // namespace mouse

#else  // not Windows (tests/sim): no mouse
namespace mouse {
void hold(float, float) {}
void release() {}
State peek() { return {}; }
State read() { return {}; }
}  // namespace mouse
#endif
