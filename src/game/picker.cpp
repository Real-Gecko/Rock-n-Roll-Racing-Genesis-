// The driver and planet choosers: the picture slides sideways to the next
// choice, a ship crosses the sky now and then. Money in BCD.
#include "game.hpp"

#include "../display.hpp"
#include "../host.hpp"

namespace game {

// d6/d7 of the original: the ship's speed, kept across the chooser.
static int16_t ship_dx, ship_dy;

static void PickerSetup() { // 0x6E30
    ship_dx = 0;
    ship_dy = 0;
    ClearHScroll(0x100);
    ResetScreenState();
    display::reg(0x8B0A);
}

static void PickerSprites() { // 0x6E4A
    RunLoadList(0);
    LoadSpriteSet(0);
    G16(0x397E) = 0xE0;
}

static void PickerStart() { // 0x6E64
    SetDmaDesc(GA(0x77AC), uint16_t(G16(0x4CBA) + 0), GA(0x6938), 0x400);
    SeedRandom(vbl_count);
    StartCycle(5);
    StartCycle(6);
    StartCycle(7);
    StartCycle(8);
    vbl_mode = 0x18;
    G16(0x3A20) = 0;
}

static void PickerEnd() { // 0x6EAA
    vbl_mode = 0;
    display::reg(0x8B08);
    ClearHScroll(0x100);
    TextScreenLayout();
}

// The scenery palette of the choice (16 colours from 0xFF8458).
static void PickerPalette() { // 0x6EC6
    uint32_t src = GA(-0x7BA8) + G8(0x531F) * 32;
    for (int i = 0; i < 8; i++) G32(0x64A8 + i * 4) = md::rd32(src + i * 4);
}

static void PlanetText() { PrintString(uint16_t(G8(0x531F) + 0x93), 0xB, 0xE); } // 0x6EE4
static void DriverText() { PrintString(uint16_t(G8(0x396A) + 0x11), 0xB, 0x10); } // 0x6EFC

static void DriverPicture() { // 0x6F14
    uint16_t d = G8(0x396A);
    ResLoad(uint16_t(d + 0x4E), GA(0x6938));
    ResLoad(uint16_t(d + 0x55), GA(0x64C8));
}

static void PlanetPicture() { // 0x6F38
    uint16_t p = G8(0x531F);
    ResLoad(uint16_t(p + 0x5C), GA(0x6938));
    ResLoad(uint16_t(p + 0x63), GA(0x64C8));
}

// The direction of the slide after a move: 395D 1-3 to the left, 4-6 to
// the right (398A the pending one).
static void PickerSlideState() { // 0x6DF8
    uint8_t s = G8(0x395D);
    if (s == 0) {
        G8(0x395D) = G8(0x398A);
        G8(0x398A) = 0;
    } else if (s >= 4) {
        if (s != 5) G8(0x395D) = 4;
    } else if (s != 2) {
        G8(0x395D) = 1;
    }
}

static void PickerInput() { // 0x6F5C
    if (G16(0x398E)) {
        // Planets: 0-4, 5 (Inferno) with the code.
        if (G8(0x3952)) {
            uint8_t d = uint8_t(G8(0x531F) + 1);
            if (d == 6) d = 0;
            G8(0x531F) = d;
            if (d == 5 && !G16(0x3A20)) G8(0x531F) = 0;
            G8(0x3952) = 0;
            G8(0x395B) = uint8_t(G8(0x395B) + 1);
            G8(0x398A) = 4;
        }
        if (G8(0x3951)) {
            int8_t d = int8_t(G8(0x531F) - 1);
            if (d < 0) d = G16(0x3A20) ? 5 : 4;
            G8(0x531F) = uint8_t(d);
            G8(0x3951) = 0;
            G8(0x395B) = uint8_t(G8(0x395B) + 1);
            G8(0x398A) = 1;
        }
        return;
    }
    // Drivers: 0-5, 6 (Olaf) with the code (port: or unlocked); the second
    // player skips the first one's.
    bool olaf = G16(0x3A20) || OlafUnlocked();
    if (G8(0x3952)) {
        uint8_t d = uint8_t(G8(0x531F) + 1);
        for (;;) {
            if (d == 7) d = 0;
            if (G8(0x3937) && d == G8(0x38FA)) {
                d++;
                continue;
            }
            if (d == 6 && !olaf) {
                d = 0;
                continue;
            }
            break;
        }
        G8(0x531F) = d;
        G8(0x3952) = 0;
        G8(0x3954) = 0;
        G8(0x395B) = uint8_t(G8(0x395B) + 1);
        G8(0x531D) = 0;
        G8(0x398A) = 4;
    }
    if (G8(0x3951)) {
        uint8_t d = uint8_t(G8(0x531F) - 1);
        for (;;) {
            if (d == 0xFF) d = olaf ? 6 : 5;
            if (G8(0x3937) && d == G8(0x38FA)) {
                d--;
                continue;
            }
            break;
        }
        G8(0x531F) = d;
        G8(0x3951) = 0;
        G8(0x3953) = 0;
        G8(0x395B) = uint8_t(G8(0x395B) + 1);
        G8(0x531D) = 0;
        G8(0x398A) = 1;
    }
}

// The picture's position while it slides (0x397E).
static void SlideOutRight() { // 0x706E
    G16(0x397E) = uint16_t(G16(0x397E) + 4);
    if (G16(0x397E) == 0x190) {
        G16(0x397E) = 0x40;
        G8(0x395D) = uint8_t(G8(0x395D) + 1);
    }
}

static void SlideOutLeft() { // 0x7086
    G16(0x397E) = uint16_t(G16(0x397E) - 4);
    if (G16(0x397E) == 0x40) {
        G16(0x397E) = 0x190;
        G8(0x395D) = uint8_t(G8(0x395D) + 1);
    }
}

static void SlideInRight() { // 0x709E
    G16(0x397E) = uint16_t(G16(0x397E) + 4);
    if (G16(0x397E) == 0xE0) G8(0x395D) = 0;
}

static void SlideInLeft() { // 0x70B0
    G16(0x397E) = uint16_t(G16(0x397E) - 4);
    if (G16(0x397E) == 0xE0) G8(0x395D) = 0;
}

// The ship: every 1024 frames it may cross from a random point.
static void Ship() { // 0x70C2
    if (ship_dy == 0) {
        if (vbl_count & 0x3FF) return;
        int16_t d = int16_t(Random() & 7);
        if (d < 4) d = int16_t(d - 7);
        ship_dx = d;
        ship_dy = 4;
        G16(0x4320) = uint16_t((Random() & 0x7F) + 0x100);
        G16(0x431A) = 0x70;
        return;
    }
    int16_t x = int16_t(G16(0x4320) + ship_dx), y = int16_t(G16(0x431A));
    if (x < 0x180 && x >= 0x80) {
        y = int16_t(y + ship_dy);
        if (y < 0xF0) {
            G16(0x4320) = uint16_t(x);
            G16(0x431A) = uint16_t(y);
            return;
        }
    }
    G16(0x4320) = 1;
    G16(0x431A) = 1;
    ship_dx = 0;
    ship_dy = 0;
}

static void PictureSprites() { // 0x713A
    uint16_t x = G16(0x397E);
    uint32_t a = GA(0x42B8);
    md::wr16(a + 0x48, x);
    md::wr16(a + 0x58, x);
    md::wr16(a + 0x50, uint16_t(x + 0x20));
    md::wr16(a + 0x60, uint16_t(x + 0x20));
    G8(0x3915) = 1;
}

// The scenery strips scroll: plane A's scroll of 14 cell rows (a byte
// written to the data port lands in both halves of the word).
static void ScrollStrips() { // 0x715E
    uint8_t v = G8(0x3989);
    uint16_t a = G16(0x4CB6);
    for (int i = 0; i < 14; i++, a = uint16_t(a + 0x20)) display::vram_w16(a, uint16_t(v << 8 | v));
}

static void ScrollLeft() { // 0x7188
    G8(0x3989) = uint8_t(G8(0x3989) + 2);
    ScrollStrips();
}

static void ScrollRight() { // 0x718E
    G8(0x3989) = uint8_t(G8(0x3989) - 2);
    ScrollStrips();
}

static void DriverSprite() { // 0x7194
    uint16_t x = uint16_t(0x92 - md::rd16(0x734A));
    uint32_t a = GA(0x42B8);
    md::wr16(a + 8, x);
    md::wr16(a + 0x18, x);
    md::wr16(a + 0x10, uint16_t(x + 0x20));
    md::wr16(a + 0x20, uint16_t(x + 0x20));
}

static void PickerBlink() { // 0x71C6
    int r = BlinkStep();
    if (r < 0) return;
    for (int off : {0x42DA, 0x42E2, 0x42EA, 0x42F2}) {
        if (r) G16(off) &= 0xFEFF;
        else G16(off) |= 0x100;
    }
}

static void PictureUpload() { RunDma(GA(0x77AC)); } // 0x7208

static void PickerIdle() { // 0x7288 / 0x72C8
    if (!G8(0x395C)) {
        PickerInput();
        TextFlush();
        return;
    }
    G8(0x395C) = 0;
    PictureUpload();
    if (!G16(0x4264)) UploadPalette();
    DriverSprite();
}

void PickerVBlank() { // 0x7210
    CheckSequence(0x7358);
    PictureSprites();
    PickerBlink();
    switch (G8(0x395D)) {
    case 0: break;                         // 0x7288
    case 1: ScrollRight(); SlideOutLeft(); break; // 0x7298
    case 2:                                // 0x72A4
        G8(0x3988) = uint8_t(G8(0x3988) - 1);
        if (!G8(0x3988)) {
            PickerPalette();
            UploadPalette();
            G8(0x395D) = uint8_t(G8(0x395D) + 1);
        }
        ScrollRight();
        break;
    case 3: ScrollRight(); SlideInLeft(); break; // 0x72C0
    case 4: ScrollLeft(); SlideOutRight(); break; // 0x7258
    case 5:                                // 0x7264
        G8(0x3988) = uint8_t(G8(0x3988) - 1);
        if (!G8(0x3988)) {
            PickerPalette();
            UploadPalette();
            G8(0x395D) = uint8_t(G8(0x395D) + 1);
        }
        ScrollLeft();
        break;
    case 6: ScrollLeft(); SlideInRight(); break; // 0x7280
    default: break;
    }
    PickerIdle();
    FlushSpriteDma();
    RunCycles();
}

static void DriverMoved() { // 0x6CDC
    if (!G8(0x395B)) return;
    MenuMoveSound();
    G8(0x3988) = 0x1E;
    G8(0x396A) = G8(0x531F);
    PickerSlideState();
    DriverPicture();
    DriverText();
    G8(0x395C) = 1;
}

static void PlanetMoved() { // 0x6DD4
    if (!G8(0x395B)) return;
    MenuMoveSound();
    G8(0x3988) = 0x1E;
    PickerSlideState();
    PlanetPicture();
    PlanetText();
    G8(0x395C) = 1;
}

static void PickerLoop(void (*moved)()) {
    bool esc = false;
    for (;;) {
        Ship();
        ReadMenuKeys();
        moved();
        RequestSpriteDma();
        while (G8(0x3915)) host::frame();
        esc = host::escape(); // port: Esc keeps the planet / back to the title menu
        if (esc && G16(0x398E)) G8(0x531F) = G8(0x395E);
        if (G8(0x394E) || esc) break;
    }
    PlaySfx2();
    FadeOut();
    PickerEnd();
    if (esc && !G16(0x398E)) throw BackToTitle{};
}

void PickDriver() { // 0x6BC0
    PickerSetup();
    CancelSpriteDma();
    G16(0x398E) = 0;
    ResToVram(0xB, G16(0x4CC0));
    ResToVram(3, G16(0x4CB8));
    ResToVram(0xF, G16(0x4CBC));
    ResLoad(4, palette);
    ResLoad(0xB8, GA(0x64E8));
    PickerSprites();
    PrintString(0, 0x11, 0xE);
    PutChar(uint16_t(G8(0x3937) + 0x31), 0x18, 0xE);
    if (G8(0x3937)) G16(0x42F6) = uint16_t((G16(0x42F6) & 0xF800) + 0x49C);
    G8(0x3989) = 0;
    ScrollStrips();
    G8(0x398A) = 0;
    uint8_t d = (G8(0x3937) && G8(0x38FA) == 0) ? 1 : 0;
    G8(0x531F) = d;
    G8(0x396A) = d;
    PickerPalette();
    DriverPicture();
    DriverText();
    G8(0x395C) = 1;
    G16(0x4264) = 0xFFFF;
    PickerStart();
    RequestSpriteDma();
    FlushSpriteDma();
    FadeIn();
    G16(0x4264) = 0;
    ClearMenuKeys();
    if (TwoPlayers()) G8(0x398B) = uint8_t(G8(0x398B) + 1);
    PickerLoop(DriverMoved);
}

void PickPlanet() { // 0x6D06
    PickerSetup();
    CancelSpriteDma();
    G16(0x398E) = 1;
    ResToVram(0xC, G16(0x4CC0));
    ResLoad(4, palette);
    ResToVram(3, G16(0x4CB8));
    ResToVram(0xF, G16(0x4CBC));
    ResLoad(0xB8, GA(0x64E8));
    PickerSprites();
    G8(0x3989) = 0;
    ScrollStrips();
    G8(0x398A) = 0;
    G8(0x531F) = G8(0x395E);
    PickerPalette();
    PlanetPicture();
    PlanetText();
    G8(0x395C) = 1;
    G16(0x4264) = 0xFFFF;
    PickerStart();
    RequestSpriteDma();
    FlushSpriteDma();
    FadeIn();
    G16(0x4264) = 0;
    ClearMenuKeys();
    PickerLoop(PlanetMoved);
    G8(0x395E) = G8(0x531F);
}

// The driver's bonuses (table 0x732E per driver) added to player p's car.
void DriverBonus(int p) { // 0x72F2
    int d = G8(0x38FA + p);
    G8(0x51A4 + p) = uint8_t(G8(0x51A4 + p) + md::rd8(0x732E + d));
    G8(0x51A8 + p) = uint8_t(G8(0x51A8 + p) + md::rd8(0x7335 + d));
    G8(0x51AC + p) = uint8_t(G8(0x51AC + p) + md::rd8(0x733C + d));
    G8(0x519A + p) = uint8_t(G8(0x519A + p) + md::rd8(0x7343 + d));
}

// --- money (BCD longs) -----------------------------------------------------

void LoadMoney(int p) { G32(0x5322) = G32(0x50DA + p * 4); }  // 0x736C
void StoreMoney(int p) { G32(0x50DA + p * 4) = G32(0x5322); } // 0x737A

static uint32_t BcdAdd(uint32_t a, uint32_t b, bool sub) {
    uint32_t r = 0;
    int x = 0;
    for (int i = 0; i < 4; i++) {
        int da = (a >> (i * 8)) & 0xFF, db = (b >> (i * 8)) & 0xFF;
        int lo, hi;
        if (!sub) {
            lo = (da & 0xF) + (db & 0xF) + x;
            hi = (da >> 4) + (db >> 4);
            if (lo > 9) lo -= 10, hi++;
            x = hi > 9;
            if (x) hi -= 10;
        } else {
            lo = (da & 0xF) - (db & 0xF) - x;
            hi = (da >> 4) - (db >> 4);
            if (lo < 0) lo += 10, hi--;
            x = hi < 0;
            if (x) hi += 10;
        }
        r |= uint32_t(((hi & 0xF) << 4 | (lo & 0xF)) << (i * 8));
    }
    return r;
}

void PayMoney(uint32_t v) { // 0x7388 (sbcd x 4)
    G32(0x3A4A) = v;
    G32(0x5322) = BcdAdd(G32(0x5322), v, true);
}

void AddMoney(uint32_t v) { // 0x73A2 (abcd x 4)
    G32(0x3A4A) = v;
    G32(0x5322) = BcdAdd(G32(0x5322), v, false);
}

bool CanAfford(uint32_t v) { return int32_t(v) <= int32_t(G32(0x5322)); } // 0x73BC (carry set)

} // namespace game
