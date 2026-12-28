// xinput1_4.dll for test_layer.bat: two pads, the test sets what they hold.
#include <windows.h>
#include <xinput.h>
extern "C" __declspec(dllexport) XINPUT_STATE g_pad[2] = {};
extern "C" DWORD WINAPI fake_get(DWORD i, XINPUT_STATE* s) { if (i > 1) return ERROR_DEVICE_NOT_CONNECTED; *s = g_pad[i]; return 0; }
extern "C" DWORD WINAPI fake_set(DWORD, XINPUT_VIBRATION*) { return 0; }
