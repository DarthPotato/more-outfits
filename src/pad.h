// Typing a name with a controller: a small keyboard under the text. D-pad or left stick: move; A: type; X: delete; Y: space;
// LB / RB: small letters, accents, capitals; View: the game's own names (preset.h); Menu: save; B: back. Shown when RENAME was pressed on a pad, or once a pad button is pressed; gone with the first key.
// The buttons are the ones the game reads itself (GameInput, input_shield.h), so a pad that works in the game works here.
// Included in the middle of rename.h.
#pragma once
namespace pad {
enum { MENU = 1, VIEW = 2, A = 4, B = 8, X = 0x10, Y = 0x20, UP = 0x40, DOWN = 0x80, LEFT = 0x100, RIGHT = 0x200, LB = 0x400, RB = 0x800 };
static const int COLS = 10, ROWS = 4, PAGES = 4;
static const std::wstring KEYS[PAGES] = {
    L"ABCDEFGHIJKLMNOPQRSTUVWXYZ&'-.0123456789",
    L"abcdefghijklmnopqrstuvwxyz&'-.0123456789",
    L"\u00E0\u00E1\u00E2\u00E3\u00E4\u00E5\u00E6\u00E7\u00E8\u00E9\u00EA\u00EB\u00EC\u00ED\u00EE\u00EF\u00F1\u00F2\u00F3\u00F4\u00F5\u00F6\u00F9\u00FA\u00FB\u00FC\u00FD\u0153\u00DF\u00F8!?,:;#+*()",
    L"\u00C0\u00C1\u00C2\u00C3\u00C4\u00C5\u00C6\u00C7\u00C8\u00C9\u00CA\u00CB\u00CC\u00CD\u00CE\u00CF\u00D1\u00D2\u00D3\u00D4\u00D5\u00D6\u00D9\u00DA\u00DB\u00DC\u00DD\u0152\u00DF\u00D8!?,:;#+*()"};
bool g_on = false; static int g_sheet = 0, g_at = 0; static unsigned g_was = 0, g_initial = 0; static LONG g_seen = 0; static ULONGLONG g_again = 0;

static void begin() {  // what is held now (the RENAME button itself) only counts once it has been let go
    g_was = 0xFFFFFFFF; g_initial = 0; g_seen = shield::g_padReads; InterlockedExchange(&shield::g_padHeld, 0); g_at = 0; g_sheet = g_text.empty() ? 0 : 1; g_on = g_padLast;
}
static void opened_by_pad() { if (g_was == 0xFFFFFFFF) g_on = true; }  // the RENAME button itself, told late
static bool read(unsigned* now) {  // false: the game has not read the pad since
    LONG n = shield::g_padReads; if (n == g_seen) return false;
    g_seen = n; *now = (unsigned)InterlockedExchange(&shield::g_padHeld, 0); return true;
}
static bool held() {  // box closed: is a button that closes it still down?
    unsigned now; if (read(&now)) g_was = g_was == 0xFFFFFFFF && now ? g_was : now;
    return g_was != 0xFFFFFFFF && (g_was & (MENU | A | B));
}
static void press(unsigned b) {
    if (pre::g_on) { pre::press(b & RIGHT ? 1 : b & LEFT ? -1 : 0, b & DOWN ? 1 : b & UP ? -1 : 0, (b & A) != 0, (b & (B | VIEW)) != 0); return; }
    if (b & VIEW) { g_dead = 0; pre::open(); return; }
    if (b & (UP | DOWN | LEFT | RIGHT)) {
        int c = g_at % COLS, r = g_at / COLS;
        if (b & LEFT) c = (c + COLS - 1) % COLS; else if (b & RIGHT) c = (c + 1) % COLS;
        if (b & UP) r = (r + ROWS - 1) % ROWS; else if (b & DOWN) r = (r + 1) % ROWS;
        g_at = r * COLS + c;
    }
    if (b & RB) g_sheet = (g_sheet + 1) % PAGES; else if (b & LB) g_sheet = (g_sheet + PAGES - 1) % PAGES;
    if (b & A) { insert(KEYS[g_sheet][g_at]); if (g_sheet == 0 && g_text.size() == 1) g_sheet = 1; }  // a capital first, then small letters
    if (b & Y) insert(L' ');
    if (b & X) { if (g_all) { g_text.clear(); g_caret = 0; g_all = false; } else if (g_caret) g_text.erase(--g_caret, 1); }
    if (b & MENU) g_done = 1; else if (b & B) g_done = 2;
}
static void tick() {
    unsigned now; if (!read(&now)) return;
    const ULONGLONG t = GetTickCount64(); const unsigned repeat = UP | DOWN | LEFT | RIGHT | X;
    // Ignore each control held at entry until its own release. A deflected
    // stick or another held button must not suppress typing or confirmation.
    now &= 0xFFF;
    if (g_was == 0xFFFFFFFF) { g_initial = now; g_was = 0; return; }
    g_initial &= now;
    now &= ~g_initial;
    unsigned b = now & ~g_was; g_was = now;
    if (b) g_again = t + 400; else if ((now & repeat) && t >= g_again) { b = now & repeat; g_again = t + 90; }
    if (!b || g_done) return;
    if (!g_on) { g_on = true; if (!(b & (MENU | B | VIEW)) && !pre::g_on) return; }  // the first press only shows the keyboard
    press(b);
}
static void draw(float x, float y, float W) {
    const float gap = px(4), cw = (W - gap * (COLS - 1)) / COLS, ch = px(54), cap = 18;
    for (int i = 0; i < COLS * ROWS; i++) {
        const float cx = floorf(x + i % COLS * (cw + gap) + 0.5f), cy = y + i / COLS * (ch + gap), w = floorf(x + (i % COLS + 1) * (cw + gap) - gap + 0.5f) - cx; const bool on = i == g_at; const std::string s = utf8(std::wstring(1, KEYS[g_sheet][i]));
        rect(cx, cy, w, ch, on ? 0xFFFFFFFF : 0xFFFFFF14);
        text(g_plain, s, cx + (w - wide_of(g_plain, s, cap)) / 2, cy + ch / 2 + cap / 2 * g_k, cap, on ? 0x17151DFF : 0xFFFFFFFF);
    }
    float r = g_w - px(40); const float sp = px(28);
    r = button(g_words->back, "B", r) - sp; r = button(g_words->save, "MENU", r) - sp; r = button("Aa", "RB", r) - sp;
    r = button(g_words->space, "Y", r) - sp; r = button(g_words->del, "X", r) - sp; r = button(g_words->type, "A", r) - sp; button(g_words->names, "VIEW", r);
}
}
