// A made-up launcher part for test_layer.bat: reads keys and pads itself, from a DLL next to the .exe, as Anachronic's hustler_game.dll does.
#include <windows.h>
#include <xinput.h>
extern "C" __declspec(dllexport) DWORD poll_pad(DWORD i, XINPUT_STATE* s) { return XInputGetState(i, s); }
extern "C" __declspec(dllexport) SHORT poll_key(int vk) { return GetAsyncKeyState(vk); }
extern "C" __declspec(dllexport) UINT poll_raw(HRAWINPUT h, void* d, UINT* n) { return GetRawInputData(h, RID_INPUT, d, n, sizeof(RAWINPUTHEADER)); }
