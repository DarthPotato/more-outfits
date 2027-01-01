// Offline tests of the backups (backup.h) and the menu page (page.h) on a made-up engine, ViceHook and Kerosene. backup.exe [the game's exe]
#define NOMINMAX
#include <windows.h>
static ULONGLONG g_clock = 1000000; static ULONGLONG test_now() { return g_clock; }
#define KEEP_NOW test_now
#define REN_SCREEN test_screen
static bool test_screen(SIZE* s) { s->cx = 1920; s->cy = 1080; return true; }
#include "../src/moreoutfits.cpp"
#include <map>
static int bad = 0;
#define OK(x) do { bool ok_ = (x); if (!ok_) { bad++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)
using keep::Piece; using keep::WHO;

// ---- the made-up engine: the storage where the game has it, and jumps to our functions where its own are ----
struct Body { u32 room, count; const Piece* p; std::vector<Piece> v; bool alive; };
static Body g_body[600]; static u8 g_chars[2 * 0x948]; static ren::Case g_case[2][64]; static int g_held = 0, g_deep = 0; static u32 g_unknown = 0;
static void sync(Body& b) { b.count = b.room = (u32)b.v.size(); b.p = b.v.data(); }
static const void* e_look(u32 h) { return (h & 0xFFFF) < 600 && g_body[h & 0xFFFF].alive ? &g_body[h & 0xFFFF] : 0; }
static ren::Case* at(u32 who, u32 slot) { for (auto& c : g_case[who == WHO[1]]) if (c.slot == slot) return &c; return 0; }
static void e_of(u32* o, u32 who, u32 slot) { ren::Case* c = at(who, slot); *o = c ? c->outfit : 0xFFFF; }
static u8 e_sound(u32 h) { return e_look(h) != 0; }
static void e_empty(u32 h) { Body& b = g_body[h & 0xFFFF]; b.v.clear(); sync(b); }
static void e_new(u32* o, u8*, u8 type) { OK(type == 1); for (u32 i = 0; i < 600; i++) if (!g_body[i].alive) { g_body[i].alive = true; g_body[i].v.clear(); sync(g_body[i]); *o = i | 0x10000; return; } *o = 0xFFFF; }
static u8 e_set(u32 who, u32 h, u32 slot) { ren::Case* c = at(who, slot); if (!c) return 0; c->outfit = h; return 1; }
static u8 e_add(const Piece* p, u32 h, u8, u8) { if (p->item == g_unknown) return 0; Body& b = g_body[h & 0xFFFF]; b.v.push_back(*p); sync(b); return 1; }
static u8 e_tagged(u32, u32 item, u32 tag) { OK(tag == 0x16962B54 && !g_deep); return item == 0xDEAD; }
static void e_free(u32 h) { g_body[h & 0xFFFF].alive = false; }
static void e_lock(void* l) { OK(l == g_game + 0x7895AB8); g_held++; g_deep++; }
static void e_unlock(void*) { g_deep--; }
static void e_name(u32 who, u32 slot, u32 v) { if (auto* c = at(who, slot)) c->name = v; }
static void e_num(u32 who, u32 slot, u32 v) { if (auto* c = at(who, slot)) c->number = v; }
static void jump_to(u64 rva, void* to) { const u8 j[6] = {0xFF, 0x25, 0, 0, 0, 0}; memcpy(g_game + rva, j, 6); memcpy(g_game + rva + 6, &to, 8); }
static void engine() {
    g_game = (u8*)VirtualAlloc(0, 0x7900000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    void* f[keep::NFN] = {(void*)e_look, (void*)e_of, (void*)e_sound, (void*)e_empty, (void*)e_new, (void*)e_set, (void*)e_add, (void*)e_tagged, (void*)e_free, (void*)e_lock, (void*)e_unlock};
    OK(!keep::usable()); for (int i = 0; i < keep::NFN; i++) jump_to(keep::F[i].at, f[i]); OK(keep::usable());
    jump_to(ren::R_SETNAME, (void*)e_name); jump_to(ren::R_SETNUM, (void*)e_num);
    *(u8**)(g_game + R_STORE) = g_chars; *(u16*)(g_game + R_STORE + 8) = 2;
    for (int w = 0; w < 2; w++) { u8* e = g_chars + w * 0x948; *(u32*)e = WHO[w]; *(ren::Case**)(e + 0x10) = g_case[w]; *(u16*)(e + 0x18) = 64;
        for (int i = 0; i < 64; i++) g_case[w][i].slot = i < 10 ? TEN[i] : g_new[i - 10]; }
}
static void wipe(bool ten) { for (auto& w : g_case) for (int i = ten ? 0 : 10; i < 64; i++) { if (e_sound(w[i].outfit)) e_free(w[i].outfit); w[i].outfit = 0xFFFF; w[i].name = w[i].number = 0; } }
static void wear(int w, int i, u32 seed, u32 name = ren::GENERIC, u32 number = 0) {
    ren::Case& c = g_case[w][i]; if (!e_sound(c.outfit)) e_new(&c.outfit, 0, 1); Body& b = g_body[c.outfit & 0xFFFF]; b.v.clear();
    for (u32 k = 0; k < 5 + seed % 4; k++) b.v.push_back({seed * 1000 + k, k}); b.v.push_back({0xDEAD, 0}); sync(b); c.name = name; c.number = number;
}
static bool wears(int w, int i, u32 seed) {
    ren::Case& c = g_case[w][i]; if (!c.name || !e_sound(c.outfit)) return false; Body& b = g_body[c.outfit & 0xFFFF]; u32 n = 0;
    for (auto& p : b.v) if (p.item != 0xDEAD) { if (p.item != seed * 1000 + n || p.style != n) return false; n++; } return n == 5 + seed % 4;
}
static int ours() { int n = 0; for (auto& w : g_case) for (int i = 10; i < 64; i++) n += w[i].name && e_sound(w[i].outfit); return n; }

// ---- the made-up ViceHook ----
static std::string g_note, g_drawn; static int g_control = 1, g_native = 0, g_blocked = 0; static u64 g_id = 0, g_arg[4]; static int g_args = 0, g_sets = 0;
static void vicehook() {
    auto& v = ren::V; v.keyboardHandlerRegister = [](ren::KeyFn) {}; v.blockGameInput = [](uint32_t) { g_blocked++; }; v.drawRect = [](float, float, float, float, uint32_t) {};
    v.drawText = [](const char* t, float, float, float, uint32_t, int) { g_drawn += t; g_drawn += "|"; }; v.getTextWidth = [](const char* t, float z) { return (float)strlen(t) * z * 0.3f; };
    v.textLabelGet = [](uint32_t k, char* b, int n) { return k == 0xA1C4C511 || k == 0x740DD39B || k == ren::GENERIC || k == 0xC2C6A68B ? snprintf(b, n, k == ren::GENERIC ? "Outfit" : "Saved Outfits") : 0; };
    v.showNotification = [](const char* t) { g_note = t; OK(strlen(t) <= 120); };
    v.nativeInit = [](uint64_t id) { g_id = id; g_args = 0; g_native = id == 0x93551A734004CA67ULL || id == 0x0430B50DC8065BD9ULL ? 1 : id == 0xAD6886E212DF34E0ULL || id == 0x5729033625EDA6F2ULL ? 2 : 0; }; v.nativePush64 = [](uint64_t a) { if (g_args < 4) g_arg[g_args++] = a; }; v.nativeCall = []() -> uint64_t* { if (g_id == worn::SET_ACTIVE) { OK(g_args == 3 && g_arg[2] < 2); g_sets++; for (int w = 0; w < 2; w++) if (g_arg[0] == WHO[w]) *(u32*)(g_chars + w * 0x948 + 0x20 + 4 * g_arg[2]) = (u32)g_arg[1]; } static uint64_t r[16]; r[0] = 0xAB00 | (g_native == 1 ? g_control : g_native == 2 ? !g_control : 0); return r; };
    ren::g_can = true; ren::g_hooked = true;
}
static void run(int ms) { for (int t = 0; t < ms; t += 100) { g_clock += 100; g_drawn.clear(); ren::tick(); worn::tick(); keep::tick(); keep::work(); OK(!g_deep); } }
static void load_save() { InterlockedIncrement(&g_fills); }
static void press(DWORD vk) { ren::on_key(vk, 0, 0, 0, 0, 0, 0); ren::on_key(vk, 0, 0, 0, 0, 0, 1); }
static std::vector<std::wstring> files_of() { std::vector<std::wstring> r; WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW(L".\\backup-test\\copies\\outfits-*.txt", &d); if (h != INVALID_HANDLE_VALUE) { do r.push_back(d.cFileName); while (FindNextFileW(h, &d)); FindClose(h); } return r; }

// ---- the made-up Kerosene ----
struct Row { std::string kind, label, help; KeroTextFn text; KeroActionFn act; KeroIntFn num; };
static std::vector<Row> g_menu;
static std::string shown(const char* label) { for (auto& r : g_menu) if (r.label == label && r.text) { char b[128] = ""; r.text(0, b, sizeof b); return b; } return "no such row"; }
static KeroseneApiV1 kerosene() {
    KeroseneApiV1 k = {}; k.size = sizeof k; k.abi_major = KEROSENE_ADDON_ABI_MAJOR; g_menu.clear();
    k.menu_create = [](void*, const char*) -> KeroMenu { return 1; };
    k.add_action = [](void*, KeroMenu, const char* l, const char* d, KeroActionFn f, void*) -> KeroItem { g_menu.push_back({"action", l, d, 0, f, 0}); return (KeroItem)g_menu.size(); };
    k.add_info = [](void*, KeroMenu, const char* l, const char* d, KeroTextFn f, void*) -> KeroItem { g_menu.push_back({"info", l, d, f, 0, 0}); return (KeroItem)g_menu.size(); };
    k.add_int = [](void*, KeroMenu, const char* l, const char* d, int32_t, int32_t, int32_t, int32_t, const char*, KeroIntFn f, void*) -> KeroItem { g_menu.push_back({"int", l, d, 0, 0, f}); return (KeroItem)g_menu.size(); };
    return k;
}
static void pick(int n) { for (auto& r : g_menu) if (r.num) r.num(0, n); }
static void click(const char* label) { for (auto& r : g_menu) if (r.label == label && r.act) { r.act(0); return; } OK(!"no such button"); }

// ---- one test for each thing the review of 0.4.0 found, on empty backups ----
static bool asked() { for (int i = 0; i < 200 && !keep::box_open(); i++) run(100); if (keep::box_open()) run(100); return keep::box_open(); }
static void answer(DWORD vk) { run(1000); press(vk); run(1000); OK(!keep::box_open()); }
static void drop(int w, int i) { if (e_sound(g_case[w][i].outfit)) e_empty(g_case[w][i].outfit); g_case[w][i].name = g_case[w][i].number = 0; }
static void ten(int seed) { for (int w = 0; w < 2; w++) for (int i = 0; i < 10; i++) wear(w, i, seed + w * 10 + i, ren::GENERIC, i); }  // a story: its own first ten
static void slots(int n) { for (int w = 0; w < 2; w++) *(u16*)(g_chars + w * 0x948 + 0x18) = (u16)n; }  // outfits=n
static void nothing() { if (keep::box_open()) answer(VK_ESCAPE); wipe(true); load_save(); run(12000); for (auto& f : files_of()) DeleteFileW((keep::g_dir + f).c_str()); DeleteFileW((keep::g_dir + L"not-now.txt").c_str()); keep::load_all(); keep::g_ask = 0; pick(1); }
static void review() {
    printf("1: removed outfits aren't offered again after another story was played\n"); nothing();
    ten(100); wear(0, 10, 150); wear(1, 10, 151); load_save(); run(12000); drop(0, 10); drop(1, 10); run(12000);
    wipe(true); ten(200); load_save(); run(12000); wear(0, 5, 299); run(12000); wipe(true); ten(100); load_save(); OK(!asked());
    printf("2: a backup with typed names stays when a newer one lost them\n"); nothing();
    { const u32 k = ren::new_label("Pool Party"); ten(100); wear(0, 10, 150, k); load_save(); run(12000); ren::g_names.clear(); DeleteFileW(files::path(ren::FILE_).c_str()); wear(0, 11, 152); run(12000); wear(0, 12, 153); run(12000);
      bool there = false; for (auto& b : keep::g_snaps) for (auto& o : b.set) there |= o.text == "Pool Party"; OK(there);
      wipe(false); load_save(); OK(asked()); answer(VK_RETURN); OK(ours() == 3); const char* t = ren::find(g_case[0][10].name); OK(t && !strcmp(t, "Pool Party")); }
    printf("2a: the same with the names file of another launcher\n"); nothing();
    { const u32 k = ren::new_label("Pool Party"); ten(100); wear(0, 10, 150, k); load_save(); run(12000); for (auto& x : ren::g_names) if (x.key == k) x.text = "Work"; wear(0, 11, 152); run(12000); wear(0, 12, 153); run(12000);
      bool there = false; for (auto& b : keep::g_snaps) for (auto& o : b.set) there |= o.text == "Pool Party"; OK(there); OK(files_of().size() == 2); }
    printf("2b: the same when the player gives it one of the game's names\n"); nothing();
    ten(100); wear(0, 10, 150, ren::new_label("Beach")); load_save(); run(12000); g_case[0][10].name = ren::GENERIC; run(12000); wear(0, 11, 151); run(12000); OK(files_of().size() == 2);
    printf("3: the menu puts back this story's outfits, not the newest backup's\n"); nothing();
    ten(100); wear(0, 10, 150); wear(0, 11, 151); load_save(); run(12000); wipe(true); ten(200); for (int i = 10; i < 17; i++) wear(0, i, 250 + i); load_save(); run(12000);
    wipe(true); ten(100); load_save(); g_control = 0; run(12000); OK(shown("Missing Now") == "2" && shown("In It") == "Jason 12, Lucia 10"); click("Put Missing Outfits Back"); run(500); OK(ours() == 2 && wears(0, 10, 150) && wears(0, 11, 151)); g_control = 1;
    pick(2); run(1100); OK(shown("In It") == "Jason 17, Lucia 10" && shown("Of This Story") == "No"); click("Put Missing Outfits Back"); run(500); OK(ours() == 2); click("Put Missing Outfits Back"); run(500); OK(ours() == 7 && wears(0, 10, 150)); pick(1);  // the other story's only when pressed twice
    nothing(); ten(100); wear(0, 10, 150); load_save(); run(12000); drop(0, 10); run(12000); page::back(-1); run(300); OK(!ours() && g_note.find("Press again") != std::string::npos); page::back(-1); run(300); OK(ours() == 1 && wears(0, 10, 150));  // ViceMenu has no list: an older one of this story when pressed twice
    printf("4: one outfit that is the same doesn't make it the same story\n"); nothing();
    ten(100); wear(0, 10, 150); wear(1, 10, 151); load_save(); run(12000); wipe(true); wear(0, 0, 100, ren::GENERIC, 0); wear(1, 0, 110, ren::GENERIC, 0); wear(0, 1, 300); load_save(); OK(!asked()); run(12000); OK(files_of().size() == 2);
    wipe(true); ten(100); wear(0, 3, 301); wear(0, 4, 302); wear(1, 9, 303); load_save(); OK(asked()); answer(VK_RETURN); OK(ours() == 2 && wears(0, 10, 150));  // but a story that went on without the mod is
    printf("5: a backup that couldn't be written is tried again\n"); nothing();
    ten(100); wear(0, 10, 150); load_save(); run(12000); OK(files_of().size() == 1); { const std::wstring d = keep::g_dir, was = files_of()[0]; keep::g_dir = L".\\backup-test\\MoreOutfits.ini\\"; wear(0, 11, 151); run(12000); g_note.clear(); click("Back Up Now"); run(5000);
      OK(g_note.find("Already") == std::string::npos && g_note.find("Backed up") == std::string::npos && !g_note.empty()); keep::g_dir = d; OK(files_of().size() == 1 && files_of()[0] == was); run(40000); }
    OK(files_of().size() == 1); keep::load_all(); OK(keep::g_snaps.size() == 1 && keep::g_snaps[0].set.size() == 22); run(1000); click("Back Up Now"); run(500); OK(g_note.find("Already backed up") != std::string::npos && shown("Last Result") == "Already backed up");
    printf("6: it also asks after a lower outfits=, and after Vausito's mod\n"); nothing();
    ten(100); for (int i = 10; i < 40; i++) wear(0, i, 400 + i, ren::GENERIC, i); load_save(); run(12000); slots(20); load_save(); run(12000); wear(0, 12, 777); run(12000); for (int i = 20; i < 40; i++) { e_free(g_case[0][i].outfit); g_case[0][i].outfit = 0xFFFF; g_case[0][i].name = 0; }
    slots(64); load_save(); OK(asked()); OK(g_drawn.find("Missing outfits: 20.") != std::string::npos); answer(VK_RETURN); OK(ours() == 30 && wears(0, 12, 777) && wears(0, 39, 439)); run(12000);
    for (int i = 31; i < 40; i++) drop(0, i); load_save(); OK(asked()); answer(VK_RETURN); OK(ours() == 30 && wears(0, 31, 431)); run(12000);
    for (int i = 14; i < 18; i++) drop(0, i); load_save(); OK(!asked());  // an older save has fewer too: no question
    printf("7: after \"not now\" changes are still backed up, and it asks once more\n"); nothing();
    ten(100); wear(0, 10, 150); wear(1, 10, 151); load_save(); run(12000); wipe(false); load_save(); OK(asked()); answer(VK_ESCAPE); wear(0, 5, 333); run(12000); OK(keep::g_snaps.size() == 2 && keep::in(keep::g_snaps[1].set, WHO[0], TEN[5])->pieces[0].item == 333000);
    drop(0, 6); run(12000); keep::load_all(); load_save(); OK(asked()); answer(VK_ESCAPE); wear(0, 5, 334); run(12000); const size_t n = files_of().size(); load_save(); OK(!asked() && files_of().size() == n); page::back(-1); run(300); page::back(-1); run(300); OK(ours() == 2 && wears(0, 10, 150));
    nothing(); ten(100); wear(0, 10, 150); load_save(); run(12000); wipe(false); ren::g_can = false; load_save(); run(20000); wear(0, 5, 333); run(12000); OK(!keep::box_open() && files_of().size() == 2); page::back(-1); run(300); OK(ours() == 1); ren::g_can = true;  // a ViceHook that can't show the question
    printf("8: the page says when there are no backups\n"); keep::g_dead = 1; OK(shown("Saved Outfits") == "Backups are off" && shown("Last Result") == "Off (see the log)"); keep::g_dead = 0;
    nothing();
}

int main(int argc, char** argv) {
    setvbuf(stdout, 0, _IONBF, 0); CreateDirectoryW(L"backup-test", 0); for (auto& f : files_of()) DeleteFileW((L".\\backup-test\\copies\\" + f).c_str()); DeleteFileW(L".\\backup-test\\copies\\not-now.txt"); DeleteFileW(L".\\backup-test\\saved_outfits_names.txt"); DeleteFileW(L".\\backup-test\\MoreOutfits.ini");
    files::g_dir = L".\\backup-test\\"; load_settings(); prepare(); OK(keep::g_on && g_total == 64);
    wchar_t full[600]; GetFullPathNameW(L".\\backup-test\\copies", 600, full, 0); files::iniWrite(L"MoreOutfits.ini", L"MoreOutfits", L"backup_folder", full);
    {   // the file: the same after writing and reading, and no changed or cut off one is used
        keep::Snap s, r; s.story = 3; s.when = "2026-12-26 04:00"; s.set = {{WHO[0], TEN[3], ren::GENERIC, 7, "", {{0xFFFFFFFF, 0}, {1, 0xFFFFFFFF}}}, {WHO[1], g_new[53], ren::KEY + 1, 0, "Caf\xC3\xA9 =1,2 #\xC5\x93", {{5, 6}}}};
        const std::string t = keep::format(s); OK(keep::parse(t, &r) && r.story == 3 && r.when == s.when && keep::equal(r.set, s.set) && r.set[1].text == s.set[1].text && r.set[0].number == 7);
        for (size_t i = 0; i < t.size(); i++) { std::string x = t; x[i] ^= 1; if (keep::parse(x, &r)) OK(keep::equal(r.set, s.set)); if (i + 2 < t.size()) OK(!keep::parse(t.substr(0, i), &r)); }
    }
    {   // the lock, as on disk and as Vodka changes it (seen in the game: a call and a 4 byte nop where the thread's data is read)
        const keep::Fn& l = keep::F[keep::LOCK]; u8 d[32] = {0x41,0x57,0x41,0x56,0x56,0x57,0x55,0x53,0x48,0x83,0xEC,0x28,0x8B,0x69,0x1C,0x48,0x8B,0x19,0x65,0x48,0x8B,0x04,0x25,0x58,0,0,0,0x48,0x89,0xCE,0x48,0x8B}; OK(keep::as_expected(d, l));
        const u8 v[9] = {0xE8,0xA9,0xB4,0xFE,0xFF,0x0F,0x1F,0x40,0x00}; memcpy(d + 18, v, 9); OK(keep::as_expected(d, l)); d[28] ^= 1; OK(!keep::as_expected(d, l));
    }
    OK(!strncmp(keep::status().c_str(), "Not ready", 9)); engine(); vicehook(); ren::load(); ren::g_state = ren::CLOSED;
    for (auto& w : g_case) for (auto& c : w) c.outfit = 0xFFFF;
    {   // Extra slots stay usable. Skip named, numbered, shared, worn and nonempty records.
        ren::Case rows[85] = {};
        for (int i = 0; i < 85; ++i) {
            rows[i].slot = i < 64 ? g_case[0][i].slot : OTHER[i - 64];
            rows[i].outfit = 0xFFFF;
        }
        for (int i = 9; i <= 16; ++i) e_new(&rows[i].outfit, nullptr, 1);
        rows[10].name = ren::GENERIC;
        rows[11].number = 3;
        g_case[1][0].outfit = rows[12].outfit;
        *(u32*)(g_chars + 0x20) = rows[13].slot;
        *(u32*)(g_chars + 0x24) = rows[14].slot;
        Piece piece{123, 0}; e_add(&piece, rows[15].outfit, 0, 0);
        *(ren::Case**)(g_chars + 16) = rows;
        *(u16*)(g_chars + 24) = 85;
        const u32 freed = rows[16].outfit;
        *(u32*)(g_game + worn::COUNT) = 191;
        OK(worn::release_empty(g_fills) < 0 && e_sound(freed));
        *(u32*)(g_game + worn::COUNT) = 192;
        OK(worn::release_empty(g_fills+1) < 0 && e_sound(freed));
        OK(worn::release_empty(g_fills) == 1 && !g_deep);
        OK(!e_sound(freed) && rows[16].outfit == 0xFFFF && rows[16].slot == g_new[6]);
        OK(worn::release_empty(g_fills) == 0);
        for (int i = 9; i <= 15; ++i) { OK(e_sound(rows[i].outfit)); e_free(rows[i].outfit); }
        g_case[1][0].outfit = 0xFFFF;
        *(ren::Case**)(g_chars + 16) = g_case[0];
        *(u16*)(g_chars + 24) = 64;
        *(u32*)(g_chars + 0x20) = *(u32*)(g_chars + 0x24) = 0;
    }
    load_save(); run(20000); OK(keep::g_loaded && keep::g_use && files_of().empty());  // nothing saved yet: nothing to keep
    // the first backup: 10 seconds after the last change, not before
    for (int i = 0; i < 10; i++) { wear(0, i, 10 + i, ren::GENERIC, i); if (i < 4) wear(1, i, 50 + i, 0xCB8E18A3, i); }
    const u32 typed = ren::new_label("Pool Party"); OK(typed == ren::KEY + 1);
    wear(0, 10, 100, typed); wear(0, 63, 101, ren::GENERIC, 10); wear(1, 20, 102, 0x85510C2A); run(8000); OK(files_of().empty()); wear(0, 11, 103, ren::GENERIC, 11); run(8000); OK(files_of().empty()); run(4000); OK(files_of().size() == 1);
    OK(keep::g_now == "Jason 13, Lucia 5"); OK(keep::g_snaps.size() == 1 && keep::g_snaps[0].set.size() == 18 && !keep::g_ask); OK(g_held > 0);
    for (auto& o : keep::g_snaps[0].set) for (auto& p : o.pieces) OK(p.item != 0xDEAD);  // what the game doesn't save isn't kept either
    run(60000); OK(files_of().size() == 1 && keep::g_snaps[0].seq == 1);  // nothing new: nothing written
    wear(0, 12, 104, ren::GENERIC, 12); run(12000); OK(files_of().size() == 1 && keep::g_snaps[0].seq == 2);  // one more: takes the place of the first
    // the mod was away: the save lost ours. It asks, once the player can move, and puts them back
    wipe(false); load_save(); g_control = 0; run(30000); OK(keep::g_ask == 2 && !keep::box_open()); OK(files_of().size() == 1 && keep::g_snaps[0].set.size() == 19);
    g_control = 1; run(3000); OK(!keep::box_open()); for (int i = 0; i < 30 && !keep::box_open(); i++) run(100); run(100); OK(keep::box_open() && g_drawn.find("Missing outfits: 5.") != std::string::npos && g_drawn.find("PUT BACK|") != std::string::npos);
    g_blocked = 0; press(VK_RETURN); run(100); OK(keep::box_open()); run(1000); OK(keep::box_open() && g_blocked > 5);  // too soon after it opened: maybe meant for the game
    press('A'); press(VK_RETURN); run(1000); OK(!keep::box_open() && ours() == 5); OK(wears(0, 10, 100) && wears(0, 63, 101) && wears(1, 20, 102) && wears(0, 11, 103) && wears(0, 12, 104) && wears(0, 0, 10));
    OK(g_case[0][10].name == typed && g_case[0][63].number == 10 && g_case[1][20].name == 0x85510C2A); OK(g_note == "More Outfits: 5 outfits are back. Save the game to keep them."); run(30000); OK(files_of().size() == 1 && !keep::g_ask);
    // removed by the player while the mod runs: no question, now or at the next start. The old backup stays
    wipe(false); run(20000); OK(!keep::g_ask && files_of().size() == 2); load_save(); run(20000); OK(!keep::g_ask && !keep::box_open() && files_of().size() == 2);
    // the page: the older backup, only empty slots, the names file lost
    page::g_first = &page::g_link; g_page = (u8*)1; KeroseneApiV1 k = kerosene(); KeroseneAddonInfoV1 info = {}; OK(kerosene_addon_info(&info) == KEROSENE_OK && !strcmp(info.id, kerosene_addon_manifest.id) && !strcmp(info.version, kerosene_addon_manifest.version)); OK(kerosene_addon_init(&k) == KEROSENE_OK && g_menu.size() == 9);
    for (auto& r : g_menu) OK(r.label.size() < KEROSENE_MAX_LABEL && r.help.size() < KEROSENE_MAX_DESCRIPTION);
    OK(shown("Saved Outfits") == "Jason 10, Lucia 4" && shown("Missing Now") == "0"); click("Put Missing Outfits Back"); run(200); OK(g_note.find("Nothing is missing") != std::string::npos && !ours());
    pick(2); run(1100); OK(shown("Missing Now") == "5" && shown("In It") == "Jason 14, Lucia 5" && shown("Made").size() == 16);
    wear(0, 10, 200, ren::GENERIC, 77); ren::g_names.clear(); ren::g_names.push_back({typed, "Something Else"}); g_unknown = 103001;
    click("Put Missing Outfits Back"); run(300); OK(ours() == 5 && wears(0, 10, 200) && wears(0, 63, 101)); OK(g_note.find("4 outfits are back.") != std::string::npos); g_unknown = 0;
    g_case[0][10].name = 0; e_empty(g_case[0][10].outfit); click("Put Missing Outfits Back"); run(300); OK(ours() == 5 && wears(0, 10, 100)); OK(g_case[0][10].name != typed && ren::find(g_case[0][10].name) && !strcmp(ren::find(g_case[0][10].name), "Pool Party"));  // its label means something else now: a new one
    run(15000); click("Back Up Now"); run(200); OK(g_note.find("Already backed up") != std::string::npos); pick(1);
    // not now, twice: then the save is taken as it is, and the older backup stays
    for (int time = 1; time <= 3; time++) {
        const int seq = keep::g_snaps.back().seq; wipe(false); load_save(); run(18000); OK(keep::box_open() == (time < 3)); if (time < 3) { run(1000); OK(g_drawn.find("NOT NOW|") != std::string::npos); press(VK_ESCAPE); run(500); }
        OK(!keep::box_open() && !ours() && keep::by_seq(seq) && keep::g_snaps.back().seq == seq + (time == 3)); if (time < 3) wear(0, 9, 19 + time, ren::GENERIC, 9);
    }
    run(12000); auto snaps = keep::g_snaps; keep::load_all(); OK(keep::g_snaps.size() == snaps.size() && keep::g_refused.size() == 2); for (size_t i = 0; i < snaps.size(); i++) OK(keep::equal(snaps[i].set, keep::g_snaps[i].set) && snaps[i].seq == keep::g_snaps[i].seq);
    // the same with a controller
    click("Put Missing Outfits Back"); run(500); OK(!ours()); pick(2); click("Put Missing Outfits Back"); run(500); OK(ours() == 5); pick(1); run(15000); wipe(false); load_save(); run(18000); OK(keep::box_open()); auto pad = [](unsigned b) { unsigned st[7] = {b}; shield::note(st); run(100); }; pad(0); run(1000); pad(ren::pad::A); OK(!keep::box_open()); run(500); OK(ours() == 5); run(15000);
    // another story: other outfits in the ten. Its own backup, no question about the other one's
    const size_t before = keep::g_snaps.size(); wipe(true); wear(0, 0, 900); load_save(); run(20000); OK(!keep::g_ask && keep::g_snaps.size() == before + 1);
    wipe(true); load_save(); run(20000); OK(!keep::g_ask && keep::g_snaps.size() == before + 1);  // a new game: nothing at all
    // many different ones: the oldest go, never the one with the most
    for (int i = 0; i < 60; i++) wear(i & 1, 1 + i / 2, 2000 + i, ren::GENERIC, i); run(12000); const int most = keep::g_snaps.back().seq;
    for (int i = 0; i < 45; i++) { wipe(true); wear(0, 0, 3000 + i); run(12000); } OK(keep::g_snaps.size() == keep::MOST_FILES && keep::by_seq(most) && files_of().size() == keep::MOST_FILES);
    // the folder can't be written: said on the page, and the game goes on
    const std::wstring dir = keep::g_dir; keep::g_dir = L".\\backup-test\\MoreOutfits.ini\\"; wear(0, 1, 5000); run(12000); OK(shown("Last Result") == "Not written (see log)"); keep::g_dir = dir; wear(0, 2, 5001); run(12000); OK(shown("Last Result").find("Could not") != 0);
    review();
    {   // an outfit is deleted while it is worn: the game must not go on wearing the empty slot (0.4.0 and older: no clothes fitted any more)
        auto worn = [](int w, int k) -> u32& { return *(u32*)(g_chars + w * 0x948 + 0x20 + 4 * k); }; const u32 mine = g_case[1][10].slot, ten = g_case[1][3].slot;
        wipe(true); wear(1, 10, 7000); wear(1, 3, 7001); worn(0, 0) = worn(0, 1) = worn::CURRENT; worn(1, 0) = worn(1, 1) = mine; g_sets = 0; run(3000); OK(!g_sets && worn(1, 0) == mine);  // worn and there: left alone
        auto drop = [](int i) { e_free(g_case[1][i].outfit); g_case[1][i].outfit = 0xFFFF; g_case[1][i].name = g_case[1][i].number = 0; };
        drop(10); g_clock += 1000; worn::tick(); OK(!g_sets); wear(1, 10, 7002); run(2000); OK(!g_sets && worn(1, 0) == mine);  // empty for a moment only, while a save loads
        drop(10); g_control = 0; run(3000); OK(!g_sets); g_control = 1; run(2000); OK(g_sets == 2 && worn(1, 0) == worn::CURRENT && worn(1, 1) == worn::CURRENT && worn(0, 0) == worn::CURRENT);  // a save made by 0.4.0 after such a delete
        // the delete itself: the game says that Current Outfit is worn before the slot is empty, not after
        static u32 seen; static int wears; seen = 0; wears = 0; worn::g_wear = [](u32 who, u32 slot, u8 k, u8 how) { OK(how == 6 && k < 2); wears++; for (int w = 0; w < 2; w++) if (WHO[w] == who) *(u32*)(g_chars + w * 0x948 + 0x20 + 4 * k) = slot; };
        worn::g_set = [](u32 who, u32 outfit, u32 slot) -> u8 { seen = worn::slot_of(who, 0); for (auto& c : g_case[who == WHO[1]]) if (c.slot == slot) { e_free(c.outfit); c.outfit = outfit; c.name = c.number = 0; } return 1; };
        auto fresh = [](int pieces) { u32 h = 0; e_new(&h, 0, 1); Piece p = {}; p.item = 7100; if (pieces) e_add(&p, h, 0, 0); return h; };
        wear(1, 10, 7002); worn(1, 0) = worn(1, 1) = mine; OK(worn::my_set(WHO[1], fresh(0), mine) == 1 && seen == worn::CURRENT && worn(1, 1) == worn::CURRENT && wears == 2 && worn(0, 0) == worn::CURRENT); g_sets = 0; run(2000); OK(!g_sets);
        wear(1, 10, 7002); wear(1, 11, 7004); worn(1, 0) = worn(1, 1) = g_case[1][11].slot; wears = 0; worn::my_set(WHO[1], fresh(0), mine); OK(!wears && worn(1, 0) == g_case[1][11].slot);  // another one than the worn one
        wear(1, 10, 7002); worn(1, 0) = worn(1, 1) = mine; worn::my_set(WHO[1], fresh(1), mine); OK(!wears && worn(1, 0) == mine);  // clothes are put into it: not a delete
        worn(1, 0) = worn(1, 1) = ten; worn::my_set(WHO[1], fresh(0), ten); OK(!wears && worn(1, 0) == ten); wear(1, 3, 7001); drop(10); g_sets = 2;  // one of the ten: the script does it itself
        wear(1, 10, 7003); worn(1, 0) = worn(1, 1) = ten; run(2000); OK(g_sets == 2); drop(3); run(2000); OK(g_sets == 2 && worn(1, 0) == ten);  // one of the game's own ten: the game's business
        drop(11); worn(1, 0) = g_case[1][11].slot; run(2000); OK(g_sets == 3 && worn(1, 0) == worn::CURRENT && worn(1, 1) == ten);
    }
    // our script is gone (plugin reload): the game's menu must not wait for ever
    ren::g_on = true; ren::g_state = ren::ASKED; u8 out = 1; ren::g_beat = GetTickCount64() - 11000; OK(ren::ask(REN_WAIT, &out) && !out && ren::g_state == ren::CLOSED);
    if (argc > 1) {  // the game's own code: every function as expected
        HANDLE f = CreateFileA(argv[1], GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); HANDLE m = CreateFileMappingW(f, 0, PAGE_READONLY, 0, 0, 0); const u8* e = (const u8*)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0); OK(e != 0);
        if (e) { auto* nt = (IMAGE_NT_HEADERS64*)(e + *(u32*)(e + 0x3C)); auto* s = IMAGE_FIRST_SECTION(nt); for (const keep::Fn& x : keep::F) { bool same = false; for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) if (x.at >= s[i].VirtualAddress && x.at < s[i].VirtualAddress + s[i].SizeOfRawData) same = keep::as_expected(e + s[i].PointerToRawData + (x.at - s[i].VirtualAddress), x); OK(same); } printf("engine: %d functions as expected\n", (int)keep::NFN); }
    }
    printf(bad ? "%d FAILED\n" : "PASS\n", bad); return bad != 0;
}
