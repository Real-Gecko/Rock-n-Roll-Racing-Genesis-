// The title screen: the logo flies in, then the menus (new game or
// password, one or two players, difficulty). A timeout goes back to the
// attract loop.
#include "game.hpp"

#include "../display.hpp"
#include "../host.hpp"

#include <cstring>

namespace game {

// The logo's 17 sprites (entries 1-17) at their places, d2 lines down.
static void TitlePos(int16_t d2) { // 0x87DA
    for (int i = 0; i < 17; i++) {
        uint32_t e = GA(0x42BA) + i * 8;
        md::wr16(e + 6, md::rd16(0x8898 + i * 2));
        md::wr16(e, uint16_t(md::rd16(0x88BA + i * 2) + d2));
    }
}

static void WaitSpriteDma() {
    RequestSpriteDma();
    while (G8(0x3915)) host::frame();
}

// The fall: position d2 (with the fraction d3), speed d4 (fraction d5),
// accelerating by 1/4 per frame (the original's addx chain).
struct Fall {
    int16_t d2;
    uint8_t d3 = 0;
    int16_t d4;
    uint8_t d5 = 0;
    void Step() { // 0x85A0
        unsigned s = d3 + d5;
        d3 = uint8_t(s);
        d2 = int16_t(d2 + d4 + (s >> 8));
        s = d5 + 0x40u;
        d5 = uint8_t(s);
        d4 = int16_t(d4 + (s >> 8));
    }
};

static void TitleFlyIn() { // 0x8536
    Fall f{0x1C, 0, 4, 0};
    do { // 0x854E
        f.Step();
        TitlePos(f.d2);
        WaitSpriteDma();
    } while (f.d2 < 0xFE);
    PlaySfx(0xB);
    f.d4 = -8;
    do { // 0x8570: the bounce
        f.Step();
        TitlePos(f.d2);
        WaitSpriteDma();
    } while (f.d4 < 0);
    f.d2 = int16_t(f.d2 - 4);
    TitlePos(f.d2);
    WaitSpriteDma();
    PlaySfx(7);
}

// Waits n * 64 frames; true (carry) when a button ends it (not on power-on).
static bool WaitButton(int n) { // 0x85AE
    G8(0x394E) = 0;
    for (int t = n << 6; --t != 0;) {
        if (!G8(0x3939) && G8(0x394E)) {
            PlaySfx2();
            return true;
        }
        host::frame();
    }
    return false;
}

static void TitleClearLogo() { // 0x85FE
    FadeOutLines(7);
    FillPlaneA1();
}

static void UploadMenuTiles() { // 0x860C
    SetDmaDesc(GA(0x77AC), uint16_t(0x1000 + G16(0x4CBA)), GA(-0x7BA8), 0x800);
    RunDma(GA(0x77AC));
}

static void HideMenuCursor() { G16(0x42B2) = 1; } // 0x8812

static void ShowMenuCursor(int kind) { // 0x881A
    uint16_t x, y;
    int i = G8(0x531F);
    if (kind == 1) {
        x = 0xA0;
        y = md::rd16(0x8872 + i * 2);
    } else {
        x = 0xB0;
        y = i == 3 ? 0x138 : md::rd16(0x8876 + i * 2); // port: 3 the SAVES item
    }
    G16(0x42B2 + 6) = x;
    G16(0x42B2) = y;
}

// Port: Esc in the second and third menus: back to the one before.
static bool menu_back = false;

// A menu of the screen's text (picked with Up/Down): false on a choice,
// true after 15 seconds without one.
static bool MenuSelect(int first, int up, int down, uint8_t link, int kind, bool esc = true) {
    G8(0x531F) = uint8_t(first);
    G8(0x42B5 + 0x88) = link;
    int t = 0x384;
    G8(0x531D) = 0;
    G8(0x394E) = 0;
    for (;;) {
        MenuUp(up);
        MenuDown(down);
        int b = CursorBlink();
        if (b == 2) HideMenuCursor();
        else if (b == 1) ShowMenuCursor(kind);
        WaitSpriteDma();
        if (--t == 0) return true;
        MenuMoveSound();
        if (host::escape() && esc) {
            PlaySfx2();
            menu_back = true;
            return false;
        }
        if (G8(0x394E)) {
            PlaySfx2();
            return false;
        }
    }
}

// Port: a fourth line under the first menu, SAVES, made of its letters
// (the menu picture: sprites 28-35, 128 x 64, tiles 0x480 on; lines 24
// apart). Three 32 x 16 sprites (entries 37-39, tiles 0x680 on) linked
// after entry 35 while the first menu shows.
static void SavesItem(bool show) {
    G8(0x42B5 + 35 * 8) = show ? 37 : 0;
    if (!show) return;
    auto src = [](int x, int y) {
        int t = 0x480 + ((y >> 5) * 4 + (x >> 5)) * 0x10 + ((x & 31) >> 3) * 4 + ((y & 31) >> 3);
        uint8_t b = display::vram[t * 32 + (y & 7) * 4 + ((x & 7) >> 1)];
        return x & 1 ? b & 15 : b >> 4;
    };
    // Columns x..x+w of a line; the first column from row top (above it,
    // the letter before's shadow: the S's lower curve reaches under V).
    struct Letter {
        int x, w, line, top;
    };
    static const Letter word[5] = {{21, 13, 2, 3}, {14, 15, 1, 0}, {0, 22, 2, 0}, {17, 13, 0, 0}, {21, 13, 2, 3}}; // S A V E S
    std::memset(display::vram + 0x680 * 32, 0, 24 * 32);
    int dx = 0;
    for (const Letter& l : word) {
        for (int x = 0; x < l.w; x++, dx++)
            for (int y = 0; y < 16; y++) {
                int c = x || y >= l.top ? src(l.x + x, l.line * 24 + y) : 0;
                int t = 0x680 + (dx >> 5) * 8 + ((dx & 31) >> 3) * 2 + (y >> 3);
                uint8_t& b = display::vram[t * 32 + (y & 7) * 4 + ((dx & 7) >> 1)];
                b = dx & 1 ? uint8_t((b & 0xF0) | c) : uint8_t((b & 0x0F) | c << 4);
            }
    }
    for (int i = 0; i < 3; i++) {
        uint32_t e = GA(0x42B2) + (37 + i) * 8;
        md::wr16(e, 0x140);
        md::wr8(e + 2, 0xD);
        md::wr8(e + 3, uint8_t(i < 2 ? 38 + i : 0));
        md::wr16(e + 4, uint16_t(0x680 + i * 8));
        md::wr16(e + 6, uint16_t(0xD0 + i * 0x20));
    }
}

static bool MenuGame() { // 0x863C
    if (MenuSelect(0, 3, 4, 0x1C, 0, false)) return true; // 0x86E8 (port: 4 items)
    switch (G8(0x531F)) {
    case 0: // new game
        G8(0x39D0) = 1;
        G8(0x39D1) = 0;
        break;
    case 1: // password
        G8(0x39D0) = 0;
        G8(0x39D1) = 0;
        break;
    case 3: // port: the saved games, then the title again
        vbl_mode = 0;
        FadeOut();
        SavesScreen(true);
        attract = 0; // the title menu, not the logos
        throw BackToTitle{};
    default: // the battle season
        G8(0x39D0) = 0;
        G8(0x39D1) = 1;
        for (int off : {0x50CA, 0x50CE, 0x50D6, 0x50D2}) G16(off) = 0x303;
        for (int off : {0x5132, 0x5136, 0x513A, 0x513E, 0x5142, 0x5146, 0x514A, 0x514A, 0x514E}) G16(off) = 0x707;
        break;
    }
    return false;
}

static bool MenuPlayers() { // 0x875C
    if (MenuSelect(0, 1, 2, 0x12, 1)) return true;
    G8(0x4ECE) = uint8_t(G8(0x531F) + 1);
    return false;
}

static bool MenuDifficulty() { // 0x86C2
    if (!(G8(0x39D0) | G8(0x39D1))) return false;
    UploadMenuTiles();
    if (MenuSelect(0, 2, 3, 0x1C, 0)) return true;
    G8(0x390F) = G8(0x531F);
    return false;
}

void TitleVBlank() { // 0x8888
    ReadMenuKeys();
    RunCycles();
    if (G8(0x395C)) G8(0x395C) = 0; // 0x887C
    FlushSpriteDma();
}

void TitleScreen() { // 0x8448
    TextScreenLayout();
    CancelSpriteDma();
    ResetScreenState();
    if (attract) {
        LoadPicture(0x2E, 0x2F, 0x30);
        ResToVram(0xDD, G16(0x4CBC));
    } else {
        FillPlaneA1();
        FillPlaneB1();
    }
    RunLoadList(1);
    LoadSpriteSet(1);
    G8(0x4ECE) = 0;
    G8(0x3937) = 0;
    vbl_mode = 0xC;
    bool timeout = false;
    if (attract) {
        RequestSpriteDma();
        FlushSpriteDma();
        FadeIn();
        ClearMenuKeys();
        WaitButton(1);
        TitleFlyIn();
        G8(0x3939) = 0;
        if (!WaitButton(0xA)) timeout = true;
        else TitleClearLogo();
    } else {
        TitlePos(0x86);
        RequestSpriteDma();
        FlushSpriteDma();
        FadeIn();
    }
    // Port: the menus in turn, Esc going back one.
    for (int m = 0; !timeout && m < 3;) {
        menu_back = false;
        SavesItem(m == 0);
        timeout = m == 0 ? MenuGame() : m == 1 ? MenuPlayers() : MenuDifficulty();
        if (!menu_back) {
            m++;
            continue;
        }
        if (m == 2) ResToVram(0x32, G16(0x4CBA)); // the first menu's text again (0x86C2 replaced it)
        m--;
    }
    if (timeout) attract |= 1;
    else attract = 0;
    vbl_mode = 0;
    FadeOut();
}

} // namespace game
