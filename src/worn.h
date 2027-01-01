// Deleting an outfit while it is worn. For its own ten slots the game first says that "Current Outfit" is worn (it keeps what the character
// wears there too) and then puts a new, empty outfit into the slot. For ours it only does the second, and goes on saying that the slot is
// worn: nothing goes with an empty outfit, so the wardrobe refused every piece of clothing and couldn't save, until a saved outfit was put
// on (0.4.0 and older). An open wardrobe looks at the very moment of the delete: a frame later is too late, its pages stay locked. So we
// go in between: the native that does it, PERSCHAR::_SET_HANDLE_OF_PERSCHAR_OUTFIT, does it with one call, and that call comes to us first.
// Included after backup.h.
#pragma once
namespace worn {
static const u32 CURRENT = 0x9D26590D; static const u64 SET_ACTIVE = 0xD6F4C201E1AFE58EULL;  // PERSCHAR::_SET_ACTIVE_PERSCHAR_OUTFIT_HASH(character, slot, which)
static const u64 R_CALL_SET = 0x3E907AA; static const keep::Fn SET = {0x3E96300, 0x599E183E84730221ULL}, WEAR = {0x2771980, 0x1EF64B01BFDCE681ULL};
static u8 (*g_set)(u32 who, u32 outfit, u32 slot) = 0; static void (*g_wear)(u32 who, u32 slot, u8 which, u8 how) = 0;  // how: 6, as the native does
static volatile LONG g_who = 0, g_slot = 0;
static u32 slot_of(u32 who, int which) {  // the worn outfit; which: 0 what is worn now, 1 what the game goes back to
    u8* e = *(u8**)(g_game + R_STORE); const u16 c = *(u16*)(g_game + R_STORE + 8); if (!e || c > 16) return 0;
    for (int i = 0; i < c; i++, e += 0x948) if (*(u32*)e == who) return *(u32*)(e + 0x20 + 4 * which);
    return 0;
}
static bool nothing_in(u32 outfit) { if ((outfit & 0xFFFF) == 0xFFFF) return true; const keep::Look* l = keep::fn<const keep::Look* (*)(u32)>(keep::LOOK)(outfit); return !l || !l->count; }
static u8 my_set(u32 who, u32 outfit, u32 slot) {  // the game holds the lock of all outfits here, as it does when a script sets the worn one
    __try {
        if (keep::is_ours(slot) && (slot_of(who, 0) == slot || slot_of(who, 1) == slot) && nothing_in(outfit)) for (int k = 1; k >= 0; k--) if (slot_of(who, k) == slot) { g_wear(who, CURRENT, (u8)k, 6); g_who = (LONG)who; g_slot = (LONG)slot; }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return g_set(who, outfit, slot);
}
static bool hook() {  // once, after hook_engine()
    __try {
        u8* s = g_page + 240; const u8 j[6] = {0xFF, 0x25, 0, 0, 0, 0}; void* f = (void*)my_set;
        if (!g_page || !is_call(R_CALL_SET, SET.at) || !(keep::as_expected(g_game + SET.at, SET) || jump_at(g_game + SET.at)) || !(keep::as_expected(g_game + keep::F[keep::LOOK].at, keep::F[keep::LOOK]) || jump_at(g_game + keep::F[keep::LOOK].at)) || !(keep::as_expected(g_game + WEAR.at, WEAR) || jump_at(g_game + WEAR.at))) {
            say("worn: engine code not as expected (other game version, or another mod): after deleting a worn outfit from %d up, put on a saved one", 11); return false; }
        *(void**)&g_set = g_game + SET.at; *(void**)&g_wear = g_game + WEAR.at;
        memcpy(s, j, 6); memcpy(s + 6, &f, 8); FlushInstructionCache(GetCurrentProcess(), s, 14); return redirect(g_game + R_CALL_SET, s);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static bool empty(u32 who, u32 slot) { if (!keep::is_ours(slot)) return false; const ren::Case* c = ren::one(who, slot); return !c || !c->name; }  // the game's own ten are its own business
static bool allocator_matches() {
    const u8 scan[] = {0x48,0x8d,0x15,0xaa,0xa7,0xdc,0x05,0x31,0xc9,0x80,0x7a,0xfc,0,0x75,5,0x80,0x3a,0,0x74,0x27,0x48,0xff,0xc1,0x48,0x83,0xea,0x80,0x48,0x39,0xc8,0x75,0xe9};
    const u8 count[] = {0x8b,0x05,0x68,0xa7,0xdc,0x05};
    u8 b[sizeof scan];
    return peek(g_game + 0x1AD8D66, b, sizeof count) && !memcmp(b,count,sizeof count)
        && peek(g_game + 0x1AD8DA5,b,sizeof scan) && !memcmp(b,scan,sizeof scan);
}
// The engine accepts 0xFFFF for a slot without an allocated outfit. Retain the
// slot and let the game allocate its next outfit when the player fills it.
static constexpr u32 COUNT = 0x78A34D4, RECORDS = 192;
static int release_empty(LONG fill) {
    keep::Held lock;
    if (fill != g_fills || *(u32*)(g_game + COUNT) != RECORDS) return -1;
    u8* base = *(u8**)(g_game + R_STORE);
    int count = *(u16*)(g_game + R_STORE + 8);
    if (!base || count < 2 || count > 16) return -1;

    // Count references even outside the two protagonists and across generations.
    int refs[RECORDS] = {};
    for (int i = 0; i < count; ++i) {
        auto e = base + i * 0x948;
        auto rows = *(ren::Case**)(e + 16);
        int n = *(u16*)(e + 24);
        if (n > 256 || (n && !rows)) return -1;
        for (int j = 0; j < n; ++j) {
            u32 index = rows[j].outfit & 0xFFFF;
            if (index < RECORDS) ++refs[index];
        }
    }
    int freed = 0;
    for (u32 who : keep::WHO) {
        int n = 0;
        auto rows = ren::cases(who, &n);
        if (!rows || n != g_total + 21) continue;
        const u32 active = slot_of(who, 0), fallback = slot_of(who, 1);
        for (int j = 0; j < n; ++j) {
            auto& row = rows[j];
            const u32 h = row.outfit, index = h & 0xFFFF;
            if (index >= RECORDS || refs[index] != 1 || row.name || row.number ||
                row.slot == active || row.slot == fallback ||
                !std::binary_search(g_new, g_new + g_extra, row.slot)) continue;
            auto look = keep::fn<const keep::Look* (*)(u32)>(keep::LOOK)(h);
            if (!look || look->count || !keep::fn<u8 (*)(u32)>(keep::SOUND)(h)) continue;
            row.outfit = 0xFFFF;
            keep::fn<void (*)(u32)>(keep::FREE)(h);
            ++freed;
        }
    }
    return freed;
}

static void after_load() {
    static LONG pending = -1, finished = -1;
    static ULONGLONG start = 0;
    const LONG fill = g_fills;
    if (!g_releaseEmpty || !g_extra || !keep::g_loaded || !keep::g_use || finished == fill) return;
    if (pending != fill) { pending = fill; start = 0; }
    if (keep::g_busy || keep::box_open() || ren::g_state != ren::CLOSED || !keep::playing()) {
        start = 0;
        return;
    }
    const ULONGLONG now = KEEP_NOW();
    if (!start) start = now;
    if (now - start < 8000) return;
    finished = fill;
    if (!allocator_matches()) { say("wardrobe: unknown allocator, kept empty records"); return; }
    int freed = release_empty(fill);
    if (freed < 0) say("wardrobe: unexpected table or reload, kept empty records");
    else say("wardrobe: released %d empty outfit records", freed);
}

static void tick() {  // game thread: puts saves right that were made after such a delete with 0.4.0 or older
    if (const u32 s = (u32)InterlockedExchange(&g_slot, 0)) say("worn: %s deleted the outfit that was worn (%08X): Current Outfit is worn now", (u32)g_who == keep::WHO[1] ? "Lucia" : "Jason", s);
    static ULONGLONG next = 0; static u32 was[2][2]; const ULONGLONG now = KEEP_NOW(); if (now < next) return; next = now + 500;
    if (!keep::store_there() || !ren::V.nativeInit || !ren::V.nativePush64 || !ren::V.nativeCall) return;
    after_load();
    for (int w = 0; w < 2; w++) for (int k = 1; k >= 0; k--) {
        const u32 who = keep::WHO[w], s = slot_of(who, k); if (!empty(who, s)) { was[w][k] = 0; continue; }
        if (was[w][k] != s) { was[w][k] = s; continue; }  // twice in a row: not in the middle of loading
        if (!keep::playing()) continue;
        was[w][k] = 0; ren::V.nativeInit(SET_ACTIVE); ren::V.nativePush64(who); ren::V.nativePush64(CURRENT); ren::V.nativePush64(k); ren::V.nativeCall();
        say("worn: %s wore %08X, which is empty: %s", w ? "Lucia" : "Jason", s, slot_of(who, k) == CURRENT ? "set to Current Outfit" : "COULD NOT BE CHANGED");
    }
}
}  // namespace worn
