// The mod's page, in the menus the player has: Kerosene > Addons (it finds the plugin by the exports at the end) and ViceMenu > Plugins
// (ViceHook's menu pages). Both show how many outfits there are, back up now, and put missing ones back. The rows only leave a wish in
// backup.h; its script does the work.
// And the way back after a plugin reload. The first copy of the plugin stays in the game (the game runs its code), but a reload ends its
// script, its keys and its page. The new copy does nothing itself: it tells the first one to register them again, and hands it Kerosene.
// Switching the addon off in Kerosene only takes the page away: the outfits must stay, or the game would drop them at its next save.
// Included after backup.h.
#pragma once
#include "../sdk/kerosene/kerosene_addon.h"
#define PAGE_ID "io.github.darthpotato.moreoutfits"
#define PAGE_NAME "More Outfits"
#define PAGE_VERSION "0.4.1"  // the mod's version, the only place in the code

namespace page {
struct Link { u32 size; void (*again)(HMODULE, const char*); int32_t (*rows)(const KeroseneApiV1*); };  // only ever longer: other versions read it
static const Link* g_first = 0;       // the copy that does the work: this one, or the one that was there before
static bool g_old = false;            // the copy that was there is 0.3.4 or older: it can't be reached
static char g_newer[KEROSENE_MAX_TEXT] = "";  // an update was put in place while playing: its version

static std::string have() { return !g_page ? "Not running (see log)" : g_newer[0] ? std::string("Restart for ") + g_newer : keep::g_dead ? "Backups are off" : keep::g_now; }
static void put(char* out, u32 cap, const std::string& s) { if (cap) snprintf(out, cap, "%s", s.c_str()); }
static void back(LONG n) { if (keep::g_loaded) InterlockedExchange(&keep::g_want, n); else keep::tell("Off (see the log)", "Backups are off or not ready, see MoreOutfits.log."); }
static void save() { if (keep::g_loaded) InterlockedExchange(&keep::g_save, 1); else keep::tell("Off (see the log)", "Backups are off or not ready, see MoreOutfits.log."); }

static int32_t rows(const KeroseneApiV1* k) {
    void* c = k->context; const KeroMenu m = k->menu_create(c, PAGE_NAME); if (!m) return KEROSENE_ERROR;
    k->add_info(c, m, "Saved Outfits", "How many outfits are saved now. The slots are in the wardrobe, on the game's own Saved Outfits page.", [](void*, char* o, u32 n) { put(o, n, have()); }, 0);
    k->add_info(c, m, "Last Result", "What the last backup or restore did.", [](void*, char* o, u32 n) { put(o, n, keep::status()); }, 0);
    k->add_action(c, m, "Back Up Now", "The mod also does this by itself, a few seconds after an outfit changed. The backups are not in the mods folder, so they stay when the mod is removed.", [](void*) { save(); }, 0);
    k->add_int(c, m, "Backup", "Which backup to put back. 1 is the newest of this story. Those of other stories come last.", keep::g_pick, 1, keep::MOST_FILES, 1, "%d", [](void*, int32_t v) { InterlockedExchange(&keep::g_pick, v); }, 0);
    k->add_info(c, m, "Made", "When this backup was made.", [](void*, char* o, u32 n) { put(o, n, keep::about(keep::g_pick, 0)); }, 0);
    k->add_info(c, m, "In It", "How many outfits are in this backup.", [](void*, char* o, u32 n) { put(o, n, keep::about(keep::g_pick, 1)); }, 0);
    k->add_info(c, m, "Of This Story", "No: this backup was made in another story, or your outfits are very different now.", [](void*, char* o, u32 n) { put(o, n, keep::about(keep::g_pick, 2)); }, 0);
    k->add_info(c, m, "Missing Now", "How many of its outfits this save doesn't have.", [](void*, char* o, u32 n) { put(o, n, std::to_string(keep::g_missing)); }, 0);
    return k->add_action(c, m, "Put Missing Outfits Back", "Fills empty slots only: an outfit you have now is never replaced. Save the game afterwards to keep them.", [](void*) { back(keep::g_pick); }, 0) ? KEROSENE_OK : KEROSENE_ERROR;
}
static int32_t rows_restart(const KeroseneApiV1* k) {
    const KeroMenu m = k->menu_create(k->context, PAGE_NAME); if (!m) return KEROSENE_ERROR;
    return k->add_info(k->context, m, "Restart the Game", "An older version of More Outfits is still running. Your outfits are safe. Restart the game to start this one.", [](void*, char* o, u32 n) { put(o, n, "to finish the update"); }, 0) ? KEROSENE_OK : KEROSENE_ERROR;
}

// From ViceHook's main.h (MIT)
typedef void (*VhMenuCallback)(int page, int item, int value, void* ctx);
struct VhMenuItem { uint32_t size; int kind; const char *label, *options; int value, min, max, step, link; VhMenuCallback callback; void* ctx; };
enum { VH_ITEM_ACTION = 0, VH_ITEM_INFO = 5 };
// ViceMenu's page, on the script's thread. Its lines don't wrap, and with VISE it writes OFF at the end of each: at most about 26 letters.
static void vicemenu(HMODULE self) {
    HMODULE vh = GetModuleHandleW(L"ViceHook.dll"); if (!vh) return;
    const auto pageAdd = (int (*)(HMODULE, const char*))GetProcAddress(vh, "menuPageAdd"); const auto itemAdd = (int (*)(int, const VhMenuItem*))GetProcAddress(vh, "menuItemAdd");
    if (!pageAdd || !itemAdd) return;
    const int p = pageAdd(self, PAGE_NAME); if (p <= 0) return;
    auto add = [&](int kind, const char* label, VhMenuCallback f) { VhMenuItem i = {}; i.size = sizeof i; i.kind = kind; i.label = label; i.callback = f; itemAdd(p, &i); };
    add(VH_ITEM_ACTION, "Back Up Now", [](int, int, int, void*) { save(); });
    add(VH_ITEM_ACTION, "Put Missing Outfits Back", [](int, int, int, void*) { back(-1); });
    add(VH_ITEM_INFO, "From this story's backup", 0);
    add(VH_ITEM_INFO, "Save the game afterwards", 0);
}

// ---- after a reload ----
static void again(HMODULE copy, const char* version) {  // in the first copy, called by a new one while it is being loaded
    ren::g_self = copy; if (strcmp(version, PAGE_VERSION)) snprintf(g_newer, sizeof g_newer, "%s", version);
    say("plugins were loaded again (this copy: %s, the new one: %s)", PAGE_VERSION, version); ren::script();
}
static Link g_link = {sizeof(Link), again, rows};
static std::wstring link_name() { wchar_t n[64]; swprintf_s(n, L"MoreOutfits-link-%lu", GetCurrentProcessId()); return n; }
static void publish() {  // the first copy; never closed
    g_first = &g_link; HANDLE h = CreateFileMappingW(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, 4096, link_name().c_str()); if (!h) return;
    if (const Link** p = (const Link**)MapViewOfFile(h, FILE_MAP_WRITE, 0, 0, 0)) { *p = &g_link; UnmapViewOfFile(p); }
}
static void join(HMODULE self) {  // a later copy
    if (HANDLE h = OpenFileMappingW(FILE_MAP_READ, FALSE, link_name().c_str())) {
        if (const Link* const* p = (const Link* const*)MapViewOfFile(h, FILE_MAP_READ, 0, 0, 0)) { g_first = *p; UnmapViewOfFile(p); } CloseHandle(h); }
    g_old = !g_first; if (g_first) g_first->again(self, PAGE_VERSION); else say("the copy that is running is an older version: restart the game to start %s", PAGE_VERSION);
}
}

KEROSENE_ADDON_MANIFEST(PAGE_ID, PAGE_NAME, PAGE_VERSION, 0);
extern "C" {
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out) {
    out->abi_major = KEROSENE_ADDON_ABI_MAJOR; out->abi_minor = 0;
    snprintf(out->id, sizeof out->id, "%s", PAGE_ID); snprintf(out->name, sizeof out->name, "%s", PAGE_NAME); snprintf(out->version, sizeof out->version, "%s", PAGE_VERSION);
    return KEROSENE_OK;
}
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* api) {
    if (api->abi_major != KEROSENE_ADDON_ABI_MAJOR) return KEROSENE_UNSUPPORTED_ABI;
    return page::g_first ? page::g_first->rows(api) : page::rows_restart(api);
}
KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown(void) {}  // the rows are Kerosene's, and nothing of it is kept here
}
