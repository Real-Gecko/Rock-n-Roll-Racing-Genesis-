// Between divisions: the flight to the next planet (a scripted ship over
// the scrolling planet, 0x13F54); the season's end: the champion scenes,
// the recorded races of each planet and the credits (0x14CE4).
#include "game.hpp"

#include "../display.hpp"
#include "../host.hpp"

#include <utility>

namespace game {

namespace {

constexpr uint32_t kSpr = GA(0x42B2); // the sprite list: y, size/link, tile, x

U16 Spr(int off) { return U16{kSpr + uint32_t(off)}; }

void Next() { G8(0x395C) = uint8_t(G8(0x395C) + 4); } // 0x1439E

void NextVBlank() { // 0x155F4
    uint16_t t = vbl_count;
    while (vbl_count == t) host::frame();
}

// The ship and planet pieces: groups of sprites (table 0x14816) at their
// moving positions (0x4224.. x, 0x65C8.. y), tiles from 0x406 + d0.
void Layout(uint16_t d0) { // 0x1469E
    G16(0x422E) = uint16_t(d0 + 0x406);
    int d1 = 0, d2 = 0x30;
    for (;;) {
        G16(0x3A56) = uint16_t(d2);
        uint8_t g = md::rd8(0x14816 + d1);
        if (g & 0x80) return;
        int k = g * 2;
        G16(0x4224 + k) = uint16_t(G16(0x4224 + k) - G16(0x4224 + 0xC + k));
        G8(0x422C) = G8(0x4224 + k);
        G16(0x65C8 + k) = uint16_t(G16(0x65C8 + k) - G16(0x65D0 + k));
        G8(0x65D9) = G8(0x65C8 + k);
        d2 = G16(0x3A56);
        d1++;
        G16(0x3A52) = md::rd8(0x14816 + d1);
        do {
            d1++;
            Spr(d2 + 6) = uint16_t(uint8_t(md::rd8(0x14816 + d1) + G8(0x422C)) + 0x80);
            d1++;
            Spr(d2) = uint16_t(uint8_t(md::rd8(0x14816 + d1) + G8(0x65D8)) + 0x80);
            d1++;
            Spr(d2 + 4) = uint16_t(md::rd8(0x14816 + d1) + G16(0x422E));
            md::wr8(kSpr + uint32_t(d2) + 2, 0);
            d2 += 8;
        } while (--G16(0x3A52));
        d1++;
    }
}

// Velocities into positions: 32-bit pairs, the carries as the original's
// addx.
void Physics() { // 0x14616
    G32(0x65AE) = G32(0x65AE) + G32(0x65BC);
    G32(0x65B2) = G32(0x65B2) + G32(0x65C0);
    G32(0x65B8) = G32(0x65B8) + G32(0x65C4);
    auto add = [](int lo, int hi, int vlo, int vhi) {
        uint32_t s = uint32_t(G16(lo)) + G16(vlo);
        G16(lo) = uint16_t(s);
        G16(hi) = uint16_t(G16(hi) + G16(vhi) + (s >> 16));
    };
    add(0x65A8, 0x397C, 0x65B0, 0x65AE);
    add(0x65AA, 0x397E, 0x65B4, 0x65B2);
    add(0x65AC, 0x398E, 0x65B8, 0x65B6);
}

void Move() { // 0x143D2
    Layout(0);
    Physics();
    if (!G16(0x65BA)) Next();
}

void Spread(int16_t a, int16_t b, int16_t c, int16_t d) {
    G16(0x4230) = uint16_t(G16(0x4230) + a);
    G16(0x4232) = uint16_t(G16(0x4232) + b);
    G16(0x4234) = uint16_t(G16(0x4234) + c);
    G16(0x4236) = uint16_t(G16(0x4236) + d);
}

void Hold() { // 0x144C6
    Layout(G8(0x422D));
    if (!G16(0x65BA)) Next();
}

// The ship sprite (pair) at 0x3A94 while in view.
void Ship() { // 0x141F6
    uint16_t y = G16(0x3A94);
    if (y == 0x78 || y >= 0xDC) return;
    Spr(6) = md::rd16(0x1424A);
    Spr(4) = md::rd16(0x1424C);
    md::wr8(kSpr + 2, md::rd8(0x1424E));
    Spr(0) = uint16_t(y + 0x80);
    Spr(8) = uint16_t(y + 0x80);
    Spr(8 + 6) = md::rd16(0x14250);
    Spr(8 + 4) = md::rd16(0x14252);
    md::wr8(kSpr + 8 + 2, md::rd8(0x14254));
}

uint16_t CreditRow(int d0) { return uint16_t(((G16(0x3A9C) >> 3) + 0x1C - d0) & 0x1F); } // 0x14376

// The credits rolling up (the demo version).
void Credits() { // 0x14256
    if (G16(0x3A94) != 0x78) G16(0x3A94) = uint16_t(G16(0x3A94) - 1);
    G16(0x3A9C) = uint16_t(G16(0x3A9C) + 1);
    if (G16(0x3A9C) & 7) return;
    uint16_t d1 = G16(0x3934);
    uint16_t s = md::rd16(0x142A0 + d1);
    if (!(s & 0x8000)) { // 0x1427A
        G16(0x3934) = uint16_t(d1 + 2);
        PrintString(s, 3, CreditRow(0));
    }
    PrintString(0xDC, 3, CreditRow(0x1D)); // 0x14362
}

void FlightStep(int s) { // table 0x14106 (0x395C / 4)
    switch (md::rd32(0x14106 + s * 4)) {
    case 0x143A4:
        G16(0x65BA) = 0x50;
        PlaySfx(0x1B);
        return Next();
    case 0x143B4:
        if (!G16(0x65BA)) Next();
        return;
    case 0x143BE:
        G32(0x65B2) = 0;
        G16(0x65BA) = 0x5A;
        Move();
        return Next();
    case 0x143D2: return Move();
    case 0x143EC:
        G32(0x65C0) = 0xFFFFFC18;
        G16(0x65BA) = 0x5B;
        Move();
        return Next();
    case 0x143FE: {
        int16_t v = int16_t(G16(0x65D0));
        if (!v) return Next();
        v = int16_t(v - 5);
        G16(0x65D0) = uint16_t(v < 0 ? 0 : v);
        for (auto [off, d] : {std::pair{0x65D2, 4}, {0x65D4, 3}, {0x65D6, 2}}) {
            int16_t w = int16_t(G16(off) - d);
            G16(off) = uint16_t(w < 0 ? 0 : w);
        }
        return Layout(0);
    }
    case 0x14436:
        G16(0x65BA) = 0x5A;
        G8(0x422D) = 0;
        Move();
        return Next();
    case 0x14448:
        Spread(6, 5, 4, 3);
        return Move();
    case 0x1445C:
        G16(0x65AE) = 0;
        G16(0x65B0) = 0;
        G32(0x65B4) = 0x30000;
        G16(0x65B6) = 0;
        G16(0x65B8) = 0;
        G16(0x65BC) = 0;
        G16(0x65BE) = 0;
        G16(0x65C0) = 0;
        G16(0x65C2) = 0;
        G16(0x65C4) = 0;
        G16(0x65C6) = 0;
        G16(0x65BA) = 0x96;
        G8(0x422D) = 0;
        Move();
        return Next();
    case 0x144A0:
        Spread(6, 5, 4, 3);
        return Hold();
    case 0x1438A:
        G16(0x65BA) = 1;
        return Next();
    case 0x144FC:
        if (!demo_mode) PlaySfx(0x14);
        Next();
        return Hold();
    case 0x144C6: return Hold();
    case 0x141A6:
        Layout(G8(0x422D));
        if (demo_mode) {
            G16(0x3A9C) = 0;
            G16(0x3934) = 0;
            G16(0x3A94) = 0x438;
            Ship();
            G8(0x3914) = uint8_t(G8(0x3914) + 1);
        } else {
            Next();
        }
        return Next();
    case 0x141D8:
        Layout(G8(0x422D));
        if (vbl_count & 3) return;
        Credits();
        return Ship();
    case 0x14510:
        G16(0x65BA) = 4;
        G8(0x422D) = 3;
        return Next();
    case 0x14520:
        G16(0x65BA) = 4;
        G8(0x422D) = 6;
        return Next();
    case 0x14530:
        G16(0x65BA) = 4;
        G8(0x422D) = 9;
        return Next();
    case 0x14540:
        Spread(0x96, 0x8C, 0x82, 0x78);
        return Hold();
    case 0x1456E:
        Spread(-0x96, -0x8C, -0x82, -0x78);
        return Hold();
    case 0x14394:
        G16(0x65BA) = 0x14A;
        return Next();
    case 0x144DC:
        SfxCommand(0xFF);
        PlaySfx(0x1B);
        G16(0x65BA) = 4;
        G8(0x422D) = 0;
        return Next();
    case 0x1459C:
        G16(0x397C) = 0xBB8;
        G16(0x65A8) = 0;
        G16(0x3AB0) = G16(0x397E);
        G16(0x65AE) = 0;
        G16(0x65B0) = 0;
        G16(0x65B2) = 0;
        G16(0x65B4) = 2;
        G16(0x65B6) = 0;
        G16(0x65B8) = 0;
        G32(0x65C0) = 0xFFFFFE70;
        G16(0x65BA) = 0xD2;
        G8(0x3992) = uint8_t(G8(0x3992) + 1);
        Move();
        return Next();
    case 0x145E2:
        G32(0x65C0) = 0xFFFFFDA8;
        G16(0x65BA) = 0x50;
        Move();
        return Next();
    case 0x145F8:
        G32(0x65C0) = 0;
        G16(0x65BA) = 0x14;
        return Next();
    case 0x1460A:
        G8(0x395C) = 0;
        SfxCommand(0xFF);
        return;
    }
    untranslated(md::rd32(0x14106 + s * 4));
}

// The script (0x149F8): word ops with arguments, run until a wait.
void ScriptRun(uint32_t& a2) { // 0x148A8
    for (;;) {
        if (G16(0x6924)) {
            G16(0x6924) = uint16_t(G16(0x6924) - 1);
            return;
        }
        uint16_t op = md::rd16(a2);
        a2 += 2;
        auto shape = [&] { // 0x149D0: the sprite list here, skipped
            G32(0x6920) = a2;
            uint16_t n = md::rd16(a2);
            a2 += 2 + uint32_t(uint16_t(n << 3));
        };
        switch (op) {
        case 0: // 0x149A8: place
            G16(0x6910) = md::rd16(a2);
            G16(0x6912) = 0;
            G16(0x6914) = md::rd16(a2 + 2);
            G16(0x6916) = 0;
            a2 += 4;
            shape();
            break;
        case 4: a2 -= 2; break; // 0x14906: stay
        case 8: break;          // 0x14908: a frame
        case 0xC:               // 0x149E6: speed and acceleration
            for (int off : {0x6918, 0x691A, 0x691C, 0x691E}) {
                G16(off) = md::rd16(a2);
                a2 += 2;
            }
            break;
        case 0x10: // 0x1490A: wait
            G16(0x6924) = md::rd16(a2);
            a2 += 2;
            break;
        case 0x14: // 0x149DC: acceleration
            G16(0x691C) = md::rd16(a2);
            G16(0x691E) = md::rd16(a2 + 2);
            a2 += 4;
            break;
        case 0x18: // 0x149BC: move
            G32(0x6910) = G32(0x6910) + uint32_t(int32_t(int16_t(md::rd16(a2))) << 8);
            G32(0x6914) = G32(0x6914) + uint32_t(int32_t(int16_t(md::rd16(a2 + 2))) << 8);
            a2 += 4;
            shape();
            break;
        case 0x1C: // 0x148F8: the demo's ending script
            if (demo_mode) {
                a2 = 0x14CCC - 2;
                G16(0x690A) = uint16_t(G16(0x690A) + 1);
            }
            break;
        default: untranslated(md::rd32(0x148D8 + op));
        }
        // 0x148C0
        if (G16(0x6924)) return;
        uint16_t next = md::rd16(a2);
        if (next == 8 || next == 4) return;
    }
}

// The script's sprites from 0x42C2.
void ScriptSprites() { // 0x14910
    G16(0x6918) = uint16_t(G16(0x6918) + G16(0x691C));
    G16(0x691A) = uint16_t(G16(0x691A) + G16(0x691E));
    G32(0x6910) = G32(0x6910) + uint32_t(int32_t(int16_t(G16(0x6918))) << 8);
    G32(0x6914) = G32(0x6914) + uint32_t(int32_t(int16_t(G16(0x691A))) << 8);
    uint32_t a0 = GA(0x42C2), a1 = G32(0x6920);
    uint16_t n = uint16_t(md::rd16(a1) - 1);
    a1 += 2;
    for (uint32_t i = 0; i <= n; i++, a0 += 8, a1 += 8) {
        md::wr16(a0 + 6, uint16_t(md::rd16(a1) + G16(0x6910) + 0x80));
        md::wr16(a0, uint16_t(md::rd16(a1 + 2) + G16(0x6914) + 0x80));
        uint16_t t = uint16_t(md::rd16(a1 + 4) + 0x436);
        if (!G8(0x3914)) t |= 0x8000;
        md::wr16(a0 + 4, t);
        md::wr16(a0 + 2, uint16_t(md::rd16(a1 + 6) + 2));
    }
    if (!G16(0x690A)) return;
    uint16_t v = vbl_count;
    if (v & 3) return;
    G16(0x6914) = uint16_t(G16(0x6914) + ((v & 8) ? 1 : -1));
}

void Script() { // 0x14748
    uint32_t a2 = G32(0x690C);
    ScriptRun(a2);
    G32(0x690C) = a2;
    ScriptSprites();
}

// The planet's colours (one of 7 in the 0xFF0458 buffer) to palette line 3.
void PlanetPalette(int p) { // 0x14672
    for (int i = 0; i < 32; i += 4) G32(0x6508 + i) = G32(-0x7BA8 + p * 32 + i);
}

// The champion: the last division won.
void Champion() { // 0x1475E
    if (md::rd8(0x148A3 + G8(0x390F)) != G8(0x395E)) return;
    uint8_t d2 = G8(0x38FA);
    if (G8(0x4ECE) == 2 && G8(0x3962) < G8(0x3963)) d2 = G8(0x38FB);
    G8(0x3904) = d2;
    G8(0x390D) = 0;
    G8(0x390C) = 0;
    G8(0x390E) = 0;
    PlayMusic(3);
}

} // namespace

void FlightScene() { // 0x13F60
    CancelSpriteDma();
    TextScreenLayout();
    G16(0x4CB4) = 1;
    SetupVdp();
    G16(0x393C) = G16(0x4CBC);
    G16(0x393A) = 0xC000;
    ResLoad(2, GA(0x64E8));
    ResetScreenState();
    InitSpriteList();
    RunLoadList(7);
    LoadSpriteSet(7);
    ResToVram(0xCA, G16(0x4CC0));
    ResToVram(0xC9, G16(0x4CB8));
    G32(0x690C) = 0x149F8;
    for (int off : {0x690A, 0x397A, 0x65A8, 0x397E, 0x65AA, 0x398E, 0x65AC, 0x65B2, 0x65B4, 0x65B6, 0x65B8, 0x65BC,
                    0x65BE, 0x65C0, 0x65C2, 0x65C4, 0x65C6, 0x4224, 0x4226, 0x4228, 0x422A, 0x4230, 0x4232, 0x4234,
                    0x4236, 0x65D0, 0x65D2, 0x65D4, 0x65D6, 0x6924})
        G16(off) = 0;
    G16(0x397C) = 0x186;
    StartCycle(1);
    G16(0x3AAC) = 0;
    G16(0x3AB2) = 0;
    G16(0x3AAE) = 0;
    Layout(0);
    RequestSpriteDma();
    FlushSpriteDma();
    PlanetPalette(G8(0x395E));
    UploadPalette(); // 0xB7DA
    G8(0x3992) = 0;
    G8(0x395D) = 2;
    vbl_mode = 0x10;
    FadeIn();
    ClearMenuKeys();
    G8(0x395C) = 4;
    do {
        FlightStep(G8(0x395C) >> 2);
        Script();
        RequestSpriteDma();
        while (G8(0x3915)) host::frame();
        if (!G8(0x395C)) break;
    } while (int8_t(G8(0x3904)) >= 0 || !G8(0x394F));
    SfxCommand(0xFF);
    vbl_mode = 0;
    FadeOut();
    TextScreenLayout();
}

void Flight() { // 0x13F54
    if (G8(0x395F)) return;
    Champion();
    if (int8_t(G8(0x3904)) >= 0) {
        // Port: the game completed on Warrior unlocks Olaf (not the secret
        // password's ending, Olaf the champion), before the ending, which
        // can be skipped from here on.
        if (G8(0x390F) == 2 && G8(0x3904) != 6) UnlockOlaf();
        ending_skippable = true;
    }
    FlightScene();
}

void FlightVBlank() { // 0x147A8 (vbl_mode 0x10, 0x395D >= 2)
    if (G8(0x3914)) { // 0x147BE: the credits scroll
        display::vsram_w16(0, G16(0x3A9C));
        FlushSpriteDma();
        TextFlushAll();
    } else { // 0x147DC
        ReadMenuKeys();
        G16(0x3AB2) = G16(0x398E); // 0x14694
        G16(0x3AB0) = G16(0x397E);
        FlushSpriteDma();
        if (G8(0x3992)) {
            G8(0x3992) = 0;
            int p = G8(0x395E) + 1;
            if (int8_t(G8(0x3904)) >= 0) p = 6;
            PlanetPalette(p);
            UploadPalette();
        }
        G16(0x65BA) = uint16_t(G16(0x65BA) - 1);
    }
    RunCycles();
}

// --- the season's end ---------------------------------------------------------

namespace {

void Deadline(uint16_t n) { G16(0x4214) = uint16_t(vbl_count + n); } // 0x15424

bool Before() { return vbl_count != G16(0x4214); }

void WaitFrames(uint16_t n) { // 0x15666
    Deadline(n);
    while (Before()) host::frame();
}

// A page of text at (9, 1) for 8 seconds, then cleared.
void TextPage(uint16_t n) { // 0x15676
    PrintString(n, 9, 1);
    WaitFrames(0x1E0);
    PrintString(0xA8, 9, 1);
    WaitFrames(0x3C);
}

void EndScreen(uint16_t mode) { // 0x15376
    G16(0x4CB4) = mode;
    G16(0x393C) = 0xC000;
    G16(0x4CBC) = 0xC000;
    G16(0x4CC0) = 0xE000;
    G16(0x4CBE) = 0xE000;
    G16(0x4CB8) = 0x400;
    G16(0x4CC2) = 0xF000;
    G16(0x4CBA) = 0x8000;
    SetupVdp();
    vbl_mode = 0;
    InitSpriteList();
    ResetScreenState();
}

// The stage: the champion's car (sprites 0-3), tiles by the champion.
void Stage() { // 0x14EC8
    EndScreen(0x10);
    LoadPicture(0xD1, 0xD0, 0xD2);
    ResToVram(0xD3, G16(0x4CBC));
    ResToVram(0xD4, 0x8000);
    ResLoad(0xD5, GA(-0x7BA8));
    ResToVram(0, 0xF280);
    G16(0x393A) = 0xA000;
    ResLoad(2, GA(0x64C8));
    G16(0x3A94) = 0;
    G16(0x3A98) = 0;
    G16(0x3A9C) = 0xF2;
    G16(0x3AA0) = 0xF2;
    Spr(6) = Spr(0x16) = 0x98;
    Spr(0xE) = Spr(0x1E) = 0xB0;
    Spr(0) = Spr(8) = 0;
    Spr(0x10) = Spr(0x18) = 0x18;
    int who = G8(0x3904);
    uint16_t t = md::rd16(0x14FCA + who * 2);
    for (int i = 0; i < 4; i++) {
        Spr(4 + i * 8) = uint16_t(t + i * 9);
        Spr(2 + i * 8) = uint16_t(0xA01 + i);
    }
    for (int i = 0; i < 32; i += 4) G32(0x64A8 + i) = G32(-0x7BA8 + who * 32 + i);
}

void Backdrop() { // 0x14E88
    Stage();
    Spr(0) = Spr(8) = 0x98;
    Spr(0x10) = Spr(0x18) = 0xB0;
    G16(0x3A9C) = 0;
    G16(0x3AA0) = 0;
    RequestSpriteDma();
    FlushSpriteDma();
    vbl_mode = 0x22; // 0x15654
    FadeIn();
}

void Caption(uint16_t n) { // 0x14D64
    Backdrop();
    WaitFrames(0x3C);
    TextPage(n);
    FadeOut();
    vbl_mode = 0; // 0x1565C
}

// The stage rises into view, then three pages.
void StageRise() { // 0x14DF8
    Stage();
    RequestSpriteDma();
    FlushSpriteDma();
    vbl_mode = 0x22;
    FadeIn();
    Deadline(0x258);
    do {
        if ((vbl_count & 1) && G16(0x3A9C)) {
            G16(0x3A9C) = uint16_t(G16(0x3A9C) - 1);
            G16(0x3AA0) = uint16_t(G16(0x3AA0) - 1);
            if (int16_t(G16(0x3A9C) - 0x98) < 0)
                for (int i = 0; i < 4; i++) Spr(i * 8) = uint16_t(Spr(i * 8) + 1);
        }
        RequestSpriteDma();
        NextVBlank();
    } while (Before());
    TextPage(0xA1);
    TextPage(0xA2);
    TextPage(0xA3);
    FadeOut();
    vbl_mode = 0;
}

// The end texts; on the easiest level the game then starts over.
void EndingText() { // 0x14D80
    Backdrop();
    if (G8(0x390F)) {
        for (uint16_t n : {0xA4, 0xA5, 0xA6, 0xA7}) TextPage(n);
        FadeOut();
        vbl_mode = 0;
        return;
    }
    WaitFrames(0x78);
    for (uint16_t n : {0xA1, 0xA9, 0xA4, 0xAA, 0xA7}) TextPage(n);
    while (!(pad_held1 | pad_held2)) host::frame();
    FadeOut();
    throw ConsoleReset{}; // 0x1462
}

// --- the space scenes (two scrolling planes, the ship sprites) -----------------

void MoveA(int16_t d1, int16_t d2) { // 0x155B8
    G32(0x4224) = G32(0x4224) + uint32_t(int32_t(d1) << 8);
    G32(0x423C) = G32(0x423C) + uint32_t(int32_t(d2) << 8);
    G16(0x3A94) = G16(0x4224);
    G16(0x3A9C) = G16(0x423C);
}

void MoveB(int16_t d1, int16_t d2) { // 0x155D6
    G32(0x4228) = G32(0x4228) + uint32_t(int32_t(d1) << 8);
    G32(0x4240) = G32(0x4240) + uint32_t(int32_t(d2) << 8);
    G16(0x3A98) = G16(0x4228);
    G16(0x3AA0) = G16(0x4240);
}

// The ship (sprites 0, 1) moved; hidden past the right edge.
void Fly(int16_t d1, int16_t d2) { // 0x1542E
    G32(0x422C) = G32(0x422C) + uint32_t(int32_t(d1) << 8);
    G32(0x4244) = G32(0x4244) + uint32_t(int32_t(d2) << 8);
    Spr(0) = Spr(8) = G16(0x4244);
    uint16_t x = G16(0x422C);
    if (x < 0x180) {
        Spr(6) = x;
        Spr(0xE) = uint16_t(x + 0x20);
    } else {
        Spr(6) = 1;
        Spr(0xE) = 1;
    }
}

// The ship bobbing up and down.
void Wobble(uint16_t d0) { // 0x15580
    d0 >>= 1;
    if (d0 < 0x40) d0 = 0x40;
    uint32_t v = uint16_t(d0 << 8);
    if (vbl_count & 8) G32(0x4244) = G32(0x4244) - v;
    else G32(0x4244) = G32(0x4244) + v;
    Spr(0) = Spr(8) = G16(0x4244);
}

// The crowd of ships (table 0x154E6) from sprite 2.
void CrowdSetup() { // 0x15472
    uint32_t a0 = 0x154E6, a1 = kSpr + 0x10;
    while (md::rd16(a0) != 0xFFFF) {
        a0 += 4;
        md::wr16(a1, 1);
        md::wr16(a1 + 4, uint16_t(md::rd16(a0) + 0x400));
        md::wr8(a1 + 2, md::rd8(a0 + 2));
        a0 += 4;
        a1 += 8;
    }
}

void Crowd(int16_t d1, int16_t d2) { // 0x154A2
    G32(0x4230) = G32(0x4230) + uint32_t(int32_t(int16_t(-d1)) << 8);
    G32(0x4248) = G32(0x4248) + uint32_t(int32_t(d2) << 8);
    uint32_t a0 = 0x154E6, a1 = kSpr + 0x10;
    for (;;) {
        uint16_t x = md::rd16(a0);
        if (x == 0xFFFF) return;
        md::wr16(a1 + 6, uint16_t(x + G16(0x4230)));
        md::wr16(a1, uint16_t(md::rd16(a0 + 2) + G16(0x4248)));
        a0 += 8;
        a1 += 8;
    }
}

void SpaceScreen(int second) { // 0x153BA
    EndScreen(0x10);
    StartCycle(second ? 3 : 2);
    StartCycle(1);
    StartCycle(4);
    LoadPicture(0xCD, 0xCC, 0xCF);
    ResToVram(0xCE, G16(0x4CBC));
    ResToVram(0xC2, 0x86C0);
    ResToVram(0xD6, 0x8000);
}

void ShipSprites(uint16_t x, uint16_t t1, uint16_t t2) {
    Spr(6) = x;
    Spr(0xE) = uint16_t(x + 0x20);
    Spr(0) = Spr(8) = 0x12D;
    Spr(4) = t1;
    Spr(0xC) = t2;
    Spr(2) = 0xE01;
    Spr(0xA) = 0xE02;
}

void SpaceStart() {
    RequestSpriteDma();
    FlushSpriteDma();
    vbl_mode = 0x22;
    PlaySfx(0x1B);
    FadeIn();
    Deadline(0x168);
}

void Frame() {
    RequestSpriteDma();
    NextVBlank();
}

// The ship leaves the planet, flies past the crowd.
void SpaceOut() { // 0x15168
    SpaceScreen(0);
    G32(0x4224) = 0;
    G16(0x423C) = 0xFFB0;
    G16(0x423E) = 0;
    G32(0x4228) = 0;
    G32(0x4240) = 0;
    MoveA(0, 0);
    MoveB(0, 0);
    G16(0x422C) = 0xFFB8;
    G16(0x422E) = 0;
    G16(0x4244) = 0x12D;
    G16(0x4246) = 0;
    ShipSprites(0xFFB8, 0x557, 0x563);
    SpaceStart();
    do {
        MoveB(0x800, 0);
        Fly(G16(0x422C) == 0xE0 ? 0 : 0x100, 0);
        Wobble(0x80);
        Frame();
    } while (Before());
    Deadline(0x2D0);
    do {
        int16_t d2 = G16(0x3AA0) == 0x11E ? 0 : 0x100;
        MoveB(0x800, d2);
        if (!d2) MoveA(0x1000, G16(0x3A9C) ? 0x40 : 0);
        Wobble(0x80);
        Frame();
    } while (Before());
    Deadline(0x168);
    G16(0x4216) = 0x1000;
    for (;;) {
        int16_t s = int16_t(G16(0x4216));
        MoveA(s, 0);
        MoveB(int16_t(s >> 1), 0);
        Wobble(uint16_t(s >> 4));
        if (G16(0x4216) != 0x400) G16(0x4216) = uint16_t(G16(0x4216) - 0x10);
        Frame();
        if (Before()) continue;
        G16(0x4214) = uint16_t(G16(0x4214) + 1);
        if ((G16(0x3A94) & 0x1FF) < 0x10) break;
    }
    Deadline(0x12C);
    G16(0x4230) = 0x208;
    G16(0x4248) = 0xD0;
    CrowdSetup();
    do {
        int16_t d1 = int16_t(G16(0x4216));
        if ((G16(0x3A94) & 0x1FF) >= 0xF8) d1 = 0;
        MoveA(d1, 0);
        Crowd(d1, 0);
        MoveB(int16_t(d1 >> 1), 0);
        Fly(d1 ? 0 : int16_t(G16(0x4216)), 0);
        Wobble(0x40);
        Frame();
    } while (Before());
    SfxCommand(0xFF);
    FadeOut();
}

// The ship flies off into space.
void SpaceAway() { // 0x14FEE
    SpaceScreen(1);
    G32(0x4224) = 0x1800000;
    G32(0x4228) = 0x1800000;
    G32(0x423C) = 0;
    G32(0x4240) = 0x1000000;
    MoveA(0, 0);
    MoveB(0, 0);
    G32(0x422C) = 0x3800000;
    G32(0x4244) = 0x12D0000;
    ShipSprites(0x400, 0xD63, 0xD57);
    SpaceStart();
    G16(0x4216) = 0xFC00;
    do {
        if (G16(0x422C) != 0xE0) {
            Fly(int16_t(0xFC00), 0);
        } else {
            MoveA(int16_t(G16(0x4216)), 0);
            MoveB(int16_t(int16_t(G16(0x4216)) >> 1), 0);
            if (G16(0x4216) != 0xF000) G16(0x4216) = uint16_t(G16(0x4216) - 0x10);
        }
        Wobble(uint16_t(int16_t(-G16(0x4216)) >> 5));
        Frame();
    } while (Before());
    Deadline(0x2D0);
    do {
        uint16_t d0 = G16(0x3A9C);
        if (d0 == 0 || d0 >= 0xFF80) MoveA(int16_t(0xF000), int16_t(0xFF00));
        int16_t d2 = G16(0x3AA0) ? int16_t(0xFF00) : 0;
        MoveB(int16_t(0xF800), d2);
        if (!d2) Fly(int16_t(0xFF00), int16_t(0xFF80));
        Wobble(0x80);
        Frame();
    } while (Before());
    SfxCommand(0xFF);
    FadeOut();
    vbl_mode = 0;
}

// --- the recorded races ------------------------------------------------------

void DemoClear() { // 0x1571E
    for (int off = 0x3912; off < 0x773C; off += 2) G16(off) = 0;
    G8(0x4E2E) = 1;
    for (int off : {0x4230, 0x4231, 0x4232, 0x4248, 0x4249, 0x424A}) G8(off) = 0x8F;
    G8(0x4ECE) = 1;
    G16(0x391C) = 0;
    G16(0x391E) = 0;
    G16(0x3920) = 0;
    G16(0x3922) = 0;
    for (int i = 0x16; i >= 0; i -= 2) G16(0x4282 + i) = 0;
}

// The four cars of planet p's recorded race (table 0x159F0).
void DemoCars(int p) { // 0x15908
    int d1 = md::rd8(0x159EA + p);
    for (int c = 0; c < 4; c++) {
        G8(0x38FA + c) = 0;
        G8(0x50EA + c) = 0;
        G8(0x50C6 + c) = md::rd8(0x159F0 + d1++);
        uint8_t driver = md::rd8(0x159F0 + d1++);
        if (c) G8(0x3900 + c) = driver;
        G8(0x50F8 + c) = md::rd8(0x159F0 + d1++);
        G8(0x50FC + c) = md::rd8(0x159F0 + d1++);
        G8(0x5100 + c) = md::rd8(0x159F0 + d1++);
        G8(0x50CA + c) = 3;
        G8(0x50CE + c) = 3;
        G8(0x50D6 + c) = 3;
        G8(0x50D2 + c) = 0;
        for (int off = 0x5132; off <= 0x514E; off += 4) G8(off + c) = 7;
    }
    G8(0x50CA) = 0;
}

} // namespace

void DemoRace(uint8_t track, uint8_t planet) { // 0x156D0
    DemoClear();
    G8(0x5326) = track;
    G8(0x395E) = planet;
    DemoCars(planet);
    ResLoad(uint16_t(0xD7 + planet), GA(0x77BC)); // the recorded pads
    LoadTrack(G8(0x5326));
    G8(-0x7BC0) = 1;
    RunRace();
}

namespace {

void DemoRaces() { // 0x14D14
    demo_mode = 1;
    DemoRace(1, 0); // 0x156A0
    Caption(0xAB);
    DemoRace(0x13, 1);
    Caption(0xAC);
    DemoRace(0xA, 2);
    Caption(0xAD);
    DemoRace(8, 3);
    Caption(0xAE);
    DemoRace(0x1B, 4);
    if (G8(0x390F) == 1) return;
    Caption(0xAF);
    DemoRace(0x24, 5);
}

} // namespace

bool ending_skippable = false;

// Port: a fresh A or Start (either pad) during the ending goes to the title.
void EndingSkip() {
    static uint16_t last = 0;
    uint16_t b = uint16_t((host::pad(0) | host::pad(1)) & 0xC0);
    bool fresh = b & ~last;
    last = b;
    if (!ending_skippable || !fresh) return;
    ending_skippable = false;
    SfxCommand(0xFF); // the effects stopped (the reset leaves the sound driver running)
    throw ConsoleReset{};
}

// The champion's ending; on the easiest level only the texts.
void Ending() { // 0x14CE4
    ending_skippable = true;
    if (!G8(0x390F)) return EndingText();
    SpaceOut();
    StageRise();
    DemoRaces();
    EndingText();
    SpaceAway();
    G8(0x395E) = 6;
    FlightScene(); // the credits
    for (;;) host::frame();
}

// A recorded race's start: the grid by planet (tables 0x158B8..).
void DemoSetup() { // 0x1577E
    int p = G8(0x395E);
    static const struct {
        uint32_t row, col;
        uint8_t mask;
    } grid[4] = {{0x158CA, 0x158E2, 8}, {0x158C4, 0x158DC, 4}, {0x158BE, 0x158D6, 2}, {0x158B8, 0x158D0, 1}};
    for (const auto& g : grid) {
        G8(-0x7BBE) = md::rd8(g.row + p);
        G8(-0x7BBD) = md::rd8(g.col + p);
        StartGrid(g.mask);
    }
    p = G8(0x395E);
    for (int c = 0; c < 3; c++) {
        uint8_t v = md::rd8(0x158E8 + c * 6 + p);
        G8(0x4F06 + c) = v;
        G8(0x4F0E + c) = v;
        G8(0x4F12 + c) = v;
    }
    G8(0x50EC) = 1;
    G8(0x50ED) = 1;
    for (int off : {0x5138, 0x5140, 0x5144, 0x5139, 0x5141, 0x5145}) G8(off) = 0;
    G16(0x3A22) = 1;
    G8(0x38F4) = md::rd8(0x15900 + G8(0x3904));
    G8(0x3936) = 0;
    G8(0x38F5) = md::rd8(0x158FA + G8(0x395E));
    G8(0x38F6) = 0x1B;
    G8(0x38F7) = 0x1C;
    G16(0x392C) = G16(0x77BC);
    G16(0x392E) = G16(0x77BE);
    G16(0x3930) = G16(0x77C0);
}

void EndingVBlank() { // 0x15600 (vbl_mode 0x22)
    TextFlushAll();
    RunCycles();
    FlushSpriteDma();
    display::vram_w16(G16(0x4CB6), uint16_t(-G16(0x3A94)));
    display::vram_w16(uint16_t(G16(0x4CB6) + 2), uint16_t(-G16(0x3A98)));
    display::vsram_w16(0, G16(0x3A9C));
    display::vsram_w16(1, G16(0x3AA0));
}

} // namespace game
