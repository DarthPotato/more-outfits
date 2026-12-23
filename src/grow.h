// More than 31 outfits. The scripts find the saved outfits by going through an enum, the outfit slot type: 31 values, the 10
// saved outfits and 21 others, which the changed scripts read as our first 21 slots. For more, the enum itself gets our slots
// from the 22nd on. It is in the script "native" (positions in the file = positions in memory):
//   type + 40: pointer to a link, type + 48: number of values. The link is the distance from the pool to the values, 32 bits.
// The longer list goes where the pool holds the same array twice: whoever uses this copy is sent to the other one first.
// Pointer and number are then changed in one go, so a script never sees one without the other.
#pragma once
#include <intrin.h>
namespace grow {
static const u32 POOL = 0x180, TYPE = 0x1D8A78, LINK = 0x83310, VALUES = 0x83294, COUNT = 31;
static const u32 ROOM = 0x47998, ROOM_END = 0x47AEC, TWIN = 0x5400;  // [ROOM_END] is the link to the copy
static_assert(4 + 4 * (COUNT + MOST - OLD) <= ROOM_END - ROOM, "room");

static std::vector<u32> values(int ours) {  // the game's 31 and ours from OLD up to `ours`, sorted as signed numbers like the game's
    std::vector<u32> v(TEN, TEN + 10); v.insert(v.end(), OTHER, OTHER + OLD); for (int i = OLD; i < ours; i++) v.push_back(g_new[i]);
    std::sort(v.begin(), v.end(), [](u32 a, u32 b) { return (int)a < (int)b; }); return v;
}
static bool same(const u8* p, const void* want, u32 n) { u8 b[400]; return n <= sizeof b && peek(p, b, n) && !memcmp(b, want, n); }
// 0 = neither; 1 = original; 2 = ours
static int state(const u8* base) {
    u64 p; u32 n, link;
    if (!peek(base + TYPE + 40, &p, 8) || !peek(base + TYPE + 48, &n, 4)) return 0;
    if (p == (u64)base + LINK && n == COUNT) return peek(base + LINK, &link, 4) && link == VALUES - POOL && same(base + VALUES, values(0).data(), 4 * COUNT) ? 1 : 0;
    std::vector<u32> v = values(g_extra);
    return p == (u64)base + ROOM && n == v.size() && peek(base + ROOM, &link, 4) && link == ROOM + 4 - POOL && same(base + ROOM + 4, v.data(), 4 * n) ? 2 : 0;
}
static bool write(u8* base, const u32* v, u32 n) {
    __try {
        *(volatile u32*)(base + ROOM_END) = TWIN - POOL; Sleep(100);
        *(volatile u32*)(base + ROOM) = ROOM + 4 - POOL; memcpy(base + ROOM + 4, v, 4 * n); MemoryBarrier();
        volatile LONG64* d = (volatile LONG64*)(base + TYPE + 40); LONG64 was[2] = {d[0], d[1]};
        LONG64 now0 = (LONG64)(base + ROOM), now1 = (was[1] & ~0xFFFFFFFFLL) | n;
        if ((u32)was[1] != COUNT || !_InterlockedCompareExchange128(d, now1, now0, was)) { say("slot type: changed by someone else just now: 31 outfits at most"); return false; }
    } __except (EXCEPTION_EXECUTE_HANDLER) { say("slot type: could not write: 31 outfits at most"); return false; }
    bool ok = state(base) == 2;
    say("slot type: %u -> %u values: %s", COUNT, n, ok ? "checked OK" : "UNEXPECTED, read back differs");
    return ok;
}
static bool up(u8* base) {  // worker thread, once "native" has been in memory for a while
    int st = state(base);
    if (st == 2) return true;
    u32 link; u8 a[ROOM_END - ROOM];
    if (st != 1 || !peek(base + ROOM, a, sizeof a) || !same(base + TWIN, a, sizeof a) || !peek(base + ROOM_END, &link, 4) || link != ROOM - POOL || ((u64)(base + TYPE + 40) & 15)) {
        say("slot type: not as expected (other game version, or another mod): 31 outfits at most"); return false; }
    return write(base, values(g_extra).data(), (u32)g_extra + 10);
}
}
