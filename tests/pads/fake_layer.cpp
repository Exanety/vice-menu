// Kerosene - a stand-in for a layer that reads pads through XInput (VIctory, Ocean Drive, darner): pads_test.cpp loads
// it to check that Kerosene's XInput stubs go into such a module's imports and answer for a pad it doesn't read.
#include <windows.h>
#include <xinput.h>
extern "C" __declspec(dllexport) DWORD fakeGetState(DWORD i, XINPUT_STATE* s) { return XInputGetState(i, s); }
extern "C" __declspec(dllexport) DWORD fakeGetCaps(DWORD i, XINPUT_CAPABILITIES* c) { return XInputGetCapabilities(i, 0, c); }
extern "C" __declspec(dllexport) DWORD fakeSetState(DWORD i) {
    XINPUT_VIBRATION v{};
    return XInputSetState(i, &v);
}
BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }
// The keyboard, as a layer reads it: these imports get Kerosene's key stubs.
extern "C" __declspec(dllexport) SHORT fakeKey(int vk) { return GetAsyncKeyState(vk); }
extern "C" __declspec(dllexport) BOOL fakeKeyboard(BYTE* keys) { return GetKeyboardState(keys); }
extern "C" __declspec(dllexport) UINT fakeRaw(HRAWINPUT h, UINT cmd, void* data, UINT* size) {
    return GetRawInputData(h, cmd, data, size, sizeof(RAWINPUTHEADER));
}
