// The game's own names in the RENAME window: Tab, or View on a controller, shows them; Enter or A takes one, as the game's list would.
// The game's script has 27: 25 for both, one for Jason and one for Lucia. The texts come from the game, so in its language.
// Included in the middle of rename.h.
#pragma once
namespace pre {
struct Preset { u32 name; int who; };  // who: 0 both, 1 Jason, 2 Lucia
static const Preset ALL[27] = {
    {0xCBE62F7C, 0}, {0xA1C4C511, 0}, {0xCB8E18A3, 0}, {0x85510C2A, 0}, {0x911F23C6, 0}, {0x6AFF5787, 0}, {0x74B06AE9, 0}, {0x47FA117D, 0}, {0x5A23B5D0, 0},
    {0x4BFA1979, 0}, {0x49559BD0, 0}, {0x7F91884B, 0}, {0x91E62CF4, 0}, {0xDC0CC140, 0}, {0xEE5A65DB, 0}, {0xC88B1A3D, 0}, {0xDACDBEC2, 0}, {0xC8A61A6F, 0},
    {0xDA74BE0C, 0}, {0x254153A8, 0}, {0x3F0A8196, 0}, {0x8A69187E, 0}, {0xBC77FC9B, 0}, {0xA6DAD161, 0}, {0xD8F4B594, 0}, {0xFDEFFEF1, 1}, {0x59D2B6B9, 2}};
static const int COLS = 3;
struct Cell { u32 name; std::string text; };
bool g_on = false; static std::vector<Cell> g_list; static int g_at = 0; static std::string g_words_of[27];
// Read when the box opens, on the script's thread: from the keyboard's, a first question about a text gets no answer.
static void read() { for (int i = 0; i < 27; i++) { char b[128]; g_words_of[i] = V.textLabelGet(ALL[i].name, b, sizeof b) > 0 ? b : ""; } }

// As the game writes it: "Outfit 1", "Outfit 2"; the others "Denim", "Denim 2".
static std::string shown(u32 name, const std::string& t, u32 number) { return name == GENERIC || number ? t + " " + std::to_string(number + 1) : t; }
static void open() {
    g_list.clear(); g_at = 0; const int me = g_who == 0x072B3FF4 ? 1 : g_who == 0xD058819F ? 2 : 0;
    for (int i = 0; i < 27; i++) {
        const Preset& p = ALL[i]; const std::string& b = g_words_of[i];
        if ((p.who && p.who != me) || b.empty()) continue;  // the other's, or a name this game does not have
        if (p.name == g_was) g_at = (int)g_list.size();
        g_list.push_back({p.name, shown(p.name, b, free_number(g_who, g_slot, p.name))});
    }
    g_on = !g_list.empty(); if (!g_on) say("rename: the game's names are not readable, no list");
}
static void move(int dx, int dy) {
    const int n = (int)g_list.size(); if (!n) return;
    if (dx) { const int row = g_at / COLS * COLS, wide = std::min(COLS, n - row); g_at = row + (g_at - row + dx + wide) % wide; }
    if (dy) { const int c = g_at % COLS, rows = (n - c + COLS - 1) / COLS; g_at = (g_at / COLS + dy + rows) % rows * COLS + c; }
}
static void pick() { if (g_at < (int)g_list.size()) { g_new = g_list[g_at].name; g_done = 3; } }
static void press(int dx, int dy, bool take, bool back) { if (back) g_on = false; else if (take) pick(); else move(dx, dy); }
static void draw(float x, float y, float W, bool pad) {
    const float gap = px(4), cw = (W - gap * (COLS - 1)) / COLS, ch = px(38);
    for (int i = 0; i < (int)g_list.size(); i++) {
        const float cx = floorf(x + i % COLS * (cw + gap) + 0.5f), cy = y + i / COLS * (ch + gap), w = floorf(x + (i % COLS + 1) * (cw + gap) - gap + 0.5f) - cx; const bool on = i == g_at;
        rect(cx, cy, w, ch, on ? 0xFFFFFFFF : 0xFFFFFF14);
        float cap = 14; const float tw = wide_of(g_plain, g_list[i].text, cap), room = w - px(24); if (tw > room) cap *= room / tw;
        text(g_plain, g_list[i].text, cx + px(12), cy + ch / 2 + cap / 2 * g_k, cap, on ? 0x17151DFF : 0xFFFFFFFF);
    }
    float r = g_w - px(40); const float sp = px(28);
    if (pad) { r = button(g_words->back, "B", r) - sp; button(g_words->save, "A", r); }
    else { r = key(g_words->back, g_words->esc, r) - sp; key(g_words->save, g_words->enter, r); }
}
}
