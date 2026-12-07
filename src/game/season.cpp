// The season's end: the "advance a division" menu from the hub, the end of
// a division (who qualifies, the two-player choice), and the animation of
// the qualifying car flying up to the next division.
#include "game.hpp"

#include "../display.hpp"
#include "../host.hpp"

#include <rl_achievements.h>

#include <algorithm>

namespace game {

static void NextVBlank() { // the busy-waits on vbl_count changing
    uint16_t t = vbl_count;
    while (vbl_count == t) host::frame();
}

// The prompt lines (3 and 5): string n, or the division name once qualified.
static void SeasonPrompt(uint16_t n) { // 0x130A2
    if (!G8(0x531F)) {
        PrintString(0x5C, 0xD, 3);
        PrintString(0x44, 0xD, 5);
        return;
    }
    PrintString(0x9F, 0xD, 3);
    if (G8(0x3964) >= G8(0x3965)) PrintString(uint16_t(G8(0x395F) + 0x40), 0xD, 5);
    else PrintString(n, 0xD, 5);
}

// The cheat code: the points needed.
static void CheatQualify() { // 0x13118
    G8(0x3964) = G8(0x3965);
    G8(0x3962 + G8(0x3937)) = G8(0x3965);
}

// The screen: the picture, the points needed and the players' points.
static void SeasonScreen(int ended) { // 0x13130
    G16(0x3AAC) = 0;
    G16(0x3AB0) = 0;
    CancelSpriteDma();
    TextScreenLayout();
    ResetScreenState();
    G16(0x4CB4) = 0x11;
    SetupVdp();
    G16(0x393C) = G16(0x4CC0);
    LoadPicture(0xC0, 0xBE, 0xC4);
    ResToVram(0xBF, G16(0x4CBC));
    RunLoadList(6);
    LoadSpriteSet(6);
    if (!ended) PrintString(0x5C, 0xD, 3);
    PrintString(0x43, 2, 0x11);
    if (TwoPlayers()) PrintString(0x5B, 2, 0x18);
    PrintDecimal2(G8(0x3965), 6, 0x14);
    if (G8(0x3962)) {
        PrintDecimal2(G8(0x3962), 8, 0x17);
        PutChar(0x30, 0xA, 0x17);
    }
    PutChar(0x30, 0xB, 0x17);
    if (TwoPlayers()) {
        if (G8(0x3963)) {
            PrintDecimal2(G8(0x3963), 8, 0x18);
            PutChar(0x30, 0xA, 0x18);
        }
        PutChar(0x30, 0xB, 0x18);
    }
    TextFlushAll();
    RequestSpriteDma();
    FlushSpriteDma();
}

static void SeasonExit() { // 0x1326E
    SfxCommand(0xFF); // 0x129AA
    vbl_mode = 0;
    FadeOut();
    TextScreenLayout();
}

// Five seconds, or until a button.
static void WaitOrKey() { // 0x13376
    uint16_t t = uint16_t(vbl_count + 0x12C);
    for (;;) {
        if (G8(0x394E)) {
            G8(0x394E) = 0;
            return;
        }
        if (t < vbl_count) return;
        host::frame();
    }
}

static void HideArrow() { G16(0x42B8 + 0xD8) = 1; } // 0x13806

// Two players, one qualified place: the yes/no choice (0x531F the cursor)
// for player d1. True (carry set) for "no".
static bool Choose(int d1) { // 0x134C2
    uint8_t old = G8(0x3937);
    G8(0x3937) = uint8_t(d1);
    HideArrow();
    G8(0x531F) = 1;
    G8(0x395D) = uint8_t(G8(0x395D) + 1);
    PrintString(0x54, 0x11, 7);
    PrintString(0x53, 0x17, 7);
    // The original blinks by a busy-loop count (0..40000, the highlight
    // up to 10000); here as frames.
    for (int n = 0;; n = (n + 1) % 40) {
        if (G8(0x394E)) {
            G8(0x3937) = old;
            G8(0x394E) = 0;
            G8(0x395D) = uint8_t(G8(0x395D) - 1);
            G8(0x395B) = uint8_t(G8(0x395B) + 1);
            bool no = !G8(0x531F);
            G8(0x531F) = 0;
            return no;
        }
        if (n == 0) {
            if (G8(0x531F)) {
                PrintString(0x54, 0x11, 7);
                PrintString(0x55, 0x17, 7);
            } else {
                PrintString(0x55, 0x11, 7);
                PrintString(0x53, 0x17, 7);
            }
        } else if (n == 10) {
            PrintString(0x54, 0x11, 7);
            PrintString(0x53, 0x17, 7);
        }
        host::frame();
    }
}

// Which player goes on (both qualified: no choice, carry set).
static bool WhoGoes() { // 0x13408
    int d1 = 1;
    if (G8(0x3962) >= G8(0x3965)) {
        if (G8(0x3963) >= G8(0x3965)) return true;
        d1 = 0;
    }
    PrintString(0x51, 0xD, 5);
    return Choose(d1);
}

// Player 2 takes player 1's place.
static void SwapPlayers() { // 0x13440
    G8(0x3936) = uint8_t(G8(0x3936) + 1);
    G8(0x3937) = 0;
    for (int off : {0x50F8, 0x50FC, 0x5100, 0x5132, 0x5136, 0x513A, 0x513E, 0x5142, 0x5146, 0x514A, 0x514E, 0x50CA,
                    0x50CE, 0x50D6, 0x50D2, 0x38FE, 0x3900, 0x38FA, 0x38F8})
        G8(off) = G8(off + 1);
    G32(0x50DA) = G32(0x50DE);
}

// The next division (or the next half of it), the passwords.
static void NextDivision() { // 0x13392
    if (G8(0x4ECE) != 1) {
        if (G8(0x3962) < G8(0x3965)) {
            SwapPlayers();
            G8(0x4ECE) = uint8_t(G8(0x4ECE) - 1);
        } else if (G8(0x3963) < G8(0x3965)) {
            G8(0x4ECE) = uint8_t(G8(0x4ECE) - 1);
        }
    }
    G16(0x3962) = 0;
    G8(0x3964) = 0;
    G8(0x3960) = 0;
    G8(0x395F) ^= 1;
    if (G8(0x395F)) {
        G8(0x395E) = uint8_t(G8(0x395E) + 1);
        if (int8_t(G8(0x3904)) >= 0) G8(0x395E) = 6;
    }
    StoreMoney(G8(0x3937));
    SelectPlayer(G8(0x3937));
    MakePasswords();
}

static void MenuLeftRight() { // 0x135C8
    MenuRight(2);
    MenuLeft(1);
}

// --- the car going up (0x135DC) ---------------------------------------------
// The original keeps d3-d7 and a2 across the steps (0x395C).

namespace {

struct Up {
    uint16_t d3, d4, d5, d6, d7, a2;
} up;

constexpr uint32_t kSpr = GA(0x42B2); // the sprite list: y, size/link, tile, x

U16 Spr(int off) { return U16{kSpr + uint32_t(off)}; }

void Step() { G8(0x395C) = uint8_t(G8(0x395C) + 1); }

void Wheels() { // 0x13868
    uint16_t d1 = uint16_t(up.d7 - 0x114);
    Spr(6 + 0x60) = uint16_t(d1 + 0x10D);
    Spr(6 + 0x68) = uint16_t(d1 + 0x13B);
    Spr(6 + 0x70) = up.d7;
    Spr(6 + 0x80) = up.d7;
    Spr(6 + 0x78) = uint16_t(up.d7 + 0x20);
    Spr(6 + 0x88) = uint16_t(up.d7 + 0x20);
    Spr(6 + 0x90) = uint16_t(d1 + 0x10D);
    Spr(6 + 0x98) = uint16_t(d1 + 0x12D);
    Spr(6 + 0xA0) = uint16_t(d1 + 0x13B);
}

void Pair(uint16_t x, int d2) { // 0x13966
    Spr(6 + d2) = x;
    Spr(6 + d2 + 0x20) = x;
    Spr(d2) = 0x88;
    Spr(d2 + 0x20) = 0xD0;
}

void Car2() { // 0x13A68
    Spr(6 + 0xA8) = 0x123;
    Spr(0xA8) = uint16_t(up.a2 + 0x38);
    Spr(4 + 0xA8) = md::rd16(0x13AC2 + up.d3 * 2);
    int d1 = up.d3 + 1;
    if (d1 == 3) d1 = 0;
    Spr(6 + 0xB0) = 0x150;
    Spr(0xB0) = uint16_t(up.a2 + 0x38);
    Spr(4 + 0xB0) = md::rd16(0x13AC2 + d1 * 2);
    if (vbl_count & 3) return;
    if (++up.d3 == 3) up.d3 = 0;
}

void Car1() { // 0x13A32
    Spr(6 + 0x70) = 0x122;
    Spr(6 + 0x80) = 0x122;
    Spr(6 + 0x78) = 0x142;
    Spr(6 + 0x88) = 0x142;
    Spr(0x70) = up.a2;
    Spr(0x78) = up.a2;
    Spr(0x80) = uint16_t(up.a2 + 0x20);
    Spr(0x88) = uint16_t(up.a2 + 0x20);
    Car2();
}

// The screen shakes.
void Bounce() { // 0x13B30
    uint16_t v;
    if (G16(0x398E) == 0x100) {
        up.d4 = uint16_t(up.d4 + 2);
        v = 0xFF;
    } else {
        up.d4 = uint16_t(up.d4 - 2);
        v = 0x100;
    }
    G16(0x398E) = v;
    G16(0x3AAC) = uint16_t(-v);
    G16(0x3AB0) = uint16_t(-up.d4);
}

void UpStep(int s) {
    switch (s) {
    case 0: return; // 0x13626
    case 1:         // 0x13668
        for (int row = 3; row <= 7; row++) PrintString(0x44, 0xD, row);
        for (int row = 0x11; row <= 0x18; row++) PrintString(0xDE, 2, row);
        Spr(0xD8) = 1;
        NextVBlank();
        return Step();
    case 2: // 0x1376C
        PlaySfx(0x13);
        return Step();
    case 3: // 0x13984
        up.d3--;
        Spr(0) = up.d3;
        Spr(8) = uint16_t(up.d3 + 0x20);
        up.d4++;
        Spr(0x10) = up.d4;
        Spr(0x18) = uint16_t(up.d4 + 0x20);
        if (up.d3 != 0x9E) return;
        Step();
        up.d3 = up.d4 = up.d5 = 0;
        up.d6 = 0x170;
        up.d7 = 0x114;
        return;
    case 4: // 0x13770
        Spr(0) = Spr(8) = Spr(0x10) = Spr(0x18) = 1;
        SfxCommand(0x13);
        PlaySfx(0x1B);
        return Step();
    case 5: { // 0x138BC
        if (vbl_count & 1) up.d7--;
        G16(0x3AAC) = uint16_t(-up.d3);
        G16(0x3AB0) = uint16_t(-up.d4);
        up.d3 = uint16_t(up.d3 + 2);
        up.d5++;
        if (!(up.d5 & 1)) up.d4++;
        up.d4++;
        uint16_t x = uint16_t(0x98 - up.d3);
        Spr(6 + 0xB8) = x;
        Spr(6 + 0xC8) = x;
        Spr(6 + 0xC0) = uint16_t(x + 0x20);
        Spr(6 + 0xD0) = uint16_t(x + 0x20);
        Wheels();
        uint16_t d1 = uint16_t(0x100 - up.d3 + 0x10D);
        for (int d2 = 0x20; d2 <= 0x38 && d1 < 0x180; d2 += 8, d1 = uint16_t(d1 + 0x1A)) Pair(d1, d2);
        if (up.d3 == 0x100) Step();
        return;
    }
    case 6: // 0x137E6
        up.d7++;
        if (up.d7 != 0x122) return Wheels();
        up.d6 = 0x10D;
        up.d7 = up.d6;
        return Step();
    case 7: // 0x1379A
        SfxCommand(0x1B);
        PlaySfx(0x13);
        return Step();
    case 8: // 0x139C2
        if (up.d6 == 0xA8) {
            up.d6 = 0x11B;
            up.d7 = 0x149;
            up.a2 = 0xF5;
            up.d3 = 0;
            SfxCommand(0x13);
            PlaySfx(0x1F);
            return Step();
        }
        up.d6--;
        up.d7++;
        for (int i = 0; i < 4; i++) {
            Spr(6 + 0x20 + i * 8) = uint16_t(up.d6 + i * 0x1A);
            Spr(6 + 0x40 + i * 8) = uint16_t(up.d7 + i * 0x1A);
        }
        return;
    case 9: // 0x137A6
        G16(0x6924) = uint16_t(vbl_count + 0x2D);
        return Step();
    case 10: // 0x137B8
        if (vbl_count >= G16(0x6924)) Step();
        return;
    case 11: // 0x137C8
        SoundParams(0x1F, 0, 5);
        return Step();
    case 12: // 0x137EE
        Bounce();
        Car1();
        if (up.d6 == 0x102) return Step();
        up.d6--;
        up.d7++;
        Spr(6 + 0x60) = up.d6;
        Spr(6 + 0x68) = up.d7;
        return;
    case 13: // 0x137F6
        Bounce();
        if (up.a2 == 0x40) return Step();
        up.a2--;
        return Car1();
    case 14: // 0x137FE
        Bounce();
        if (up.a2 == 0x20) return Step();
        up.a2--;
        return Car2();
    case 15: // 0x137DA: the end (0xF7, negative)
        G8(0x395C) = 0xF7;
        return;
    }
    untranslated(md::rd32(0x13628 + s * 4));
}

} // namespace

static void GoUp() { // 0x135DC
    if (G8(0x395F)) return;
    up.d3 = 0xDC;
    up.d4 = 0x11C;
    G8(0x395C) = 1;
    while (!G8(0x394F)) {
        int s = int8_t(G8(0x395C));
        if (s < 0) break;
        UpStep(s);
        RequestSpriteDma();
        while (G8(0x3915)) host::frame();
    }
}

// The way on after qualifying: the flight, the next division, maybe the end.
static void Qualified() { // 0x13086
    Flight();
    TextScreenLayout();
    NextDivision();
    if (int8_t(G8(0x3904)) < 0) return;
    Ending(); // 0x14CE4
}

// "Advance" from the hub: with enough points (or the cheat) on to the
// next division.
void AdvanceLevel() { // 0x12FE0
    SeasonScreen(0);
    FadeIn();
    vbl_mode = 0x10;
    ClearMenuKeys();
    bool go = false;
    for (;;) {
        if (G16(0x3A20)) {
            CheatQualify();
            break;
        }
        if (G8(0x395B)) {
            MenuMoveSound();
            SeasonPrompt(0x42);
        }
        RequestSpriteDma();
        NextVBlank();
        if (host::escape()) G8(0x531F) = 0, G8(0x394E) = 1; // port: Esc = EXIT
        if (!G8(0x394E)) continue;
        G8(0x394E) = 0;
        G8(0x394F) = 0;
        if (!G8(0x531F)) break;
        if (G8(0x3964) < G8(0x3965)) {
            PlaySfx3();
            continue;
        }
        if (G8(0x4ECE) == 2 && !WhoGoes()) continue;
        PlaySfx2();
        GoUp();
        go = true;
        break;
    }
    if (!go) PlaySfx2();
    SeasonExit();
    if (go) Qualified();
}

// Port: RecompLauncher's achievements: every race of a planet's both
// divisions (B, then A) won.
static void Dominated() {
    static const char* const kEvents[6] = {"dominate_chem_vi", "dominate_drakonis", "dominate_bogmire",
                                           "dominate_new_mojave", "dominate_nho", "dominate_inferno"};
    int planet = G8(0x395E);
    bool all = std::max(G8(0x3962), G8(0x3963)) == md::rd8(0x17F8 + planet) * 4;
    if (G8(0x395F)) division_b_won = all ? planet : -1;
    else if (all && division_b_won == planet) {
        rl_ach_event(kEvents[planet]);
        dominated |= 1 << planet;
        if (dominated == 0x3F) rl_ach_event("highway_star");
    }
}

// The division's races done: qualified or not.
void DivisionEnd() { // 0x13286
    if (G8(0x39D1)) return;
    Dominated();
    SeasonScreen(1);
    G8(0x3937) = 0;
    vbl_mode = 0xE;
    FadeIn();
    ClearMenuKeys();
    PrintString(0x9F, 0xD, 3);
    PrintString(0x52, 0xD, 5);
    WaitOrKey();
    G8(0x531F) = uint8_t(G8(0x531F) + 1);
    bool go;
    if (G8(0x4ECE) != 2) {
        G8(0x3964) = G8(0x3962);
        SeasonPrompt(0x45);
        WaitOrKey();
        go = G8(0x3962) >= G8(0x3965);
    } else if (G8(0x3962) < G8(0x3965) && G8(0x3963) < G8(0x3965)) {
        G8(0x3964) = 0;
        SeasonPrompt(0x45);
        WaitOrKey();
        go = false;
    } else if ((go = WhoGoes())) {
        G8(0x3964) = 0xFF;
        G8(0x531F) = uint8_t(G8(0x531F) + 1);
        SeasonPrompt(0);
        WaitOrKey();
    }
    if (go) {
        GoUp();
        SeasonExit();
        LoadMoney(0);
        return Qualified();
    }
    G16(0x3962) = 0;
    G8(0x3964) = 0;
    G8(0x3960) = 0;
    SeasonExit();
    MakePasswords();
    TextScreenLayout();
}

// --- VBlank -------------------------------------------------------------------

static void ScrollWrite() { // 0x13BD2
    display::vram_w16(G16(0x4CB6), G16(0x3AAC));
    display::vram_w16(uint16_t(G16(0x4CB6) + 2), G16(0x3AB0));
}

// The arrow at the menu choice.
static void ArrowPos() { // 0x13812
    if (G8(0x395D) == 3) return;
    int d1 = G8(0x531F) * 2;
    G16(0x42B8 + 0xD8) = md::rd16(0x13838 + d1);
    G16(0x42B6 + 0xD8) = md::rd16(0x1383C + d1);
}

static void ArrowMenu() { // 0x13840
    HideArrow();
    MenuRight(2);
    MenuLeft(1);
    CursorBlink();
    if (int8_t(G8(0x531D)) < 0xB) ArrowPos();
}

void DivisionEndVBlank() { // 0x13B60 (vbl_mode 0xE)
    RunCycles();
    FlushSpriteDma();
    ReadMenuKeys();
    ScrollWrite();
    if (G8(0x395D)) MenuLeftRight();
    TextFlush();
}

void SeasonVBlank() { // 0x13B88 (vbl_mode 0x10)
    RunCycles();
    FlushSpriteDma();
    ReadMenuKeys();
    ScrollWrite();
    CheckSequence(0x13BEE);
    uint8_t d = G8(0x395D);
    if (d == 0) {
        ArrowMenu();
        TextFlush();
    } else if (d == 1) {
        MenuLeftRight();
        TextFlush();
    } else {
        FlightVBlank(); // 0x147A8
    }
}

} // namespace game
