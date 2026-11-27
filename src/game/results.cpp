// The race results: the first three slide in with Larry's announcement,
// then points and prize money.
#include "game.hpp"

#include "../display.hpp"
#include "../host.hpp"

namespace game {

static bool PlaceTaken(int place) { // 0x9ACC
    for (int car = 3; car >= 0; car--) {
        int8_t v = int8_t(G8(0x51BC + car));
        if (v < 4 && v == place) return true;
    }
    return false;
}

// The cars that did not finish get the remaining places by progress.
static void SortPlaces() { // 0x9AA2
    for (int place = 0; place < 4; place++) {
        if (PlaceTaken(place)) continue;
        int best = -1, d3 = 0;
        for (int car = 3; car >= 0; car--) {
            if (int8_t(G8(0x51BC + car)) < 4) continue;
            int16_t v = G8(0x4F06 + car);
            if (v < d3) continue;
            d3 = v;
            best = car;
        }
        G8(0x51BC + best) = uint8_t(place);
    }
}

// 0x4F06 = place by car, 0x51BC = car by place.
static void PlacesToOrder() { // 0x9A6C
    G32(0x4F06) = G32(0x51BC);
    for (int i = 0; i < 4; i++) G8(0x51BC + G8(0x4F06 + i)) = uint8_t(i);
}

static void AddPoints(int p, uint16_t v) { // 0x9664 (BCD)
    G16(0x3A4A) = v;
    uint16_t a = G16(0x3966 + p * 2), r = 0;
    int x = 0;
    for (int i = 0; i < 2; i++) {
        int da = (a >> (i * 8)) & 0xFF, db = (v >> (i * 8)) & 0xFF;
        int lo = (da & 0xF) + (db & 0xF) + x, hi = (da >> 4) + (db >> 4);
        if (lo > 9) lo -= 10, hi++;
        x = hi > 9;
        if (x) hi -= 10;
        r = uint16_t(r | ((hi << 4 | lo) << (i * 8)));
    }
    G16(0x3966 + p * 2) = r;
}

static void PrizeMoney(int p, int off) { // 0x9684
    G8(0x4EA1) = uint8_t(p);
    G16(0x3A52) = uint16_t(off);
    LoadMoney(p);
    AddMoney(md::rd32(0x9CCC + G8(0x395E) * 4 + off));
    StoreMoney(G8(0x4EA1));
}

static void Prize(int p) { // 0x95F4
    switch (G8(0x4F06 + p)) {
    case 0:
        AddPoints(p, 4);
        G8(0x3962 + p) = uint8_t(G8(0x3962 + p) + 4);
        PrizeMoney(p, 0);
        break;
    case 1:
        AddPoints(p, 2);
        G8(0x3962 + p) = uint8_t(G8(0x3962 + p) + 2);
        PrizeMoney(p, 0x1C);
        break;
    case 2:
        if (G8(0x50E2 + p)) break;
        AddPoints(p, 1);
        G8(0x3962 + p) = uint8_t(G8(0x3962 + p) + 1);
        PrizeMoney(p, 0x38);
        break;
    default: break;
    }
}

static void Labels(int col, int row) { // 0x973A
    PrintString(0x83, col, row);
    PrintString(0x84, col, row + 1);
}

static void ResultsText() { // 0x96B8
    PrintString(0x9C, 0x13, 6);
    PrintString(0x9A, 0xF, 0xF);
    PrintString(0x99, 0x13, 0x18);
    int k = G8(0x395E) * 4;
    PrintMoneyValue(md::rd32(0x9CCC + k), 0x12, 7);   // 0x9758
    PrintMoneyValue(md::rd32(0x9CE8 + k), 0xE, 0x10); // 0x9772
    uint8_t third = G8(0x51BE);                        // 0x978C
    bool none = (third == 0 && G8(0x50E2)) || (third == 1 && G8(0x50E3));
    PrintMoneyValue(none ? 0 : md::rd32(0x9D04 + k), 0x12, 0x19);
    Labels(md::rd8(0x9CBA), 6);
    Labels(md::rd8(0x9CBB), 0xF);
    Labels(md::rd8(0x9CBC), 0x18);
}

// A place's portrait: its name, picture and palette.
static void Portrait(int place, uint16_t name, uint16_t tiles, uint16_t pal, int player) {
    int col = md::rd8(0x9CBA + place), row = md::rd8(0x9CBD + place);
    if (player) {
        PutChar(uint16_t(0x30 + player), col + 7, row);
        PrintString(0, col, row);
    }
    PrintString(name, col, row + (player ? 1 : 0));
    int k = G8(0x531F) * 2;
    ResToVram(tiles, md::rd16(0x9CC0 + k));
    // movea.w then adda.w a4: a4's low word sign-extended, so 0xFFFFxxxx
    // (ResLoad keeps the end pointer as is, 0x38DE).
    ResLoad(pal, uint32_t(int16_t(md::rd16(0x9CC6 + k)) + int16_t(0x8000)));
}

static void ResultRow(int place) { // 0x97DA
    int c = G8(0x51BC + place);
    if (c && G8(0x4ECE) != 2) c++;
    G8(0x531F) = uint8_t(place);
    switch (c) {
    case 0: { // 0x9816
        uint16_t d = G8(0x38FA);
        Portrait(place, uint16_t(d + 0x7C), uint16_t(d + 0x4E), uint16_t(d + 0x55), 1);
        break;
    }
    case 1: { // 0x98A8
        uint16_t d = G8(0x38FB);
        Portrait(place, uint16_t(d + 0x7C), uint16_t(d + 0x4E), uint16_t(d + 0x55), 2);
        break;
    }
    case 2: { // 0x993A
        uint16_t d = G8(0x395E);
        Portrait(place, uint16_t(d + 0x73), uint16_t(d + 0x5C), uint16_t(d + 0x63), 0);
        break;
    }
    case 3: Portrait(place, 0x7A, 0x62, 0x69, 0); break; // 0x99A8
    case 4: Portrait(place, 0x7B, 0x62, 0x6A, 0); break; // 0x9A0A
    default: untranslated(md::rd32(0x9802 + c * 4));
    }
}

// Larry names the next place.
static void NextSpeech() { // 0x9BC0
    int i = G8(0x3988);
    G8(0x3989) = md::rd8(0x9D20 + i);
    int car = G8(0x51BC + i);
    G8(0x3988) = uint8_t(i + 1);
    Speech(G8(0x38F4 + car));
}

static void ResultsAnim() { // 0x9B1A
    U8 st = G8(0x395C);
    auto next = [&] { st = uint8_t(st + 1); };
    switch (int(st)) {
    case 0: case 4: case 8: // 0x9B6A
        while (SfxBusyTick()) host::frame();
        next();
        NextSpeech();
        break;
    case 1: G16(0x397A) = uint16_t(G16(0x397A) - 8); if (!G16(0x397A)) next(); break; // 0x9B8A
    case 5: G16(0x397C) = uint16_t(G16(0x397C) + 8); if (!G16(0x397C)) next(); break; // 0x9B96
    case 9: G16(0x397E) = uint16_t(G16(0x397E) - 8); if (!G16(0x397E)) next(); break; // 0x9BA2
    case 2: case 6: case 10: next(); G8(0x3994) = 0x14; break; // 0x9B7E
    case 3: case 7: // 0x9B5E
        G8(0x3994) = uint8_t(G8(0x3994) - 1);
        if (!G8(0x3994)) next();
        break;
    case 11: // 0x9BAE
        if (G8(0x3989) || SfxBusyTick()) break;
        next();
        NextSpeech();
        break;
    case 12: break;
    default: untranslated(md::rd32(0x9B2A + st * 4));
    }
}

static void ResultsSpeech() { // 0x95DA
    if (SfxBusyTick()) return;
    uint8_t s = G8(0x3989);
    if (!s) return;
    Speech(s);
    G8(0x3989) = 0;
}

static void ResultsSprites() { // 0x9BEE
    uint16_t x = uint16_t(0x88 + G16(0x397A));
    G16(0x42B8) = x;
    G16(0x42C8) = x;
    G16(0x42C0) = uint16_t(x + 0x20);
    G16(0x42D0) = uint16_t(x + 0x20);
    x = uint16_t(0x138 + G16(0x397C));
    G16(0x42D8) = x;
    G16(0x42E8) = x;
    G16(0x42E0) = uint16_t(x + 0x20);
    G16(0x42F0) = uint16_t(x + 0x20);
    x = uint16_t(0x88 + G16(0x397E));
    G16(0x42F8) = x;
    G16(0x4308) = x;
    G16(0x4300) = uint16_t(x + 0x20);
    G16(0x4310) = uint16_t(x + 0x20);
}

// The three bands slide by the per-cell-row scroll.
void ResultsVBlank() { // 0x9C44
    ReadMenuKeys();
    G8(0x395D) = 0;
    uint16_t a = G16(0x4CB6);
    auto rows = [&](uint16_t v, int n) {
        for (int i = 0; i < n; i++, a = uint16_t(a + 0x20)) {
            display::vram_w16(a, v);
            display::vram_w16(uint16_t(a + 2), v);
        }
    };
    rows(G16(0x397A), 10);
    rows(G16(0x397C), 9);
    rows(G16(0x397E), 9);
    FlushSpriteDma();
}

void RaceResults() { // 0x94A4
    CancelSpriteDma();
    TextScreenLayout();
    SortPlaces();
    PlacesToOrder();
    G16(0x4CB4) = 1;
    SetupVdp();
    display::reg(0x8B0A);
    ClearHScroll(0x100);
    ResetScreenState();
    LoadPicture(0x12, 3, 4);
    RunLoadList(0xA);
    LoadSpriteSet(0xA);
    G16(0x397A) = 0x100;
    G16(0x397C) = 0xFF00;
    G16(0x397E) = 0x100;
    ResultsText();
    ResultRow(0);
    ResultRow(1);
    ResultRow(2);
    TextFlushAll();
    G8(0x395D) = 0;
    FlushSpriteDma();
    vbl_mode = 0x12;
    FadeIn();
    ClearMenuKeys();
    G8(0x3988) = 0;
    G8(0x3989) = 0;
    do {
        ResultsAnim();
        ResultsSpeech();
        ResultsSprites();
        RequestSpriteDma();
        while (G8(0x3915)) host::frame();
    } while (!G8(0x394E));
    PlaySfx2();
    while (SfxBusyTick()) host::frame();
    FadeOut();
    vbl_mode = 0;
    display::reg(0x8B08);
    ClearHScroll(0x100);
    G16(0x4CB4) = 0;
    SetupVdp();
    Prize(0);
    if (G8(0x4ECE) == 2) Prize(1);
}

} // namespace game
