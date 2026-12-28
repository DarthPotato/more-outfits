// Offline test: holding input back when the launcher reads it in a DLL next to its .exe, and the game gets no GameInput. layer.exe
#define NOMINMAX
#include <windows.h>
#include <xinput.h>
#define REN_SCREEN test_screen
static bool test_screen(SIZE* s) { s->cx = 1920; s->cy = 1080; return true; }
#include "../src/moreoutfits.cpp"
static int bad = 0;
#define OK(x) do { bool ok_ = (x); if (!ok_) { bad++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)
int main() {
    HMODULE l = LoadLibraryW(L"fake_layer.dll"), x = GetModuleHandleW(L"xinput1_4.dll"); OK(l && x); if (!l || !x) return 1;
    auto pad = (DWORD (*)(DWORD, XINPUT_STATE*))GetProcAddress(l, "poll_pad"); auto key = (SHORT (*)(int))GetProcAddress(l, "poll_key"); auto* g = (XINPUT_STATE*)GetProcAddress(x, "g_pad"); OK(pad && key && g);
    XINPUT_STATE s; g[0].dwPacketNumber = 7; g[0].Gamepad.wButtons = XINPUT_GAMEPAD_X; g[0].Gamepad.sThumbRY = 5000; OK(!pad(0, &s) && s.Gamepad.wButtons == XINPUT_GAMEPAD_X);
    g_game = (u8*)GetModuleHandleW(0);  // no GameInput in it, as when the launcher has none for the game
    shield::hold(60000); const int n = shield::up(g_game); printf("%d held in %ls\n", n, shield::g_where);
    OK(n == 3 && !wcscmp(shield::g_where, L"fake_layer.dll") && shield::has_pad() && !shield::o_pad);
    // the pad: the launcher gets nothing, the window gets it all
    ren::V.textLabelGet = [](uint32_t k, char* b, int n) { for (auto& p : ren::pre::ALL) if (p.name == k) return snprintf(b, n, "Name %08X", k); return 0; }; ren::g_who = 0xD058819F; ren::g_was = ren::GENERIC; ren::pre::read();
    using namespace ren; g_text.clear(); g_all = false; pre::g_on = false; g_padLast = true; pad::begin(); OK(pad::g_on);
    auto poll = [&](WORD b) { g[0].Gamepad.wButtons = b; g[0].dwPacketNumber++; bool none = true; for (DWORD i = 0; i < 4; i++) if (!pad(i, &s)) none &= !s.Gamepad.wButtons && !s.Gamepad.sThumbLX && !s.Gamepad.sThumbLY && !s.Gamepad.sThumbRY && s.dwPacketNumber != g[i].dwPacketNumber; ren::pad::tick(); return none; };
    OK(poll(XINPUT_GAMEPAD_X) && poll(0)); OK(poll(XINPUT_GAMEPAD_A) && g_text == L"A"); OK(poll(XINPUT_GAMEPAD_A) && g_text == L"A"); OK(poll(0));  // the button that opened the window doesn't count; held is not pressed again
    poll(XINPUT_GAMEPAD_DPAD_RIGHT); poll(0); poll(XINPUT_GAMEPAD_A); OK(g_text == L"Ab"); poll(0);
    g[0].Gamepad.sThumbLX = -30000; OK(poll(0)); g[0].Gamepad.sThumbLX = 0; poll(0); poll(XINPUT_GAMEPAD_A); OK(g_text == L"Aba"); poll(0);
    poll(XINPUT_GAMEPAD_BACK); OK(pre::g_on); poll(0); poll(XINPUT_GAMEPAD_B); OK(!pre::g_on && !ren::g_done); poll(0);
    g[1].Gamepad.wButtons = XINPUT_GAMEPAD_Y; poll(0); OK(g_text == L"Aba "); g[1].Gamepad.wButtons = 0; poll(0);  // the second pad works too
    poll(XINPUT_GAMEPAD_START); OK(ren::g_done == 1); ren::g_done = 0;
    // closed: everything as before
    shield::hold(0); Sleep(20); OK(!pad(0, &s) && s.Gamepad.wButtons == XINPUT_GAMEPAD_START && s.Gamepad.sThumbRY == 5000 && s.dwPacketNumber == g[0].dwPacketNumber);
    shield::down(); OK(!shield::has_pad()); shield::hold(60000); OK(!pad(0, &s) && s.Gamepad.wButtons == XINPUT_GAMEPAD_START); OK(shield::up(g_game) == 3 && !pad(0, &s) && !s.Gamepad.wButtons); shield::down();
    printf(bad ? "%d FAILED\n" : "PASS\n", bad); return bad != 0;
}
