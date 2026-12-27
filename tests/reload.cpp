// The real MoreOutfits.asi with a made-up ViceHook, loaded three times as ViceHook's plugin reload does. reload.exe <MoreOutfits.asi> <the game's exe>
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <string>
#include <vector>
#include "../sdk/kerosene/kerosene_addon.h"
static int bad = 0;
#define OK(x) do { bool ok_ = (x); if (!ok_) { bad++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)
static HMODULE vh; template <class T> static T fn(HMODULE m, const char* n) { T f = (T)GetProcAddress(m, n); if (!f) { printf("missing: %s\n", n); exit(2); } return f; }
static bool run(void* f) { __try { ((void (*)())f)(); } __except (GetExceptionCode() == 0xE0001234 ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) { return true; } return false; }
static int g_rows = 0; static std::string g_first; static KeroTextFn g_text = 0;
static bool addon(HMODULE m) {  // what Kerosene does with a module that has the exports
    KeroseneAddonInfoV1 i = {}; auto* man = fn<const KeroseneAddonManifestV1*>(m, "kerosene_addon_manifest"); OK(fn<int32_t (*)(KeroseneAddonInfoV1*)>(m, "kerosene_addon_info")(&i) == 0 && !strcmp(i.id, man->id) && !strcmp(i.version, man->version) && man->magic == KEROSENE_MANIFEST_MAGIC);
    KeroseneApiV1 k = {}; k.size = sizeof k; k.abi_major = KEROSENE_ADDON_ABI_MAJOR; g_rows = 0; g_text = 0;
    k.menu_create = [](void*, const char*) -> KeroMenu { return 1; }; k.add_action = [](void*, KeroMenu, const char*, const char*, KeroActionFn, void*) -> KeroItem { return (KeroItem)++g_rows; };
    k.add_info = [](void*, KeroMenu, const char* l, const char*, KeroTextFn f, void*) -> KeroItem { if (!g_rows) { g_first = l; g_text = f; } return (KeroItem)++g_rows; };
    k.add_int = [](void*, KeroMenu, const char*, const char*, int32_t, int32_t, int32_t, int32_t, const char*, KeroIntFn, void*) -> KeroItem { return (KeroItem)++g_rows; };
    return fn<int32_t (*)(const KeroseneApiV1*)>(m, "kerosene_addon_init")(&k) == 0;
}
int main(int argc, char** argv) {
    if (argc < 3) return 2; vh = LoadLibraryA(".\\ViceHook.dll"); if (!vh) return 2;
    HANDLE f = CreateFileA(argv[2], GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0), h = CreateFileMappingW(f, 0, PAGE_READONLY, 0, 0, 0); const unsigned char* e = (const unsigned char*)MapViewOfFile(h, FILE_MAP_READ, 0, 0, 0); if (!e) return 2;
    auto* nt = (IMAGE_NT_HEADERS64*)(e + *(unsigned*)(e + 0x3C)); auto* s = IMAGE_FIRST_SECTION(nt); unsigned char* g = (unsigned char*)VirtualAlloc(0, nt->OptionalHeader.SizeOfImage, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) memcpy(g + s[i].VirtualAddress, e + s[i].PointerToRawData, s[i].SizeOfRawData < s[i].Misc.VirtualSize ? s[i].SizeOfRawData : s[i].Misc.VirtualSize);
    for (const char* d : {"r1", "r2", "r3"}) { CreateDirectoryA(d, 0); std::string t = std::string(d) + "\\MoreOutfits.asi"; OK(CopyFileA(argv[1], t.c_str(), FALSE)); FILE* o = fopen((std::string(d) + "\\MoreOutfits.ini").c_str(), "w"); fprintf(o, "[MoreOutfits]\noutfits=64\nrename=1\nbackup=1\nbackup_folder=%%TEMP%%\\mo-reload-test\n"); fclose(o); }
    fn<void (*)(void*)>(vh, "fakeGame")(g); auto scripts = fn<int (*)(HMODULE)>(vh, "fakeScripts"); auto pages = fn<int (*)(HMODULE)>(vh, "fakePages"); auto keys = fn<int (*)()>(vh, "fakeKeys"); auto script = fn<void* (*)(HMODULE)>(vh, "fakeScript"); auto reload = fn<void (*)(HMODULE)>(vh, "fakeReload");
    HMODULE a = LoadLibraryA("r1\\MoreOutfits.asi"); OK(a != 0); for (int i = 0; i < 100 && !scripts(a); i++) Sleep(50);
    OK(scripts(a) == 1); OK(run(script(a)) && pages(a) == 1 && keys() == 1); OK(addon(a) && g_rows == 9 && g_first == "Saved Outfits");
    HMODULE was = a;
    for (const char* d : {"r2\\MoreOutfits.asi", "r3\\MoreOutfits.asi"}) {
        reload(was); FreeLibrary(was); OK(!scripts(0) && !pages(was));
        HMODULE b = LoadLibraryA(d); OK(b && b != a); OK(scripts(b) == 1 && scripts(0) == 1); void* m = script(b); HMODULE in = 0; GetModuleHandleExW(6, (LPCWSTR)m, &in); OK(in == a);  // the first copy's code, under the new one's name
        OK(run(m) && pages(b) == 1 && keys() == 1); OK(addon(b) && g_rows == 9); char t[128] = ""; g_text(0, t, sizeof t); OK(strstr(t, "Restart") == 0); OK(addon(a) && g_rows == 9); was = b;
    }
    // the plugin twice in the mods folder: only one of the two scripts works, the other sleeps
    void* m = script(was); OK(run(m)); OK(keys() == 1);
    printf(bad ? "%d FAILED\n" : "PASS\n", bad); return bad != 0;
}
