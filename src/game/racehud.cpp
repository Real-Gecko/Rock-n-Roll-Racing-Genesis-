// The race screen's panels: upgrade icons, the position markers, the
// lap/ammo indicators, the car palettes.
#include "game.hpp"

namespace game {

// The panel scroll: the two players' panels slide towards their targets.
static void PanelSlide(int p, int w) { // 0x55E6
    G16(0x4DE6 + w) = G16(0x4DDE + w);
    G16(0x4DEA + w) = G16(0x4DE2 + w);
    if (G8(0x41A4 + p) || G8(0x4F94 + p) || !G8(0x519E + p)) return;
    for (int k = 0; k < 2; k++) {
        U16 cur = G16(0x4DDE + k * 4 + w), dst = G16(0x4DEE + k * 4 + w);
        uint16_t c = cur, d = dst;
        if (c == d) continue;
        cur = uint16_t(c > d ? c - 2 : c + 2);
    }
}

void PanelTargets() { // 0x556C
    int i = G8(0x4F4E);
    G16(0x4DEE) = md::rd8(0x6A15 + i);
    int8_t dy = int8_t(md::rd8((G16(0x394C) ? 0x6A35 : 0x6A55) + i));
    G16(0x4DF2) = uint16_t(dy + G16(0x4DDC));
    i = G8(0x4F4F);
    G16(0x4DF0) = md::rd8(0x6A15 + i);
    G16(0x4DF4) = uint16_t(int8_t(md::rd8(0x6A55 + i)) + 0x9E);
    PanelSlide(0, 0);
    PanelSlide(1, 2);
}

// 0x394C: one player on the whole screen (one-player game, or the demo's
// second kind), else the screen is split.
void SetViewMode() { // 0x5660
    G16(0x394C) = 0;
    uint8_t m = G8(0x4ECE);
    if (m == 1 || (m != 2 && (attract & 2))) G16(0x394C) = 1;
}

void RequestSpriteDma2() { G8(0x3915) = 1; } // 0x5682

// The upgrade levels as stats (0x5104.. player 1, 0x5107.. player 2).
void UpgradeStats() { // 0x57A6
    G8(0x5105) = G8(0x516A + G8(0x5100) * 4);
    G8(0x5104) = G8(0x5152 + G8(0x50F8) * 4);
    int k = G8(0x50FC) * 4;
    uint16_t v = G8(0x5152 + k);
    if (k == 8) v = uint16_t((v + 1) >> 1);
    G8(0x5106) = uint8_t(v);
    G8(0x5108) = G8(0x516B + G8(0x5101) * 4);
    G8(0x5107) = G8(0x5153 + G8(0x50F9) * 4);
    k = G8(0x50FD) * 4;
    v = G8(0x5153 + k);
    if (k == 8) v = uint16_t((v + 1) >> 1);
    G8(0x5109) = uint8_t(v);
}

// The four cars' markers on the panel's track map.
static void MapMarker(int car, int off) { // 0x5874
    uint32_t a1 = GA(0x42B2) + 0x20 + off, a2 = a1 + 0x500;
    if (!G8(0x519E + car) || G8(0x4F56 + car) || !G8(0x51B0 + car)) {
        md::wr16(a1, 1);
        md::wr16(a2, 1);
        return;
    }
    uint16_t v = G8(0x4EFE + car);
    uint16_t x = uint16_t(((v & 7) + 1) * 8 + 0x80);
    md::wr16(a1 + 6, x);
    md::wr16(a2 + 6, x);
    uint16_t y = uint16_t((v & 0x38) + 0x88);
    md::wr16(a1, y);
    md::wr16(a2, uint16_t(y + 0x70));
    uint16_t t = md::rd16(0x58EE + car * 2);
    md::wr16(a1 + 4, t);
    md::wr16(a2 + 4, t);
}

static void MapMarkers() { // 0x581C
    if (demo_mode) return;
    uint16_t f = uint16_t((G16(0x4E2C) + 1) & 0xF);
    G16(0x4E2C) = f;
    int c = f >> 2;
    for (int k = 0; k < 4; k++) {
        MapMarker(c, k * 8);
        c = (c + 1) & 3;
    }
}

void PanelUpdate() { // 0x5792
    UpgradeStats();
    MapMarkers();
    WheelCycle();     // 0x653E
    AmmoUpdate();     // 0x5AF6
}

static void UpgradeIcon(uint16_t n, int off, uint16_t x, uint16_t y, bool second) { // 0x5AB0
    uint32_t a = GA(0x42B2) + off + (second ? 0x500 : 0);
    md::wr16(a + 6, x);
    md::wr16(a, y);
    md::wr16(a + 4, uint16_t((n * 4 + 0x5E0) | 0x8000));
    md::wr8(a + 2, 5);
}

void PanelSetup() { // 0x58FA
    if (demo_mode) return;
    ResToVram(0xB3, 0xBC00);
    ResToVram(0xC6, 0x9E20);
    UpgradeIcon(G8(0x50F8), 0x60, 0xD8, 0x88, false);
    UpgradeIcon(uint16_t(G8(0x5100) + 6), 0x68, 0xF8, 0x88, false);
    UpgradeIcon(G8(0x50FC), 0x70, 0x118, 0x88, false);
    uint32_t src = G16(0x394C) ? 0x59F0 : 0x5A30;
    for (int i = 0; i < 16; i++) G32(0x42B2 + 0x78 + i * 4) = md::rd32(src + i * 4);
    if (G16(0x394C)) return;
    UpgradeIcon(G8(0x50F9), 0x60, 0xD8, 0xF8, true);
    UpgradeIcon(uint16_t(G8(0x5101) + 6), 0x68, 0xF8, 0xF8, true);
    UpgradeIcon(G8(0x50FD), 0x70, 0x118, 0xF8, true);
    for (int i = 0; i < 16; i++) G32(0x42B2 + 0x578 + i * 4) = md::rd32(0x5A70 + i * 4);
}

// The ammo shown: starts at the race's allowance (-0x7BC0 = 0xFF0440).
void AmmoSetup() { // 0x5ADA
    uint8_t n = G8(-0x7BC0);
    G8(0x4EB6) = n;
    G8(0x4EB7) = n;
    G16(0x41FC) = uint16_t(n + 0x4A4);
    G16(0x41FE) = uint16_t(n + 0x4A4);
}

void AmmoUpdate() { // 0x5AF6
    uint8_t n = G8(0x51B0);
    if (int8_t(n) < int8_t(G8(0x4EB6))) {
        G8(0x4EB6) = n;
        G16(0x41FC) = uint16_t(n + 0x4A4);
    }
    n = G8(0x51B1);
    if (int8_t(n) < int8_t(G8(0x4EB7))) {
        G8(0x4EB7) = n;
        G16(0x41FE) = uint16_t(n + 0x4A4);
    }
}

// The four cars' shadows/labels in the race view (sprites from entry 0x3F).
void LabelSetup() { // 0x5B2C
    ResToVram(0xB4, 0xF700);
    for (int i = 0; i < 4; i++) {
        uint32_t o = 0x1F8 + i * 8;
        for (int base : {0x42B2, 0x47B2}) {
            G16(o + base + 6) = 1;
            G16(o + base) = 1;
            G16(o + base + 4) = 0x87B8;
            G8(o + base + 2) = 0xD;
        }
    }
}

void LabelUpdate() { // 0x5B70
    for (int car = 0; car < 4; car++) {
        uint32_t o = 0x1F8 + car * 8;
        if (G8(0x4F56 + car) || !G8(0x4F52 + car)) {
            G16(o + 0x42B2) = 1;
            G16(o + 0x47B2) = 1;
            continue;
        }
        G16(o + 0x42B8) = uint16_t(G16(0x4DF8 + car * 2) + 0x88);
        G16(o + 0x47B8) = uint16_t(G16(0x4E08 + car * 2) + 0x88);
        uint16_t y = uint16_t(G16(0x4E00 + car * 2) + G8(0x4D46 + car) + 0x9E - G8(0x4D4C + car));
        if (y >= 0x160 && y < 0x51) y = 1; // (never: kept as the original's test)
        G16(o + 0x42B2) = y;
        y = uint16_t(G16(0x4E10 + car * 2) + G8(0x4D46 + car) + 0x9E - G8(0x4D4C + car));
        G16(o + 0x47B2) = y;
    }
}

// The track map of the panel: 8 x 8 cells of 4 x 4 tiles from the map's
// cell types (0xFF0000), tiles from 0xFF8458 (-0x7BA8).
static void MapCells(uint32_t& dst, int row) { // 0x5D26
    for (int r = 0; r < 8; r++, row++) {
        uint16_t d1 = uint16_t(row << 4);
        for (int k = 0; k < 4; k++, d1 = uint16_t(d1 + 0x80)) {
            uint8_t type = md::rd8(0xFF0000 + d1);
            uint16_t t = uint16_t(md::rd8(0x5D5C + type) << 5);
            uint32_t src = GA(-0x7BA8) + t;
            for (int i = 0; i < 8; i++, dst += 4, src += 4) md::wr32(dst, md::rd32(src));
        }
    }
}

void PanelMapSetup() { // 0x5C2A
    if (demo_mode) return;
    ResLoad(0xB5, GA(-0x7BA8));
    G16(0x4E2C) = 0;
    uint32_t dst = GA(-0x2568);
    MapCells(dst, 0);   // 0x5D1E
    MapCells(dst, 0x20);
    SetDmaDesc(GA(0x77AC), 0xF800, GA(-0x2568), 0x400);
    RunDma(GA(0x77AC));
    for (int i = 0; i < 16; i++) G32(0x42B2 + 0x20 + i * 4) = md::rd32(0x5C9E + i * 4);
    for (int i = 0; i < 16; i++) G32(0x42B2 + 0x520 + i * 4) = md::rd32(0x5C9E + 0x40 + i * 4);
}

void LoadPanelFont() { ResToVram(0xB9, 0xD000); } // 0x5D74

void LoadPanelGfx() { // 0x5D82
    LoadPanelFont();
    ResToVram(0xB6, 0xBB80);
}

void PanelInit() { // 0x5D92
    UpgradeStats();
    PanelMapSetup();
    WheelCycleSetup(); // 0x65C6
    AmmoSetup();
}

// A car's 10 colours (palette line part) from the colour table 0x6776 into
// the palette at a4 + word 0x6AAE[slot]: mode 0 as is, 1 halved (shadow),
// 2 the fixed set 0x120.
void SetCarPalette(int mode, int slot) { // 0x5DAE (0x5DAC: mode 0)
    G16(0x3A56) = uint16_t(mode);
    uint32_t dst = GA(int16_t(md::rd16(0x6AAE + slot * 2)));
    uint16_t sel = mode == 2 ? 0x120 : uint16_t(G8(0x50F2 + slot) << 5);
    uint32_t src = 0x6776 + sel;
    auto w = [&](int i) { return U16{dst + i * 2}; };
    if (!(slot & 1)) {
        for (int i = 0; i < 6; i++) w(i) = md::rd16(src + i * 2);
        for (int i = 11; i < 16; i++) w(i) = md::rd16(src + i * 2);
        if (mode == 1)
            for (int i = 1; i <= 5; i++) w(i) = uint16_t(w(i) >> 1);
    } else {
        for (int i = 0; i < 5; i++) w(6 + i) = md::rd16(src + 2 + i * 2);
        if (mode == 1)
            for (int i = 6; i <= 10; i++) w(i) = uint16_t(w(i) >> 1);
    }
}

} // namespace game
