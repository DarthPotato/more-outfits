// Copies of the saved outfits, and putting them back. Without the mod the game drops outfits 11 and up at its next autosave. So the mod
// writes what is in the slots to small files outside the mods folder, and can fill empty slots from them again.
//  - Reading: an outfit is a list of { item, style }. The game's thread looks once a second; nothing is written unless something changed
//    and then stayed the same for 10 seconds. The worker thread writes the files.
//  - Putting back: the same calls, in the same order, as the game's own save loader (0x28851C0). Only empty slots are filled.
//  - Stories: every backup has the number of its story. A loaded save belongs to the story whose newest backup it looks like (whose()).
//    What isn't of this story is never compared, replaced or put back, unless the player picks it.
//  - Asking: when a loaded save lost outfits (lost()), a window asks. What the player removes while the mod runs is in the newest backup as
//    removed, so it doesn't ask for that. After "not now" the next backups still hold the lost ones, marked; after the second time they don't.
// Included after rename.h: it uses its names, its drawing and its script.
#pragma once
#ifndef KEEP_NOW  // the tests give their own
#define KEEP_NOW GetTickCount64
#endif
namespace keep {
static const u32 WHO[2] = {0x072B3FF4, 0xD058819F};  // Jason, Lucia
struct Fn { u64 at, hash; int tls; };  // hash: FNV-1a 64 of the first 32 bytes. tls: where in them the 9 bytes "mov rax, gs:[58h]" are, which launchers replace (Vodka: a call); they are left out
enum { LOOK, OF, SOUND, EMPTY, NEW, SET, ADD, TAGGED, FREE, LOCK, UNLOCK, NFN };
static const Fn F[NFN] = {
    {0x1143140, 0xED5EAC87D573EE6CULL},  // LOOK: outfit -> { u32 room, u32 count, Piece* }
    {0x1143180, 0xE34A727CBF2031A9ULL},  // OF: (out, character, slot) the outfit in a slot
    {0x27A5390, 0x691B4AC6CFEDD0B6ULL},  // SOUND: can this outfit be changed?
    {0x27750B0, 0x0328784E47CB7513ULL},  // EMPTY: takes everything out of it
    {0x1AD8D40, 0x1573E33D655C3896ULL},  // NEW: (out, flag out, 1) a new one
    {0x27C4960, 0xD5A9F890435B937AULL},  // SET: (character, outfit, slot)
    {0x1D8E120, 0x49FE75331AA82158ULL},  // ADD: (Piece*, outfit, 0, 0)
    {0x3E47B90, 0xBBAB3A9EE7A8D5F4ULL},  // TAGGED: (0, item, tag)
    {0x1AD8A70, 0x7F740AAE2F5CA57AULL},  // FREE: (outfit)
    {0x4B40, 0xBE936A72C191178EULL, 18},  // LOCK, UNLOCK: (the lock of all outfits). A thread may take it again while it has it
    {0x4D9DAB0, 0x3D5FB45E89B957C9ULL}};
static const u32 NOT_SAVED = 0x16962B54;  // the tag of items the game leaves out of a save
static const u64 R_LOCK = 0x7895AB8;
static const int MOST_FILES = 30, CALM = 10000;

struct Piece { u32 item, style; };
struct Outfit { u32 who, slot, name, number; std::string text; std::vector<Piece> pieces; bool away = false; };  // text: of a typed name. away: not in the save; kept from an older backup
typedef std::vector<Outfit> Set;
struct Snap { int seq = 0, story = 0; std::wstring file; std::string when; Set set; };

bool g_on = true; static bool g_use = false;          // backup=1; and the game's functions are as expected
static std::wstring g_dir;                             // with a trailing backslash
static std::vector<Snap> g_snaps;                      // oldest first. The worker fills it once, then only the game's thread uses it
static std::vector<int> g_refused;                     // the backups the player said "not now" to
static volatile LONG g_loaded = 0, g_dead = 0, g_bad = 0;          // backups read; there are none this time; a file could not be written yet
static volatile LONG g_open = 0, g_again = 0;          // files not written yet; try them again now
struct Job { std::wstring file; std::string body; bool append; std::vector<std::wstring> drop; bool told = false; };
static SRWLOCK g_jobLock = SRWLOCK_INIT; static std::vector<Job> g_jobs;

// ---- the file ----
static bool is_ten(u32 slot) { for (u32 x : TEN) if (x == slot) return true; return false; }
static bool is_ours(u32 slot) { return (slot & 0xFFFF0000) == SLOT_BASE; }
static std::string format(const Snap& s) {
    std::string o = "# More Outfits: a copy of your saved outfits, made by the mod. It can put them back if they are gone. A changed file is not used.\r\nbackup 1 " + s.when + "\r\nstory " + std::to_string(s.story) + "\r\n";
    char b[64];
    for (const Outfit& f : s.set) {
        snprintf(b, sizeof b, "%08X %08X %08X %u %d ", f.who, f.slot, f.name, f.number, (int)f.away); o += b;
        for (size_t i = 0; i < f.pieces.size(); i++) { snprintf(b, sizeof b, "%s%08X:%X", i ? "," : "", f.pieces[i].item, f.pieces[i].style); o += b; }
        o += " =" + f.text + "\r\n";
    }
    snprintf(b, sizeof b, "end %u %016llX\r\n", (unsigned)s.set.size(), fnv((const u8*)o.data(), (unsigned)o.size()));
    return o + b;
}
static bool parse(const std::string& t, Snap* s) {  // false: not one of ours, cut off, or changed
    const size_t end = t.rfind("\r\nend "); if (end == std::string::npos) return false;
    unsigned n = 0; u64 sum = 0; if (sscanf(t.c_str() + end + 2, "end %u %llX", &n, &sum) != 2 || sum != fnv((const u8*)t.data(), (unsigned)end + 2)) return false;
    size_t at = t.find("\r\nbackup 1 "); if (at == std::string::npos || at >= end) return false;
    at += 11; size_t to = t.find("\r\n", at); s->when = t.substr(at, to - at); s->set.clear();
    if (sscanf(t.c_str() + to, " story %d", &s->story) != 1 || s->story < 1) return false; to = t.find("\r\n", to + 2); if (to == std::string::npos) return false;
    while (to < end) {
        at = to + 2; to = t.find("\r\n", at); if (to == std::string::npos) return false;
        const std::string l = t.substr(at, to - at); Outfit f; int k = 0, away = 0;
        if (sscanf(l.c_str(), "%8X %8X %8X %u %d %n", &f.who, &f.slot, &f.name, &f.number, &away, &k) != 5 || !k) return false;
        f.away = away != 0;
        const size_t name = l.find(" =", k); if (name == std::string::npos) return false;
        f.text = l.substr(name + 2);
        for (const char* p = l.c_str() + k; p < l.c_str() + name;) {
            Piece q; int m = 0; if (sscanf(p, "%8X:%8X%n", &q.item, &q.style, &m) != 2 || !m) return false;
            f.pieces.push_back(q); p += m; if (*p == ',') p++;
        }
        if ((f.who != WHO[0] && f.who != WHO[1]) || (!is_ten(f.slot) && !is_ours(f.slot)) || f.pieces.empty() || f.pieces.size() > 400) return false;
        s->set.push_back(f);
    }
    return s->set.size() == n;
}

// ---- comparing ----
static bool same_pieces(const Outfit& a, const Outfit& b) {
    if (a.pieces.size() != b.pieces.size()) return false;
    std::vector<u64> x, y; for (auto& p : a.pieces) x.push_back((u64)p.item << 32 | p.style); for (auto& p : b.pieces) y.push_back((u64)p.item << 32 | p.style);
    std::sort(x.begin(), x.end()); std::sort(y.begin(), y.end()); return x == y;
}
static const Outfit* in(const Set& s, u32 who, u32 slot) { for (auto& o : s) if (o.who == who && o.slot == slot) return &o; return 0; }
static bool covers(const Set& all, const Set& part) {  // the same clothes, and no typed name lost. The same label with another text: the names file is gone or another launcher's, as a new name gets a new label
    for (auto& o : part) { const Outfit* b = in(all, o.who, o.slot); if (!b || !same_pieces(*b, o) || (!o.text.empty() && (b->text.empty() || (b->name == o.name && b->text != o.text)))) return false; } return true;
}
static bool equal(const Set& a, const Set& b) {
    if (a.size() != b.size() || !covers(a, b)) return false;
    for (auto& o : a) { const Outfit* p = in(b, o.who, o.slot); if (p->name != o.name || p->number != o.number || p->text != o.text || p->away != o.away) return false; }
    return true;
}
static int count(const Set& s, u32 who, bool ours) { int n = 0; for (auto& o : s) n += (!who || o.who == who) && (!ours || is_ours(o.slot)); return n; }
static bool past_31(u32 slot) { return is_ours(slot) && (slot & 0xFFFF) >= 0xFCCC; }  // the slots Vausito's mod doesn't have
static int g_story = 0;  // the story of the save that is loaded; 0: none of the backups is of it
static const Snap* newest(int story) { for (size_t i = g_snaps.size(); i--;) if (g_snaps[i].story == story) return &g_snaps[i]; return 0; }
// How alike a save and a backup are; 0: another story. New stories start with the same few outfits, so one that is the same says nothing: it takes half
// of the first ten, also for each character with outfits of ours in the backup. Or half of ours: no story starts with those.
static int alike(const Set& now, const Set& b) {
    int same = 0, of = 0, ours = 0, mine = count(now, 0, true); bool each = true;
    for (u32 w : WHO) {
        int s = 0; for (auto& o : now) if (o.who == w) if (const Outfit* x = in(b, w, o.slot)) if (same_pieces(*x, o)) { if (is_ours(o.slot)) ours++; else s++; }
        const int n = count(now, w, false) - count(now, w, true), m = count(b, w, false) - count(b, w, true);
        same += s; of += std::max(n, m); if (count(b, w, true) && 2 * s < m) each = false;
    }
    return (same && 2 * same >= of && each) || (ours && 2 * ours >= mine) ? same + ours : 0;
}
static int whose(const Set& now) {  // compared with the newest backup of each story only: the older ones look like the start of any story
    int story = 0, best = 0; std::vector<int> seen;
    for (size_t i = g_snaps.size(); i--;) { const Snap& s = g_snaps[i]; if (std::count(seen.begin(), seen.end(), s.story)) continue; seen.push_back(s.story); const int a = alike(now, s.set); if (a > best) { best = a; story = s.story; } }
    return story;
}
static const Snap* by_seq(int seq) { for (auto& s : g_snaps) if (s.seq == seq) return &s; return 0; }
static const Snap* nth(int n) {  // for the menu: 1 is the newest of this story, the other stories' come after its own
    for (int own = 1; own >= 0; own--) for (size_t i = g_snaps.size(); i--;) if ((g_snaps[i].story == g_story) == (own == 1) && --n == 0) return &g_snaps[i];
    return 0;
}
static std::string both(const Set& s) { char b[64]; snprintf(b, sizeof b, "Jason %d, Lucia %d", count(s, WHO[0], false), count(s, WHO[1], false)); return b; }

// ---- the engine's side: game thread only ----
template <class T> static T fn(int i) { return (T)(g_game + F[i].at); }
static bool as_expected(const u8* p, const Fn& f) {
    u8 b[32]; if (!peek(p, b, 32)) return false;
    if (f.tls) memset(b + f.tls, 0, 9);
    return fnv(b, 32) == f.hash;
}
static bool usable() {
    for (const Fn& f : F) if (!as_expected(g_game + f.at, f) && !jump_at(g_game + f.at)) { say("backup: engine code at %llX not as expected (other game version, or another mod)", f.at); return false; }  // a jump: another mod's, it still answers
    return true;
}
struct Look { u32 room, count; const Piece* p; };
static const Look* look_of(u32 outfit) {
    if ((outfit & 0xFFFF) == 0xFFFF) return 0;
    const Look* l = fn<const Look* (*)(u32)>(LOOK)(outfit); return l && l->count && l->count <= 400 && l->p ? l : 0;
}
struct Held { Held() { fn<void (*)(void*)>(LOCK)(g_game + R_LOCK); } ~Held() { fn<void (*)(void*)>(UNLOCK)(g_game + R_LOCK); } };  // while the pieces are read: the game runs its scripts on several threads
static bool filled(const ren::Case& c) { return c.name && (is_ten(c.slot) || is_ours(c.slot)) && look_of(c.outfit); }
static u64 stamp() {  // changes whenever something in the slots does
    u64 h = 1; auto add = [&](u64 v) { h = (h ^ v) * 0x100000001b3ULL; h ^= h >> 29; }; const Held lock;
    for (u32 w : WHO) { int n = 0; const ren::Case* c = ren::cases(w, &n); add(w); for (int i = 0; c && i < n; i++) if (filled(c[i])) {
        const Look* l = look_of(c[i].outfit); add(c[i].slot); add((u64)c[i].name << 32 | c[i].number); for (u32 k = 0; k < l->count; k++) add((u64)l->p[k].item << 32 | l->p[k].style); } }
    return h;
}
static Set read() {
    Set s;
    { const Held lock; for (u32 w : WHO) { int n = 0; const ren::Case* c = ren::cases(w, &n); for (int i = 0; c && i < n; i++) if (filled(c[i])) {
        const Look* l = look_of(c[i].outfit); Outfit o = {w, c[i].slot, c[i].name, c[i].number}; o.pieces.assign(l->p, l->p + l->count); s.push_back(o); } } }
    for (Outfit& o : s) {
        o.pieces.erase(std::remove_if(o.pieces.begin(), o.pieces.end(), [](const Piece& p) { return fn<u8 (*)(u32, u32, u32)>(TAGGED)(0, p.item, NOT_SAVED) != 0; }), o.pieces.end());
        if ((o.name & 0xFFFF0000) == ren::KEY) if (const char* t = ren::find(o.name)) o.text = t;
    }
    s.erase(std::remove_if(s.begin(), s.end(), [](const Outfit& o) { return o.pieces.empty(); }), s.end());
    return s;
}
static bool store_there() { int n; for (u32 w : WHO) if (ren::cases(w, &n)) return g_fills > 0; return false; }
static Set missing(const Set& s, int* no_slot) {  // what the backup has and this save doesn't
    Set r; *no_slot = 0; for (auto& o : s) { const ren::Case* c = ren::one(o.who, o.slot); if (!c) ++*no_slot; else if (!filled(*c)) r.push_back(o); } return r;
}
static bool put_back(const Outfit& o) {
    ren::Case* c = ren::one(o.who, o.slot); if (!c || filled(*c)) return false;
    u32 h = 0xFFFF; fn<void (*)(u32*, u32, u32)>(OF)(&h, o.who, o.slot);
    if ((h & 0xFFFF) == 0xFFFF || !fn<u8 (*)(u32)>(SOUND)(h)) {
        u8 was = 0; fn<void (*)(u32*, u8*, u8)>(NEW)(&h, &was, 1); if ((h & 0xFFFF) == 0xFFFF) return false;
        if (!fn<u8 (*)(u32, u32, u32)>(SET)(o.who, h, o.slot)) { fn<void (*)(u32)>(FREE)(h); return false; }
    } else fn<void (*)(u32)>(EMPTY)(h);
    for (const Piece& p : o.pieces) { Piece q = p; fn<u8 (*)(const Piece*, u32, u8, u8)>(ADD)(&q, h, 0, 0); }  // an item this game doesn't have (a mod's) is left out
    const Look* l = look_of(h); if (!l) return false;  // none of it: the slot stays empty, as without a name it doesn't count
    if (l->count != o.pieces.size()) say("backup: %08X %08X: %u of %u pieces", o.who, o.slot, l->count, (unsigned)o.pieces.size());
    u32 name = o.name, num = o.number;
    if ((name & 0xFFFF0000) == ren::KEY) { name = ren::label_for(name, o.text); num = 0; if (!name) { name = ren::GENERIC; num = 0xFFFFFFFF; } }
    int n = 0; const ren::Case* a = ren::cases(o.who, &n);
    if ((name & 0xFFFF0000) != ren::KEY) for (int i = 0; a && i < n; i++) if (num == 0xFFFFFFFF || (a[i].slot != o.slot && a[i].name == name && a[i].number == num)) { num = ren::free_number(o.who, o.slot, name); break; }
    ((ren::SetCase)(g_game + ren::R_SETNAME))(o.who, o.slot, name); ((ren::SetCase)(g_game + ren::R_SETNUM))(o.who, o.slot, num);
    c = ren::one(o.who, o.slot); return c && filled(*c);
}

// ---- making a backup ----
static std::string g_now = "Load a save first", g_said = "-"; static int g_missing = 0;
static volatile LONG g_pick = 1, g_want = 0, g_save = 0;  // from the menus: which backup, as nth() counts; put that one back (-1: the newest of this story); back up now
static void tell(const char* brief, const char* f, ...) {  // brief: for Kerosene's row, which shows about 22 letters
    char b[200]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a);
    g_said = brief; say("backup: %s", b); if (ren::V.showNotification) ren::V.showNotification((std::string("More Outfits: ") + b).c_str());
}
static void queue(Job j) { InterlockedIncrement(&g_open); AcquireSRWLockExclusive(&g_jobLock); g_jobs.push_back(j); ReleaseSRWLockExclusive(&g_jobLock); }
static Set g_later;  // what the player said "not now" to since the save was loaded
static std::vector<std::wstring> prune() {  // those a newer one of the same story has everything of; then the oldest. Of each story, the newest and the one with the most stay as long as possible
    std::vector<std::wstring> gone; auto drop = [&](size_t i) { gone.push_back(g_snaps[i].file); g_snaps.erase(g_snaps.begin() + i); };
    for (size_t i = 0; i < g_snaps.size();) { bool twice = false; for (size_t k = i + 1; k < g_snaps.size() && !twice; k++) twice = g_snaps[k].story == g_snaps[i].story && covers(g_snaps[k].set, g_snaps[i].set); if (twice) drop(i); else i++; }
    while (g_snaps.size() > MOST_FILES) {
        size_t out = 0; int best = 9;
        for (size_t i = 0; i + 1 < g_snaps.size(); i++) {
            bool last = true, most = true; for (size_t k = 0; k < g_snaps.size(); k++) if (k != i && g_snaps[k].story == g_snaps[i].story) { if (k > i) last = false; if (g_snaps[k].set.size() > g_snaps[i].set.size() || (k > i && g_snaps[k].set.size() == g_snaps[i].set.size())) most = false; }
            const int worth = last ? 2 : most ? 1 : 0; if (worth < best) { best = worth; out = i; }
        }
        drop(out);
    }
    return gone;
}
static void refuse(int seq) { g_refused.push_back(seq); char b[16]; snprintf(b, sizeof b, "%d\r\n", seq); queue({L"not-now.txt", b, true, {}}); }
static void store(const Set& now) {
    SYSTEMTIME t; GetLocalTime(&t); char w[32]; snprintf(w, sizeof w, "%04d-%02d-%02d %02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute);
    Snap s; s.seq = g_snaps.empty() ? 1 : g_snaps.back().seq + 1; s.when = w; s.set = now;
    if (!g_story) { for (auto& o : g_snaps) g_story = std::max(g_story, o.story); g_story++; } s.story = g_story;
    wchar_t f[80]; swprintf_s(f, L"outfits-%06d %04d-%02d-%02d %02d-%02d.txt", s.seq, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute); s.file = f;
    g_snaps.push_back(s); std::vector<std::wstring> gone = prune();
    say("backup: %d of story %d (%s)%s", s.seq, s.story, both(now).c_str(), gone.empty() ? "" : ", takes the place of older ones"); queue({s.file, format(s), false, gone});
    if (!g_later.empty()) refuse(s.seq);  // it holds them too: "not now" was said to them once
}
static int g_ask = 0;  // the backup to ask about
static bool g_fresh = true, g_wait = false;  // a save was loaded and not looked at yet; it lost outfits, and the player has not decided
static Set lost(const Set& now, const Snap& s) {  // what is gone from this save without the player removing it. For a save that was just loaded, and s the newest backup of its story
    Set gone; bool away = false, none = !count(now, 0, true), none32 = true, some32 = false; for (auto& o : now) if (past_31(o.slot)) none32 = false;
    for (auto& o : s.set) if (is_ours(o.slot) && ren::one(o.who, o.slot) && !in(now, o.who, o.slot)) { gone.push_back(o); away |= o.away; some32 |= past_31(o.slot); }
    return away || none || (none32 && some32) ? gone : Set();  // a lower outfits=; no mod; Vausito's mod. Fewer outfits in any other way: an older save, or removed just before the game closed
}
static Set whole(const Set& now) {  // with those that have no slot at the moment (a lower outfits=), and those the player may want later: the newest backup must keep them
    Set r = now; auto keep = [&](Outfit o) { if (!in(r, o.who, o.slot)) { o.away = true; r.push_back(o); } };
    if (const Snap* s = newest(g_story)) for (auto& o : s->set) if (is_ours(o.slot) && !ren::one(o.who, o.slot)) keep(o);
    for (auto& o : g_later) keep(o); return r;
}
static void not_now() {  // the question was answered so, or there can be none
    const Snap* s = newest(g_story); g_wait = false; g_ask = 0; if (s && std::count(g_refused.begin(), g_refused.end(), s->seq) < 2) g_later = lost(read(), *s);
}
static void judge(const Set& now) {
    if (g_fresh) { g_story = whose(now); g_wait = false; g_ask = 0; g_later.clear(); }
    const Snap* s = newest(g_story);
    if (g_fresh || g_wait) {
        const Set gone = s ? lost(now, *s) : Set(); g_wait = !gone.empty() && std::count(g_refused.begin(), g_refused.end(), s->seq) < 2;
        if (g_wait && g_fresh) { g_ask = s->seq; say("backup: this save lost %d outfits that backup %d has", (int)gone.size(), s->seq); }
        g_fresh = false; if (g_wait) return; g_ask = 0;  // not stored: this must not become the newest backup of this story
    }
    const Set all = whole(now); if (!s || !equal(all, s->set)) store(all);
}
static void names(Set* s) {  // typed names whose text is gone (saved_outfits_names.txt went with the mods folder): a backup has them
    for (Outfit& o : *s) if ((o.name & 0xFFFF0000) == ren::KEY && o.text.empty()) for (size_t i = g_snaps.size(); i--;) {
        const Outfit* b = in(g_snaps[i].set, o.who, o.slot); if (!b || b->name != o.name || b->text.empty() || !same_pieces(*b, o)) continue;
        if (ren::name_again(o.name, b->text)) { o.text = b->text; say("backup: the name of %08X is back", o.name); } break; }
    for (Outfit& o : *s) if ((o.name & 0xFFFF0000) == ren::KEY && o.text.empty()) if (const char* t = ren::find(o.name)) o.text = t;
}

// ---- putting one back ----
static Set g_todo; static size_t g_next = 0; static int g_back = 0, g_noSlot = 0; static bool g_busy = false;
static void begin_restore(int seq) {
    const Snap* s = by_seq(seq); if (!s) { tell("No such backup", "There is no such backup."); return; }
    if (!store_there()) { tell("Load your save first", "Load your save first."); return; }
    g_wait = false; g_ask = 0; g_later.clear(); g_todo = missing(s->set, &g_noSlot); g_next = 0; g_back = 0;
    if (g_todo.empty()) { if (g_noSlot) tell("Set outfits=64 first", "%d outfits need more slots: set outfits=64.", g_noSlot); else tell("Nothing is missing", "Nothing is missing from the backup of %s.", s->when.c_str()); return; }
    say("backup: putting back %d outfits of backup %d", (int)g_todo.size(), seq); g_busy = true;
}
static void wish(LONG n) {  // from the menus
    if (!store_there()) { tell("Load your save first", "Load your save first."); return; }
    if (g_fresh) g_story = whose(read());  // asked before the first look
    int none; const Snap* s = n < 0 ? newest(g_story) : nth(n); const bool old = n < 0 && s && missing(s->set, &none).empty() && !none;  // nothing missing from the newest: an older one of this story may have more
    if (old) for (size_t i = g_snaps.size(); i--;) if (g_snaps[i].story == g_story && !missing(g_snaps[i].set, &none).empty()) { s = &g_snaps[i]; break; }
    static int sure = 0; static ULONGLONG until = 0;
    if (!s) { if (n < 0 && !g_snaps.empty()) tell("None of this story", "There is no backup of this story."); else tell("No such backup", "There is no such backup."); return; }
    const bool other = s->story != g_story; if ((other || (old && s != newest(g_story))) && (sure != s->seq || KEEP_NOW() > until)) {
        sure = s->seq; until = KEEP_NOW() + 20000; if (other) tell("Press again if sure", "This backup is of another story. Press again to use it."); else tell("Press again if sure", "Only an older backup has more, %s. Press again to use it.", s->when.c_str()); return; }
    sure = 0; begin_restore(s->seq);
}
static void go_on() {  // a few in every frame
    for (int k = 0; k < 6 && g_next < g_todo.size(); k++, g_next++) if (put_back(g_todo[g_next])) g_back++; else say("backup: %08X %08X could not be put back", g_todo[g_next].who, g_todo[g_next].slot);
    if (g_next < g_todo.size()) return;
    g_busy = false; const int bad = (int)g_todo.size() - g_back; g_todo.clear();
    const std::string brief = std::to_string(g_back) + " back" + (bad ? ", " + std::to_string(bad) + " not" : ""); if (bad) tell(brief.c_str(), "%d outfits are back, %d could not be. Save the game to keep them.", g_back, bad); else tell(brief.c_str(), "%d outfits are back. Save the game to keep them.", g_back);
}

// ---- the question ----
struct Words { const char *title, *gone, *ask, *yes, *no; };  // in the order of ren::WORDS. ask: how many, which backup
static const Words WORDS[] = {
    {"OUTFITS MISSING", "Some of your outfits are gone from this save.", "Missing outfits: %d. Put them back? (Backup: %s)", "PUT BACK", "NOT NOW"},
    {"TENUES MANQUANTES", "Certaines de vos tenues ont disparu de cette sauvegarde.", "Tenues manquantes : %d. Les restaurer ? (Copie : %s)", "RESTAURER", "PAS MAINTENANT"},
    {"OUTFITS FEHLEN", "In diesem Spielstand fehlen einige deiner Outfits.", "Fehlende Outfits: %d. Zur\u00FCckholen? (Sicherung: %s)", "ZUR\u00DCCKHOLEN", "NICHT JETZT"},
    {"COMPLETI MANCANTI", "In questo salvataggio mancano alcuni completi.", "Completi mancanti: %d. Ripristinarli? (Copia: %s)", "RIPRISTINA", "NON ORA"},
    {"FALTAN CONJUNTOS", "A esta partida le faltan algunos de tus conjuntos.", "Conjuntos que faltan: %d. \u00BFRecuperarlos? (Copia: %s)", "RECUPERAR", "AHORA NO"},
    {"FALTAN CONJUNTOS", "A esta partida le faltan algunos de tus conjuntos.", "Conjuntos que faltan: %d. \u00BFRecuperarlos? (Copia: %s)", "RECUPERAR", "AHORA NO"},
    {"TRAJES FALTANDO", "Alguns dos seus trajes sumiram deste save.", "Trajes faltando: %d. Restaurar? (C\u00F3pia: %s)", "RESTAURAR", "AGORA N\u00C3O"}};
static_assert(sizeof WORDS / sizeof WORDS[0] == sizeof ren::WORDS / sizeof ren::WORDS[0], "a language is missing");
static volatile LONG g_box = 0, g_key = 0; static ULONGLONG g_opened = 0; static LONG g_boxFill = 0; static int g_boxCount = 0;
static bool box_open() { return g_box != 0; }
static void on_key(DWORD vk, bool up, bool was) {
    if (!up && !was && KEEP_NOW() - g_opened > 700) { if (vk == VK_RETURN) g_key = 1; else if (vk == VK_ESCAPE || vk == VK_BACK) g_key = 2; }
}
static void stop() { InterlockedExchange(&g_dead, 1); InterlockedExchange(&g_box, 0); g_busy = false; g_use = false; g_said = "Stopped after an error, see MoreOutfits.log"; }
static bool native_true(u64 id, bool arg) { ren::V.nativeInit(id); if (arg) ren::V.nativePush64(0); const uint64_t* r = ren::V.nativeCall(); return r && (*r & 0xFF); }
static bool playing() {  // in the game: not loading, no cutscene, not changing to the other character. The pause menu holds this script anyway
    if (!ren::V.nativeInit || !ren::V.nativePush64 || !ren::V.nativeCall) return true;
    return native_true(0x93551A734004CA67ULL, true) && native_true(0x0430B50DC8065BD9ULL, false)      // IS_PLAYER_PLAYING(0), IS_SCREEN_FADED_IN
        && !native_true(0xAD6886E212DF34E0ULL, false) && !native_true(0x5729033625EDA6F2ULL, false);  // IS_PLAYER_SWITCH_IN_PROGRESS, VI_IS_CUTSCENE_ACTIVE
}
static void draw_box(const Snap& s) {
    ren::measure(); const Words& w = WORDS[ren::g_words - ren::WORDS]; char b[200]; snprintf(b, sizeof b, w.ask, g_boxCount, s.when.c_str());
    using namespace ren; rect(0, 0, g_w, g_h, 0x0C0B11DB);
    const float W = px(688), x = floorf((g_w - W) / 2), y = px(402);
    text(g_title, ren::g_page + " /", x, y, 24, 0x8D8A94FF); text(g_title, w.title, x, y + px(47), 33, 0xFFFFFFFF);
    const float ry = y + px(80), rh = px(132); rect(x, ry, W, rh, 0xFFFFFF14);
    for (int i = 0; i < 2; i++) { const std::string t = i ? b : w.gone; float cap = 17; const float tw = wide_of(g_plain, t, cap), room = W - px(40); if (tw > room) cap *= room / tw; text(g_plain, t, x + px(20), ry + px(i ? 95.f : 48.f), cap, i ? 0xFFFFFFFF : 0xA9A6B1FF); }
    const float r = g_w - px(40), sp = px(28); if (pad::g_on) button(w.yes, "A", button(w.no, "B", r) - sp); else key(w.yes, ren::g_words->enter, key(w.no, ren::g_words->esc, r) - sp);
}
static void open_box(const Snap& s) {
    int none; g_boxCount = (int)missing(s.set, &none).size(); if (!g_boxCount) { g_ask = 0; return; }
    ren::language(); ren::page_name(); ren::pad::begin(); g_key = 0; g_opened = KEEP_NOW(); g_boxFill = g_fills;
    shield::hold(300); shield::up(g_game); say("backup: asking about backup %d (%d outfits)", s.seq, g_boxCount); InterlockedExchange(&g_box, 1);
}
static void box() {
    const Snap* s = by_seq(g_ask); if (!s || g_boxFill != g_fills) { g_ask = 0; InterlockedExchange(&g_box, 0); return; }
    unsigned now; if (ren::pad::read(&now)) {
        if (ren::pad::g_was == 0xFFFFFFFF) { if (!now) ren::pad::g_was = 0; }
        else { const unsigned b = now & ~ren::pad::g_was; ren::pad::g_was = now; if (b) ren::pad::g_on = true; if (KEEP_NOW() - g_opened > 700) { if (b & ren::pad::A) g_key = 1; else if (b & ren::pad::B) g_key = 2; } }
    }
    if (!g_key) { draw_box(*s); return; }
    const bool yes = g_key == 1; const int seq = g_ask; g_ask = 0; InterlockedExchange(&g_box, 0); say("backup: the player said %s", yes ? "yes" : "not now");
    if (yes) begin_restore(seq); else { refuse(seq); not_now(); }
}

// ---- every frame, on the script's thread ----
static void tick() {
    if (!g_loaded || !g_use) return;
    if (g_box) { box(); return; }
    if (g_busy) { go_on(); return; }
    if (const LONG n = InterlockedExchange(&g_want, 0)) { wish(n); return; }
    static int saved = 0; static ULONGLONG asked = 0; static std::string what;  // back up now: 1 it was there already, 2 a new one. Said once the files are written
    if (saved && !g_open) { if (saved == 1) tell("Already backed up", "Already backed up: %s.", what.c_str()); else tell("Backed up", "Backed up: %s.", what.c_str()); saved = 0; }
    else if (saved && KEEP_NOW() - asked > 3000) { saved = 0; tell("Not written (see log)", "The backup can't be written, see MoreOutfits.log. The mod keeps trying."); }
    static ULONGLONG next = 0, since = 0, calm = 0; static u64 last = 0, done = 0; static LONG fill = 0;
    const ULONGLONG now = KEEP_NOW(); const bool ask = InterlockedExchange(&g_save, 0) != 0; if (now < next && !ask) return;
    next = now + 1000; if (!store_there()) { if (ask) tell("Load your save first", "Load your save first."); return; }
    const u64 h = stamp(); const LONG f = g_fills;
    if (h != last || f != fill) { if (f != fill) { g_fresh = true; g_wait = false; g_story = 0; g_ask = 0; done = 0; } last = h; fill = f; since = now; }
    if (ask || (h != done && now - since >= CALM)) {
        Set s = read(); names(&s); g_now = both(s); done = h; if (ask && s.empty()) { tell("No saved outfits yet", "There are no saved outfits yet."); return; }
        const int had = g_snaps.empty() ? 0 : g_snaps.back().seq; if (!s.empty()) judge(s);
        if (ask) {
            if (g_ask && ren::g_can) { tell("Outfits are missing", "Some outfits are missing. The question about them comes first."); return; }
            if (g_wait) { not_now(); judge(s); }
            saved = g_snaps.empty() || g_snaps.back().seq == had ? 1 : 2; asked = now; what = both(s); InterlockedExchange(&g_again, 1); return;
        }
    }
    if (const Snap* s = nth(g_pick)) { int none; g_missing = (int)missing(s->set, &none).size(); } else g_missing = 0;
    if (!g_ask) { calm = 0; return; }
    if (!ren::g_can) { static bool told = false; if (!told) { told = true; say("backup: this ViceHook can't show the question. The menu page can still put them back"); } not_now(); return; }
    if (!ren::g_ready || ren::g_state != ren::CLOSED || !playing()) { calm = 0; return; }
    if (!calm) calm = now; else if (now - calm >= 4000) if (const Snap* s = by_seq(g_ask)) open_box(*s);
}

// ---- the worker thread: files only ----
static bool slurp(const std::wstring& p, std::string* o) {
    HANDLE f = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0); if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER n; DWORD got = 0; bool ok = GetFileSizeEx(f, &n) && n.QuadPart < 0x400000; if (ok) { o->resize((size_t)n.QuadPart); ok = !n.QuadPart || (ReadFile(f, &(*o)[0], (DWORD)n.QuadPart, &got, 0) && got == n.QuadPart); }
    CloseHandle(f); return ok;
}
static bool spill(const std::wstring& p, const std::string& t, bool append) {
    HANDLE f = CreateFileW(p.c_str(), append ? FILE_APPEND_DATA : GENERIC_WRITE, 0, 0, append ? OPEN_ALWAYS : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0); if (f == INVALID_HANDLE_VALUE) return false;
    DWORD got = 0; const bool ok = WriteFile(f, t.data(), (DWORD)t.size(), &got, 0) && got == t.size() && FlushFileBuffers(f); return (CloseHandle(f) != 0) && ok;
}
static void make_folder() { for (size_t i = g_dir.find(L'\\', 3); i != std::wstring::npos; i = g_dir.find(L'\\', i + 1)) CreateDirectoryW(g_dir.substr(0, i).c_str(), 0); }
static void folder() {  // backup_folder= in the .ini, or %LOCALAPPDATA%\MoreOutfits\backups: not with the plugin, so that removing the mod leaves them
    wchar_t v[1024] = L"", x[1024] = L""; if (!files::g_dir.empty()) GetPrivateProfileStringW(L"MoreOutfits", L"backup_folder", L"", v, 1024, files::path(L"MoreOutfits.ini").c_str());
    if (!v[0]) wcscpy_s(v, L"%LOCALAPPDATA%\\MoreOutfits\\backups");
    const DWORD n = ExpandEnvironmentStringsW(v, x, 1024); if (!n || n > 1024 || wcschr(x, L'%')) { g_dir.clear(); return; }
    g_dir = x; if (g_dir.back() != L'\\') g_dir += L'\\';
    make_folder();
}
static void load_all() {
    g_snaps.clear(); g_refused.clear(); int bad = 0; WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((g_dir + L"outfits-*.txt").c_str(), &d);
    if (h != INVALID_HANDLE_VALUE) { do { Snap s; std::string t; s.file = d.cFileName; if (swscanf_s(d.cFileName, L"outfits-%d", &s.seq) == 1 && slurp(g_dir + d.cFileName, &t) && parse(t, &s)) g_snaps.push_back(s); else bad++; } while (FindNextFileW(h, &d)); FindClose(h); }
    std::sort(g_snaps.begin(), g_snaps.end(), [](const Snap& a, const Snap& b) { return a.seq < b.seq; });
    std::string t; if (slurp(g_dir + L"not-now.txt", &t)) for (const char* p = t.c_str(); *p;) { char* e; const long v = strtol(p, &e, 10); if (e == p) { p++; continue; } g_refused.push_back((int)v); p = e; }
    say("backup: %d backups read%s", (int)g_snaps.size(), bad ? ", some files were not usable" : "");
}
static bool write(const Job& j) {
    if (j.append) return spill(g_dir + j.file, j.body, true);
    const std::wstring part = g_dir + L"writing.tmp";  // written under another name first: never a half file
    if (!spill(part, j.body, false) || !MoveFileExW(part.c_str(), (g_dir + j.file).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return false;
    for (auto& g : j.drop) DeleteFileW((g_dir + g).c_str()); return true;
}
static void work() {
    static bool begun = false;
    if (!begun) {
        begun = true; InterlockedExchange(&g_dead, 1); if (!g_on) { say("backup: off (backup=0)"); return; }
        if (!usable()) { say("backup: no backups"); return; }
        folder(); if (g_dir.empty()) { say("backup: no folder for the backups"); return; }
        load_all(); g_use = true; InterlockedExchange(&g_loaded, 1); InterlockedExchange(&g_dead, 0);
    }
    static std::vector<Job> left; static ULONGLONG next = 0;  // what could not be written is tried again: twice a minute, with the next backup, and when the player presses Back Up Now
    std::vector<Job> jobs; AcquireSRWLockExclusive(&g_jobLock); jobs.swap(g_jobs); ReleaseSRWLockExclusive(&g_jobLock);
    for (Job& j : jobs) {
        for (size_t i = 0; i < left.size();) if (!left[i].append && std::count(j.drop.begin(), j.drop.end(), left[i].file)) { const std::vector<std::wstring> old = left[i].drop; j.drop.insert(j.drop.end(), old.begin(), old.end()); left.erase(left.begin() + i); InterlockedDecrement(&g_open); } else i++;  // no longer wanted
        left.push_back(j);
    }
    const bool again = InterlockedExchange(&g_again, 0) != 0; if (left.empty() || (jobs.empty() && !again && KEEP_NOW() < next)) return;
    next = KEEP_NOW() + 30000; make_folder();
    for (size_t i = 0; i < left.size();) {
        if (write(left[i])) { if (left[i].told) say("backup: %s is written now", ren::utf8(left[i].file).c_str()); left.erase(left.begin() + i); InterlockedDecrement(&g_open); continue; }
        if (!left[i].told) { left[i].told = true; say("backup: could not write %s (error %lu), trying again", ren::utf8(left[i].file).c_str(), GetLastError()); } i++;
    }
    InterlockedExchange(&g_bad, !left.empty());
}
static std::string status() { return !g_on || g_dead ? "Off (see the log)" : g_bad ? "Not written (see log)" : !g_loaded ? "Not ready" : g_said; }
static std::string about(int n, int what) {  // 0: when it was made; 1: what is in it; 2: is it of this story?
    const Snap* s = g_loaded ? nth(n) : 0; if (!s) return what ? "-" : !g_loaded || g_snaps.empty() ? "None yet" : "There is none";
    return what == 2 ? s->story == g_story ? "Yes" : "No" : what ? both(s->set) : s->when;
}
}  // namespace keep
