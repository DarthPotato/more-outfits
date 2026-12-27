// A made-up ViceHook.dll for reload.cpp: what the plugin asks for, and what a plugin reload does.
#define NOMINMAX
#include <windows.h>
#include <vector>
#include <string>
#include <algorithm>
#define API extern "C" __declspec(dllexport)
typedef void (*KeyFn)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL);
struct Script { HMODULE m; void (*fn)(); }; struct Page { HMODULE m; std::string title; int items; };
static std::vector<Script> s_; static std::vector<KeyFn> k_; static std::vector<Page> p_; static void* game_ = 0; static CRITICAL_SECTION c_; static int waits_ = 0;
API void* getGameBase() { return game_; }
API void fakeGame(void* g) { InitializeCriticalSection(&c_); game_ = g; }
API void scriptRegister(HMODULE m, void (*f)()) { EnterCriticalSection(&c_); s_.push_back({m, f}); LeaveCriticalSection(&c_); }
struct Stop {};
API void scriptWait(DWORD ms) { waits_++; if (ms > 1000 || waits_ % 5 == 0) RaiseException(0xE0001234, 0, 0, 0); }  // the test's way out of the endless loop
API void keyboardHandlerRegister(KeyFn f) { k_.push_back(f); }
API void keyboardHandlerUnregister(KeyFn f) { k_.erase(std::remove(k_.begin(), k_.end(), f), k_.end()); }
API void blockGameInput(uint32_t) {} API void drawRect(float, float, float, float, uint32_t) {} API void drawText(const char*, float, float, float, uint32_t, int) {} API float getTextWidth(const char*, float) { return 0.1f; }
API int textLabelGet(uint32_t, char* b, int) { *b = 0; return 0; }
API int menuPageAdd(HMODULE m, const char* t) { p_.push_back({m, t, 0}); return (int)p_.size(); }
API int menuItemAdd(int p, const void*) { return p_[p - 1].items++; }
API void showNotification(const char*) {}
API int fakeScripts(HMODULE m) { EnterCriticalSection(&c_); int n = 0; for (auto& s : s_) n += !m || s.m == m; LeaveCriticalSection(&c_); return n; }
API int fakePages(HMODULE m) { int n = 0; for (auto& p : p_) n += p.m == m && p.items == 4; return n; }
API int fakeKeys() { return (int)k_.size(); }
API void* fakeScript(HMODULE m) { void* r = 0; EnterCriticalSection(&c_); for (auto& s : s_) if (s.m == m) r = (void*)s.fn; LeaveCriticalSection(&c_); return r; }
API void fakeReload(HMODULE m) {  // as ViceHook: the plugin's scripts, its keys (by address) and its pages go
    s_.erase(std::remove_if(s_.begin(), s_.end(), [&](const Script& s) { return s.m == m; }), s_.end()); p_.erase(std::remove_if(p_.begin(), p_.end(), [&](const Page& p) { return p.m == m; }), p_.end());
    k_.erase(std::remove_if(k_.begin(), k_.end(), [&](KeyFn f) { HMODULE h = 0; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)f, &h); return h == m; }), k_.end());
}
