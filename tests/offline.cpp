// Offline tests: the longer enum on the real script file, the slot numbers, typing with a pad. offline.exe <native.zscript> [the game's exe]
#define REN_SCREEN test_screen
#define NOMINMAX
#include <windows.h>
static bool test_screen(SIZE* s) { s->cx = 1920; s->cy = 1080; return true; }
// Fix the digit used in the name round trip across keyboard layouts.
static int test_unicode(UINT vk, UINT scan, const BYTE* state, LPWSTR text, int len, UINT flags, HKL layout) {
    if (vk == '7' && len > 0) { *text = L'7'; return 1; }
    return ToUnicodeEx(vk, scan, state, text, len, flags, layout);
}
#define REN_UNICODE test_unicode
#include "../src/moreoutfits.cpp"
static int bad = 0;
#define OK(x) do { bool ok_ = (x); if (!ok_) { bad++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)
static std::vector<u8> file(const char* f) { FILE* i = fopen(f, "rb"); std::vector<u8> v; if (!i) return v; fseek(i, 0, SEEK_END); v.resize(ftell(i)); rewind(i); fread(v.data(), 1, v.size(), i); fclose(i); return v; }
static u8* load(const std::vector<u8>& f) { u8* m = (u8*)VirtualAlloc(0, f.size(), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); memcpy(m, f.data(), f.size()); *(u64*)(m + grow::TYPE + 40) = (u64)m + grow::LINK; return m; }
static void set(int total) { g_total = total; g_extra = total - 10; g_limit = g_extra ? g_new[g_extra - 1] - SLOT_BASE + 1 : 0; prepare(); }
static std::vector<u32> read_enum(u8* m) {  // as the script machine does: pointer -> link -> pool + link
    u8* p = *(u8**)(m + grow::TYPE + 40); u32 n = *(u32*)(m + grow::TYPE + 48); u32 link = *(u32*)p; std::vector<u32> v(n); memcpy(v.data(), m + grow::POOL + link, 4 * n); return v;
}
static void push(unsigned b) { shield::note(std::vector<unsigned>{b, 0, 0, 0, 0, 0, 0}.data()); ren::pad::tick(); shield::note(std::vector<unsigned>(7).data()); ren::pad::tick(); }
// The item search as another mod would answer it.
static u8 g_fake[2][0x60]; static volatile LONG g_calls[2];
template <int N> static u8* fake_find(void*, u32 id) { InterlockedIncrement(&g_calls[N]); for (u32 x : ITEMS) if (x == id) { *(u32*)(g_fake[N] + 0xC) = TYPE_OUTFIT; return g_fake[N]; } return 0; }
static void jump_to(u8* at, void* to) { const u8 j[6] = {0xFF, 0x25, 0, 0, 0, 0}; memcpy(at, j, 6); memcpy(at + 6, &to, 8); }
static u8* target(u8* at) { int d; memcpy(&d, at + 1, 4); return at + 5 + d; }
static u8* map_exe(const char* name, size_t* size) {
    std::vector<u8> f = file(name); if (f.size() < 0x1000) return 0;
    auto* nt = (IMAGE_NT_HEADERS64*)&f[*(u32*)&f[0x3C]]; auto* s = IMAGE_FIRST_SECTION(nt); *size = nt->OptionalHeader.SizeOfImage;
    u8* m = (u8*)VirtualAlloc(0, *size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    for (int i = 0; m && i < nt->FileHeader.NumberOfSections; i++, s++) memcpy(m + s->VirtualAddress, &f[s->PointerToRawData], std::min(s->SizeOfRawData, s->Misc.VirtualSize));
    return m;
}
static void engine_test(const char* exe) {  // on a copy of the game's code; nothing of the game runs
    size_t size = 0; u8* m = map_exe(exe, &size); OK(m != 0); if (!m) return;
    std::vector<u8> before(m, m + size); g_game = m; OK(hook_engine());
    OK(worn::hook() && target(m + worn::R_CALL_SET) == g_page + 240 && *(void**)(g_page + 246) == (void*)worn::my_set && worn::g_set == (void*)(m + 0x3E96300) && !worn::hook());  // a second time: not our business any more
    int calls = 0; for (u32 r : R_FIND) calls += target(m + r) == g_page + 16; OK(calls == NF);
    size_t odd = 0; for (size_t i = 0; i < size; i++) if (m[i] != before[i]) {
        bool ours = i >= R_CALL && i < R_CALL + 5; for (u32 r : R_FIND) ours |= i > r && i < r + 5ull; for (u64 r : R_OWN) ours |= i >= r && i < r + 5; for (u64 r : R_UNL) ours |= i >= r && i < r + 5; ours |= i > worn::R_CALL_SET && i < worn::R_CALL_SET + 5; odd += !ours; }
    OK(!odd); OK(!memcmp(m + R_ITEM, &before[R_ITEM], 64));  // nothing else changed, the function itself least of all
    set(64); const u32 mine = ITEM_BASE | (g_new[g_extra - 1] & 0xFFFF); int db = 0; auto ask = [&](u32 id) { return ((FindItem)target(m + R_FIND[7]))(&db, id); };
    jump_to(m + R_ITEM, (void*)fake_find<0>); OK(ask(mine) && *(u32*)(ask(mine) + 8) == mine && *(u32*)(ask(mine) + 0x28) == g_new[g_extra - 1] && ask(ITEMS[0]) == g_fake[0] && !ask(0x12345678)); OK(g_calls[0] > 0);
    memcpy(m + R_ITEM, &before[R_ITEM], 14); jump_to(m + R_ITEM, (void*)fake_find<1>);  // the other mod takes its jump off, a third one puts its own there
    OK(ask(mine) && ask(ITEMS[0]) == g_fake[1] && !ask(0x12345678)); OK(g_calls[1] > 0);
    OK(worn::allocator_matches());
    m[0x1AD8DA5] ^= 1; OK(!worn::allocator_matches()); m[0x1AD8DA5] ^= 1;
    // Interrupt either stage with Purple Drank. It must still reach the game.
    u8 answer=0;
    constexpr u32 purple=0x2344AD8C;
    for(u32 who:keep::WHO) {
        OK(ren::ask(REN_ASK,&answer)); OK(!ren::ask(purple,&answer));
        OK(ren::ask(REN_ASK,&answer)); OK(ren::ask(who,&answer));
        OK(!ren::ask(purple,&answer)); OK(!ren::ask(ITEMS[0],&answer));
        for(u32 item:{mine,ITEMS[0]}) {
            OK(ren::ask(REN_ASK,&answer)); OK(ren::ask(who,&answer)); OK(ren::ask(item,&answer));
        }
    }
    {
        namespace p = ren::pad;
        auto frame=[](unsigned b){ unsigned st[7]={b}; shield::note(st); ren::pad::tick(); };
        ren::V.textLabelGet=+[](uint32_t,char*,int){return 0;};
        ren::g_state=ren::OPEN; ren::g_done=0; ren::g_padLast=true;
        ren::g_text.clear(); ren::g_caret=0; ren::g_all=false; ren::g_was=ren::GENERIC;
        ren::pre::g_on=false; p::begin();
        frame(p::LEFT|p::A); frame(p::LEFT|p::A); OK(ren::g_text.empty());
        frame(p::LEFT); frame(p::LEFT|p::A); frame(p::LEFT);
        frame(p::LEFT|p::MENU); OK(ren::g_text==L"A" && ren::g_done==1);
        ren::finish(); OK(ren::g_state==ren::READY);
        u32 firstKey=ren::g_new;
        ren::g_state=ren::OPEN; ren::g_all=true; ren::g_was=firstKey;
        for (int key : {int('7'), VK_RETURN}) {
            BYTE scan=(BYTE)MapVirtualKeyW(key,MAPVK_VK_TO_VSC);
            ren::on_key(key,0,scan,0,0,0,0); ren::on_key(key,0,scan,0,0,0,1);
        }
        OK(ren::g_done==1 && ren::g_text==L"7");
        ren::finish(); OK(ren::g_state==ren::READY && ren::g_new!=firstKey);
        ren::g_names.clear(); ren::load();
        OK(ren::find(firstKey) && !strcmp(ren::find(firstKey),"A"));
        OK(ren::find(ren::g_new) && !strcmp(ren::find(ren::g_new),"7"));
        printf("rename: held direction, pad Menu, keyboard Enter, names file reload checked\n");
    }
    g_game = m; memcpy(m + R_FIND[3], "\x90\x90\x90\x90\x90", 5); g_db = 0; g_game = 0; VirtualFree(m, 0, MEM_RELEASE);
    printf("engine: %d calls redirected, another mod's jumps make no difference\n", calls);
}
static volatile LONG g_stop, g_one, g_two; static u8* g_site;
static int one() { InterlockedIncrement(&g_one); return 1; }
static int two() { InterlockedIncrement(&g_two); return 2; }
static DWORD WINAPI caller(LPVOID) { while (!g_stop) { int r = ((int (*)())g_site)(); if (r != 1 && r != 2) ExitProcess(3); } return 0; }
static void redirect_test() {  // calls are changed while other threads run them, also where one lies across two cache lines
    u8* m = (u8*)VirtualAlloc(0, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE); jump_to(m, (void*)one); jump_to(m + 32, (void*)two);
    for (int at = 0; at < 64; at += at < 58 ? 13 : 1) {
        u8* f = m + 1024 + at - 4; g_site = f; memcpy(f, "\x48\x83\xEC\x28\xE8\0\0\0\0\x48\x83\xC4\x28\xC3", 14); { int d = (int)(m - (f + 9)); memcpy(f + 5, &d, 4); }
        FlushInstructionCache(GetCurrentProcess(), m, 4096); g_stop = g_one = g_two = 0; HANDLE h[4]; for (HANDLE& x : h) x = CreateThread(0, 0, caller, 0, 0, 0);
        for (int i = 0; i < 3000; i++) OK(redirect(f + 4, m + (i & 1 ? 0 : 32)));
        while (!g_one) Sleep(0); OK(redirect(f + 4, m + 32)); Sleep(5); g_two = 0; Sleep(5); OK(g_two > 0); g_stop = 1; OK(WaitForMultipleObjects(4, h, TRUE, 5000) == WAIT_OBJECT_0); for (HANDLE x : h) CloseHandle(x);
    }
    VirtualFree(m, 0, MEM_RELEASE);
}
int main(int argc, char** argv) {
    files::g_dir = L".\\";
    for (int i = 0; i < OLD; i++) g_new[i] = SLOT_BASE | (OTHER[i] & 0xFFFF); std::sort(g_new, g_new + OLD); for (int i = OLD; i < MOST; i++) g_new[i] = SLOT_BASE | (0xFCCC + i - OLD);
    for (int i = 1; i < MOST; i++) OK(g_new[i] > g_new[i - 1]);
    std::vector<u8> f = file(argv[1]); OK(f.size() > 0x220000);
    for (int total : {32, 40, 58, 64}) {
        set(total); u8* m = load(f); OK(grow::state(m) == 1); OK(grow::up(m)); OK(grow::state(m) == 2); OK(grow::up(m));
        std::vector<u32> v = read_enum(m); OK((int)v.size() == total); for (size_t i = 1; i < v.size(); i++) OK((int)v[i] > (int)v[i - 1]);
        for (u32 t : TEN) OK(std::count(v.begin(), v.end(), t) == 1); for (u32 t : OTHER) OK(std::count(v.begin(), v.end(), t) == 1); for (int i = OLD; i < g_extra; i++) OK(std::count(v.begin(), v.end(), g_new[i]) == 1);
        // what the changed scripts make of each value: exactly our slots and the ten, once each
        std::vector<u32> got; for (u32 x : v) if (std::find(TEN, TEN + 10, x) == TEN + 10 && (x & 0xFFFF) < g_limit) got.push_back(SLOT_BASE | (x & 0xFFFF)); std::sort(got.begin(), got.end()); OK((int)got.size() == g_extra && std::equal(got.begin(), got.end(), g_new));
        // nothing else in the file is different: only the room, the link after it, the pointer and the number
        u32 other = 0; for (size_t i = 0; i < f.size(); i++) if (m[i] != f[i] && !(i >= grow::ROOM && i < grow::ROOM_END + 4) && !(i >= grow::TYPE + 40 && i < grow::TYPE + 52)) other++; OK(!other);
        OK(*(u32*)(m + grow::ROOM_END) + grow::POOL == grow::TWIN);
        VirtualFree(m, 0, MEM_RELEASE);
    }
    set(64); { u8* m = load(f); m[grow::VALUES + 5] ^= 1; OK(grow::state(m) == 0 && !grow::up(m)); m[grow::VALUES + 5] ^= 1; m[grow::ROOM + 9] ^= 1; u8* c = load(f); c[grow::ROOM + 9] ^= 1; OK(!grow::up(m)); OK(!memcmp(m + 0x300, c + 0x300, grow::TYPE - 0x300)); VirtualFree(m, 0, MEM_RELEASE); VirtualFree(c, 0, MEM_RELEASE); }  // not as expected: nothing written
    // the check that empties outfits must stay the game's own
    for (int s : {0, 3}) for (int b = g_scripts[s].first; b < g_scripts[s].first + g_scripts[s].count; b++) { u32 keep = s ? KEEP_STORY : KEEP_SHARED; OK(g_blocks[b].at + g_blocks[b].len <= keep || g_blocks[b].at >= keep + KEEP_LEN); }
    OK(g_scripts[NS - 1].first + g_scripts[NS - 1].count == (int)(sizeof g_blocks / sizeof g_blocks[0])); for (int s = 1; s < NS; s++) OK(g_scripts[s].first == g_scripts[s - 1].first + g_scripts[s - 1].count);
    // changed scripts: each block must read as "changed" with the new limit
    { u8* m = load(f); const Script& n = g_scripts[1]; OK(state(m, n) == 1); for (int b = n.first; b < n.first + n.count; b++) put(m, g_blocks[b]); OK(state(m, n) == 2); VirtualFree(m, 0, MEM_RELEASE); }
    {   // ViceHook changes GetAsyncKeyState: its answer must not count for Shift and Ctrl+V. Here it says that every key is down
        u8* a = (u8*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetAsyncKeyState"); u8 was[6]; memcpy(was, a, 6); DWORD o; VirtualProtect(a, 6, PAGE_EXECUTE_READWRITE, &o); const u8 lie[6] = {0xB8, 0, 0x80, 0xFF, 0xFF, 0xC3}; memcpy(a, lie, 6);
        OK(GetAsyncKeyState(VK_F24) < 0 && !ren::held(VK_F24)); OK(!ren::held(VK_F23)); memcpy(a, was, 6); VirtualProtect(a, 6, o, &o);
    }
    using namespace ren; g_text.clear(); g_all = false; pad::begin(); push(0); OK(!pad::g_on); push(pad::A); OK(pad::g_on && g_text.empty());
    push(pad::A); OK(g_text == L"A"); push(pad::RIGHT); push(pad::A); OK(g_text == L"Ab"); push(pad::Y); push(pad::DOWN); push(pad::A); OK(g_text == L"Ab l"); push(pad::X); OK(g_text == L"Ab ");
    push(pad::RB); push(pad::A); OK(g_text.size() == 4 && g_text[3] == L'\u00EB'); push(pad::LEFT); push(pad::LEFT); OK(g_text.size() == 4); push(pad::UP); push(pad::UP); push(pad::A); OK(g_text[4] == L')' );
    for (int i = 0; i < 30; i++) push(pad::A); OK(g_text.size() == MAXLEN); push(pad::MENU); OK(ren::g_done == 1); ren::g_done = 0; shield::note(std::vector<unsigned>{pad::MENU, 0, 0, 0, 0, 0, 0}.data()); OK(pad::held()); shield::note(std::vector<unsigned>(7).data()); OK(!pad::held()); g_state = OPEN; on_key('A', 0, 0x1E, 0, 0, 0, 0); OK(!pad::g_on);
    for (auto& s : pad::KEYS) { OK(s.size() == pad::COLS * pad::ROWS); for (wchar_t c : s) OK(allowed(c)); }
    unsigned st[7] = {0}; float y = -1; memcpy(st + 4, &y, 4); shield::note(st); unsigned now; OK(pad::read(&now) && now == pad::DOWN && !pad::read(&now));
    // the game's own names
    V.textLabelGet = [](uint32_t k, char* b, int n) { for (auto& p : pre::ALL) if (p.name == k) return snprintf(b, n, "Name %08X", k); return 0; };
    pre::read(); for (u32 who : {0x072B3FF4u, 0xD058819Fu}) { ren::g_who = who; ren::g_was = 0x5A23B5D0; pre::open(); OK(pre::g_on && pre::g_list.size() == 26); OK(pre::g_list[pre::g_at].name == 0x5A23B5D0);
        bool j = false, l = false; for (auto& c : pre::g_list) { j |= c.name == 0xFDEFFEF1; l |= c.name == 0x59D2B6B9; } OK(j == (who == 0x072B3FF4) && l == !j); }
    OK(pre::shown(GENERIC, "Outfit", 0) == "Outfit 1" && pre::shown(1, "Denim", 0) == "Denim" && pre::shown(1, "Denim", 1) == "Denim 2");
    for (int s = 0; s < 26; s++) { int a = s; for (int d = 0; d < 9; d++) { pre::g_at = s; pre::move(d % 3 - 1, 0); OK(pre::g_at >= 0 && pre::g_at < 26 && pre::g_at / 3 == s / 3); pre::g_at = s; pre::move(0, d % 3 - 1); OK(pre::g_at >= 0 && pre::g_at < 26 && pre::g_at % 3 == s % 3); }
        pre::g_at = a; for (int d = 0; d < (s % 3 == 2 ? 8 : 9); d++) pre::move(0, 1); OK(pre::g_at == s); }
    ren::g_text = L"abc"; ren::g_done = 0; ren::g_state = OPEN; pre::g_on = false; ren::on_key(VK_TAB, 0, 0, 0, 0, 0, 0); OK(pre::g_on); ren::on_key(VK_TAB, 0, 0, 0, 0, 0, 1); ren::on_key(VK_ESCAPE, 0, 0, 0, 0, 0, 0); OK(!pre::g_on && !ren::g_done && ren::g_text == L"abc"); ren::on_key(VK_ESCAPE, 0, 0, 0, 0, 0, 1);
    ren::on_key(VK_TAB, 0, 0, 0, 0, 0, 0); pre::g_at = 0; ren::on_key(VK_RIGHT, 0, 0, 0, 0, 0, 0); ren::on_key(VK_RETURN, 0, 0, 0, 0, 0, 0); OK(ren::g_done == 3 && ren::g_new == 0xA1C4C511); ren::finish(); OK(ren::g_state == READY && !ren::g_done);
    ren::g_state = OPEN; pre::g_on = false; pad::begin(); push(0); push(pad::VIEW); OK(pre::g_on && pad::g_on); push(pad::DOWN); push(pad::B); OK(!pre::g_on && !ren::g_done); push(pad::VIEW); pre::g_at = 0; push(pad::A); OK(ren::g_done == 3 && ren::g_new == GENERIC); ren::g_done = 0; ren::g_state = CLOSED;
    // a real pad: ViceHook also tells its buttons as keys (VK_GAMEPAD_A 0xC3 ... )
    ren::g_state = CLOSED; on_key(0xC9, 0, 0, 0, 0, 0, 0); pad::begin(); OK(pad::g_on); ren::g_state = OPEN; ren::g_done = 0; pre::g_on = false; ren::g_text = L"abc"; ren::g_caret = 3;
    push(0); push(pad::VIEW); on_key(0xCC, 0, 0, 0, 0, 0, 0); on_key(0xCC, 0, 0, 0, 0, 0, 1); OK(pad::g_on && pre::g_on); push(pad::B); on_key(0xC4, 0, 0, 0, 0, 0, 0); OK(pad::g_on && !pre::g_on && !ren::g_done && ren::g_text == L"abc"); push(pad::B); OK(ren::g_done == 2);
    ren::g_done = 0; ren::g_state = CLOSED; on_key(VK_CONTROL, 0, 0, 0, 0, 0, 0); pad::begin(); OK(!pad::g_on); ren::g_state = OPEN; on_key(0xC9, 0, 0, 0, 0, 0, 0); OK(pad::g_on); on_key('A', 0, 0x1E, 0, 0, 0, 0); OK(!pad::g_on); ren::g_state = CLOSED;
    on_key(0xD1, 0, 0, 0, 0, 0, 0); pad::begin(); ren::g_state = OPEN; for (int k : {VK_MENU, VK_LMENU, VK_SHIFT, VK_LSHIFT, VK_F1, VK_F12, VK_LWIN, VK_SNAPSHOT, VK_VOLUME_UP}) { on_key(k, 0, 0, 0, 0, 0, 0); on_key(k, 0, 0, 0, 0, 0, 1); } on_key(VK_TAB, 0, 0, 0, 1, 0, 0); on_key(VK_TAB, 0, 0, 0, 1, 0, 1); OK(pad::g_on && ren::g_padLast && !ren::g_done && !pre::g_on); on_key(VK_LCONTROL, 0, 0, 0, 0, 0, 0); OK(!pad::g_on && !ren::g_padLast); ren::g_ctrl = false; ren::g_state = CLOSED;
    CreateDirectoryW(L"audit-fixtures", nullptr);
    files::g_dir = L".\\audit-fixtures\\";
    for (auto value : {"64","31","10","32 ; comment","","abc","6O","31oops","0","65","999999999999999"}) {
        FILE* f=files::open(L"MoreOutfits.ini", L"wb"); OK(f!=nullptr);
        fprintf(f,"[MoreOutfits]\r\noutfits=%s\r\n", value); fclose(f);
        load_settings();
        const int want = !strcmp(value,"10") ? 10 : !strcmp(value,"31") ? 31 : !strcmp(value,"32 ; comment") ? 32 : 64;
        OK(g_total == want);
        printf("AUDIT outfits='%s' total=%d extra=%d\n",value,g_total,g_extra);
    }
    for (auto eol : {"\r\n","\n","\r",""}) {
        FILE* f=files::open(ren::FILE_,L"wb"); OK(f!=nullptr);
        fprintf(f,"5AFC0001=First%s",eol);fclose(f);
        OK(ren::save(ren::KEY+2,"Second"));
        ren::g_names.clear();ren::load();
        OK(ren::find(ren::KEY+1) && !strcmp(ren::find(ren::KEY+1),"First"));
        OK(ren::find(ren::KEY+2) && !strcmp(ren::find(ren::KEY+2),"Second"));
        printf("AUDIT final newline=%d first='%s' second='%s'\n",*eol!=0,ren::find(ren::KEY+1),ren::find(ren::KEY+2)?ren::find(ren::KEY+2):"MISSING");
    }
    {   // scripts Windows took out of RAM (0.3.2 and older found none of them), memory never used, a script changed by another mod
        std::string dir = argv[1]; dir.resize(dir.find_last_of("/\\") + 1); set(64);
        std::vector<u8> s[4] = {file((dir + "shared.zscript").c_str()), f, file((dir + "antiqueintro.zscript").c_str()), file((dir + "gamemodes.zscript").c_str())};
        const u64 MB4 = 0x400000, SIZE = 64 * MB4; u8* area = (u8*)VirtualAlloc((void*)0x1640000000, SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); OK(area != 0);
        u8* at[4]; u8* p = area; for (int k = 0; k < 4; k++) { OK(s[k].size() > 0x1000); at[k] = p; memcpy(p, s[k].data(), s[k].size()); p += (s[k].size() + MB4 - 1) & ~(MB4 - 1); }
        auto forget = [] { for (int k = 0; k < 4; k++) g_at[k] = g_odd[k] = 0; };
        auto found = [&] { int n = 0; for (int k = 0; k < 4; k++) n += g_at[k] == at[k]; return n; };
        auto used = [&] { int n = 0; for (u8* q = p; q < area + SIZE; q += 4096) { PSAPI_WORKING_SET_EX_INFORMATION w = {q}; K32QueryWorkingSetEx(GetCurrentProcess(), &w, sizeof w); n += w.VirtualAttributes.Flags != 0; } return n; };
        const u64 lo = LOW, hi = HIGH;
        forget(); search(lo, hi, STEP); OK(found() == 4);
        K32EmptyWorkingSet(GetCurrentProcess()); forget(); search(lo, hi, 0x10000); OK(found() == 0 && g_out > 0);
        search_out(lo, hi, 0); OK(found() == 4);
        K32EmptyWorkingSet(GetCurrentProcess()); forget(); search_out(lo, hi, 11); OK(found() == 4); OK(used() == 0);  // the finest search: still nothing touched that was never used
        K32EmptyWorkingSet(GetCurrentProcess()); forget(); search_out(lo, hi, 5); OK(found() == 4); OK(used() <= 4 * 64);
        const Block& last = g_blocks[g_scripts[0].first + g_scripts[0].count - 1]; at[0][last.at + 5] ^= 1; forget(); search(lo, hi, 0x10000); OK(!g_at[0] && g_odd[0] == at[0] && g_same[0] == g_scripts[0].count - 1 && found() == 3); why_missing(0); why_missing(2);
        at[0][last.at + 5] ^= 1; search(lo, hi, 0x10000); OK(g_at[0] == at[0] && !g_odd[0]);
        VirtualFree(area, 0, MEM_RELEASE); forget();
        // each script in a piece of memory of its own at a multiple of 64 KB, as in larp 1.4 (0.3.3 and older: not found), or far outside the usual places
        for (u64 where : {0xA7E210000ULL, 0x23C5530000ULL, 0x61234570000ULL}) {
            u64 a = where; for (int k = 0; k < 4; k++) { at[k] = (u8*)VirtualAlloc((void*)a, s[k].size(), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); OK(at[k] == (u8*)a); if (at[k]) memcpy(at[k], s[k].data(), s[k].size()); a += ((s[k].size() + 0xFFFF) & ~0xFFFFull) + 0x30000; }
            const bool far_ = where > HIGH; forget(); search(LOW, HIGH, STEP); OK(found() == (far_ ? 0 : 4));
            forget(); DWORD t = GetTickCount(); search(0x10000, 0x7FFFFFFF0000ULL, STEP); OK(found() == 4); printf("scripts at %llX: found, everywhere in %lu ms\n", where, GetTickCount() - t);
            K32EmptyWorkingSet(GetCurrentProcess()); forget(); search_out(LOW, HIGH, far_ ? 5 : 0); OK(found() == 4);  // not in RAM: at the first look
            for (int k = 0; k < 4; k++) VirtualFree(at[k], 0, MEM_RELEASE);
        }
        forget();
    }
    redirect_test(); if (argc > 2) engine_test(argv[2]);
    printf(bad ? "%d FAILED\n" : "PASS\n", bad); return bad != 0;
}
