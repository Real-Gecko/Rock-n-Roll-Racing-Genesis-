// Things on the track (oil, mines, money, armour) as tiles of layer B:
// laid at the start and by the cars, picked up or run over. The start
// grid. Map coordinates here: x 0-0x17F (a quarter block), y 0-0x72.
#include "game.hpp"

#include "../host.hpp"

namespace game {

static uint32_t LayerB() { return GA(-0x2568); }

static int MapIndex(int x, int y) { return int16_t(0xC0 * int16_t(y)) + ((uint16_t(x) >> 2) << 1); } // 0xF08E

// The tile of the track at (x, y) into 0x421E; true for a thing on it
// (a layer B tile 0x3F6+ with bit 15).
static bool MapTileAt(int x, int y) { // 0xAF2C
    G16(0x3A5E) = uint16_t(x);
    G16(0x3A60) = uint16_t(y);
    if (uint16_t(y) >= 0x73 || uint16_t(x) >= 0x180) {
        G16(0x421E) = 1;
        return false;
    }
    uint16_t half = uint16_t((x & 3) << 1);
    G16(0x41EA) = half;
    int idx = MapIndex(x, y);
    uint16_t e = uint16_t((md::rd16(LayerB() + idx) & 0x7FF8) + half);
    if (e & 0x4000) {
        uint16_t t = md::rd16(GA(0x30D8) + (e & 0x3FFF));
        if (t & 0x8000) {
            t &= 0x7FF;
            if (t >= 0x3F6) {
                G16(0x421E) = t;
                return true;
            }
            G16(0x421E) = uint16_t(t | 0x8000);
            return false;
        }
    }
    e = uint16_t((md::rd16(GA(-0x7BA8) + idx) & 0x7FF8) + half);
    G16(0x421E) = md::rd16(G32(-0x7BAC) + e);
    return false;
}

// True when nothing can be laid at (x, y).
static bool Blocked(int x, int y) { // 0xAFF0
    G16(0x3A5E) = uint16_t(x);
    G16(0x3A60) = uint16_t(y);
    if (uint16_t(y) >= 0x73 || uint16_t(x) >= 0x180) return true;
    int d3 = x & 3;
    uint16_t half = uint16_t(d3 << 1);
    G16(0x41EA) = half;
    int idx = MapIndex(x, y);
    uint16_t a = md::rd16(GA(-0x7BA8) + idx);
    a = uint16_t(a << 1 | a >> 15);
    if (!(a & (1 << d3))) return true;
    uint16_t e = uint16_t(md::rd16(LayerB() + idx) + half);
    uint32_t t = G32(-0x7BAC);
    if (e & 0x4000) {
        e &= 0x3FFF;
        t = GA(0x30D8);
    }
    return md::rd16(t + e) & 0x8000;
}

// A changed tile queued for both views' planes (where they show it).
static void QueueTile(uint16_t tile, int x, int y) { // 0xEDE4
    G16(0x51E4) = tile;
    G16(0x51E0) = uint16_t(x);
    G16(0x51E2) = uint16_t(y);
    struct V {
        int col, row;
        bool fixed;
    };
    for (V v : {V{0x3A8C, 0x3A8E, false}, V{0x3A90, 0x3A92, true}}) {
        uint16_t dx = uint16_t(x - G16(v.col));
        if (dx >= 0x2C) continue;
        G16(0x41EA) = dx;
        uint16_t dy = uint16_t(y - G16(v.row));
        if (dy >= 0x1E) continue;
        G16(0x41EC) = dy;
        int n = G16(0x528E);
        if (n == 0x20) continue;
        uint16_t a = uint16_t((((G16(v.col) & G16(0x3A76)) + dx) & G16(0x3A76)) * 2 + (v.fixed ? 0xA000 : G16(0x4CC0)));
        G16(0x41EA) = a; // the column's address, kept there too
        a = uint16_t(a + (((G16(v.row) + dy) & G16(0x3A7A)) << G16(0x3A84)));
        G16(0x5290 + n * 2) = a;
        G16(0x52D0 + n * 2) = G16(0x51E4);
        G16(0x528E) = uint16_t(n + 1);
    }
}

// The block of layer B at idx gets its own copy in RAM (0x30D8 + 0x51CE).
static void OwnBlock(int idx) { // 0xEF68
    uint32_t b = LayerB() + idx;
    uint16_t t = uint16_t(md::rd16(b) & 0x3FF8);
    uint32_t src = G32(-0x7BAC) + t;
    uint16_t d2 = G16(0x51CE);
    for (int i = 0; i < 4; i++) G16(0x30D8 + d2 + i * 2) = md::rd16(src + i * 2);
    md::wr16(b, uint16_t((md::rd16(b) & 0x8007) | d2 | 0x4000));
    G16(0x51CE) = uint16_t(d2 + 8);
}

static uint32_t RamTile(int x, int y) {
    G16(0x3A52) = uint16_t((x & 3) << 1);
    int idx = MapIndex(x, y);
    return GA(0x30D8) + (md::rd16(LayerB() + idx) & 0x3FF8) + G16(0x3A52);
}

static void SetTile(uint16_t tile, int x, int y) { // 0xEFB8
    md::wr16(RamTile(x, y), tile);
    QueueTile(tile, x, y);
}

static void ClearTile(int x, int y) { // 0xEF36
    md::wr16(RamTile(x, y), 0);
    QueueTile(0, x, y);
}

// Removes the two-tile thing at (x, y).
static void ClearThing(int x, int y) { // 0xEEEE
    G16(0x51D8) = uint16_t(x);
    G16(0x51DA) = uint16_t(y);
    if (!(md::rd16(RamTile(x, y)) & 1)) G16(0x51D8) = uint16_t(G16(0x51D8) - 1);
    x = G16(0x51D8);
    ClearTile(x, y);
    ClearTile(x + 1, y);
}

// Lays thing `type` (0 oil, 4 mine, 8 money, 12 armour) at (x, y);
// false when the place is taken.
static bool LayThing(int type, int x, int y) { // 0xEFEC
    G16(0x51D2) = uint16_t(type);
    G16(0x51D8) = uint16_t(x);
    G16(0x51DA) = uint16_t(y);
    if (Blocked(x, y) || Blocked(x + 1, y)) return false;
    if (((x + 1) & 3) == 0) {
        int idx = MapIndex(x + 1, y);
        if (!(md::rd16(LayerB() + idx) & 0x4000)) OwnBlock(idx);
    }
    int idx = MapIndex(G16(0x51D8), G16(0x51DA));
    if (!(md::rd16(LayerB() + idx) & 0x4000)) OwnBlock(idx);
    uint16_t left = md::rd16(0xF07E + type), right = md::rd16(0xF080 + type);
    SetTile(right, G16(0x51D8) + 1, G16(0x51DA));
    SetTile(left, G16(0x51D8), G16(0x51DA));
    return true;
}

static void LayRandom() { // 0xE81C
    for (;;) {
        G16(0x5318) = uint16_t(G16(0x5318) - 1);
        if (int16_t(G16(0x5318)) < 0) return;
        int x, y;
        do {
            do x = Random() & 0x1FF; while (x >= 0x180);
            do y = Random() & 0x7F; while (y >= 0x73);
        } while (!LayThing(G16(0x531A), x, y));
    }
}

// Things scattered on the track by difficulty and planet.
void RaceSetup2() { // 0xE7A4
    if (demo_mode) return;
    int d1 = 0, d2 = 3;
    if (!G8(0x39D1)) {
        d1 = G8(0x390F) * 8 + G8(0x395E);
        d2 = md::rd8(0xE7EC + d1);
    }
    d1 = md::rd8(0xE808 + d2);
    for (d2 = 0; d2 < 4; d2++, d1++) {
        G16(0x5318) = md::rd8(0xE808 + d1);
        G16(0x531A) = md::rd8(0xE804 + d2);
        LayRandom();
    }
}

// --- a car on the track's things ------------------------------------------

static bool Hit(int car, bool hit) { // 0xE914
    if (hit) return true;
    if (!G8(0x4F56 + car)) return false;
    return (G16(0x421E) & 0x7FF) != 1;
}

// Drops oil (0x517A) or a mine (0x5172) behind the car.
static void Drops(int car) { // 0xEC9A
    U8 imm = G8(0x4F8C + car);
    if (imm) imm = uint8_t(imm - 1);
    U8 cool = G8(0x511A + car);
    bool busy = false;
    if (cool) {
        cool = uint8_t(cool - 1);
        busy = cool != 0;
    }
    auto lay = [&](int type) {
        int x = G16(0x51D4), y = G16(0x51D6);
        return LayThing(type, x, y) || LayThing(type, x + 1, y) || LayThing(type, x - 1, y);
    };
    if (!busy && G8(0x517A + car)) {
        if (!G8(0x515A + car)) {
            ShowMessage(8, car);
        } else if (lay(0)) {
            car = G8(0x4EA1);
            G8(0x515A + car) = uint8_t(G8(0x515A + car) - 1);
            G8(0x511A + car) = 2;
            PlaySfx(0x10);
            G8(0x4F8C + car) = 0x14;
            return;
        }
    }
    car = G8(0x4EA1);
    if (G8(0x5116 + car)) {
        G8(0x5116 + car) = uint8_t(G8(0x5116 + car) - 1);
        return;
    }
    if (!G8(0x5172 + car)) return;
    if (!G8(0x5152 + car)) {
        ShowMessage(8, car);
        return;
    }
    if (!lay(4)) return;
    car = G8(0x4EA1);
    G8(0x5152 + car) = uint8_t(G8(0x5152 + car) - 1);
    G8(0x5116 + car) = 3;
    PlaySfx(7);
    G8(0x4F8C + car) = 0x14;
}

static void Touch(int car) { // 0xEA7A
    if (G8(0x4F56 + car)) {
        G8(0x4F5A + car) = 1;
        return;
    }
    uint16_t t = G16(0x421E);
    int x = G16(0x51D4), y = G16(0x51D6);
    if (t == 0x3F7 || t == 0x3F8) {
        // Oil: a slide.
        uint8_t c = G8(0x50C6 + car);
        if (G8(0x4F8C + car) || G8(0x4F52 + car) || c == 1 || c == 0) return Drops(car);
        if (G8(0x41DE + car) < 0xA || G8(0x5314 + car)) return;
        uint8_t d;
        if (G8(0x4F90 + car)) {
            G8(0x4F90 + car) = uint8_t(G8(0x4F90 + car) + 2);
            d = G8(0x5310 + car);
        } else {
            G8(0x4F90 + car) = 0xA;
            G8(0x4200 + car) = uint8_t(G8(0x4200 + car) - 2);
            d = (Random() & 2) ? 2 : 0;
            G8(0x5310 + car) = d;
        }
        G8(0x4F4E + car) = uint8_t((G8(0x4F4E + car) + d - 1) & 0x1F);
        return;
    }
    if (t == 0x3F9 || t == 0x3FA) {
        // A mine.
        if (G8(0x4F8C + car) || G8(0x4F52 + car)) return Drops(car);
        G8(0x4F4A + car) = uint8_t(G8(0x4F4A + car) + 0xA);
        PlaySfx(0xB);
        MineBlast(car);
        car = G8(0x4EA1);
        int8_t d = int8_t(G8(0x519E + car) - 2);
        if (d <= 0) {
            G8(0x4F98 + car) = 1;
            d = 0;
        }
        G8(0x519E + car) = uint8_t(d);
        if (!d) SpeechFor(G8(0x38F4 + G8(0x4EA1)), G8(0x4EA1), 2);
        ClearThing(G16(0x51D4), G16(0x51D6));
        return;
    }
    if (t == 0x3FB || t == 0x3FC) {
        // Money.
        Sfx(7, car);
        if (car < 2) {
            uint32_t m = G32(0x50DA + car * 4);
            uint32_t r = 0;
            int c = 0;
            for (int i = 0; i < 4; i++) {
                int da = (m >> (i * 8)) & 0xFF, db = (0x1000u >> (i * 8)) & 0xFF;
                int lo = (da & 0xF) + (db & 0xF) + c, hi = (da >> 4) + (db >> 4);
                if (lo > 9) lo -= 10, hi++;
                c = hi > 9;
                if (c) hi -= 10;
                r |= uint32_t((hi << 4 | lo) << (i * 8));
            }
            G32(0x3A4A) = 0x1000;
            G32(0x50DA + car * 4) = r;
            ShowMessage(3, car);
        }
        ClearThing(x, y);
        return;
    }
    if (t == 0x3FD || t == 0x3FE) {
        // Armour repair.
        Sfx(7, car);
        G8(0x519E + car) = uint8_t((G8(0x50D2 + car) << 1) + 6);
        if (car < 2) ShowMessage(4, car);
        ClearThing(x, y);
        return;
    }
    Drops(car);
}

static void Surface(int car) { // 0xE94A
    G8(0x4EA1) = uint8_t(car);
    if (!G8(0x4F56 + car)) {
        if (G8(0x4EF2 + car) || !G8(0x519E + car) || !G8(0x51B0 + car)) return;
        if (uint8_t(G8(0x4D46 + car) - G8(0x4D4C + car)) >= 0x11) return;
    }
    int d2 = G8(0x4F56 + car) ? 8 : 0;
    if (!G16(0x394C)) d2 += 0x38;
    G16(0x3A52) = uint16_t(d2);
    G16(0x3A58) = G8(0x4D4C + car);
    G16(0x51D4) = uint16_t((uint16_t(G16(0x4224 + car * 4) * 2 + 0x88 + 0x158)) >> 3);
    G16(0x51D6) = uint16_t(uint16_t(G16(0x423C + car * 4) + G16(0x4DDC) - G16(0x3A58) + G16(0x3A52) + 0x100) >> 3);
    auto at = [&] { return MapTileAt(G16(0x51D4), G16(0x51D6)); };
    if (Hit(car, at())) return Touch(car);
    G16(0x51D4) = uint16_t(G16(0x51D4) - 1);
    if (Hit(car, at())) return Touch(car);
    G16(0x51D4) = uint16_t(G16(0x51D4) + 2);
    if (Hit(car, at())) return Touch(car);
    G16(0x51D4) = uint16_t(G16(0x51D4) - 1);
    G16(0x51D6) = uint16_t(G16(0x51D6) - 1);
    if (at()) return Touch(car);
    G16(0x51D6) = uint16_t(G16(0x51D6) + 2);
    if (at()) return Touch(car);
    G16(0x51D6) = uint16_t(G16(0x51D6) - 1);
    Drops(car);
}

static void Nitro(int car) { // 0xE89E
    car = G8(0x4EA1);
    if (!G8(0x519E + car) || !G8(0x51B0 + car)) return;
    if (G8(0x511E + car)) {
        G8(0x511E + car) = uint8_t(G8(0x511E + car) - 1);
        return;
    }
    if (!G8(0x518A + car)) return;
    if (!G8(0x516A + car)) {
        ShowMessage(8, car);
        return;
    }
    G8(0x516A + car) = uint8_t(G8(0x516A + car) - 1);
    G8(0x511E + car) = 0x14;
    PlaySfx(4);
}

void CarsAfterMove() { // 0xE85E
    if (G8(0x4EC0)) return;
    for (int car = 0; car < 4; car++) {
        Surface(car);
        Nitro(car);
        CarTrackFeatures(G8(0x4EA1));
    }
}

// --- the start grid --------------------------------------------------------

static uint32_t Pos(uint8_t cell, int sub) { return uint32_t(uint16_t((cell << 3) - sub)) << 16; }

// The cars of the mask (bit = car) at the start cell (-0x7BBE), facing
// the start direction (-0x7BBD).
void StartGrid(uint8_t mask) { // 0xF09C
    G8(0x39EA) = mask;
    auto in = [&](int car) { return (mask >> md::rd8(0xF42E + car)) & 1; };
    uint8_t start = G8(-0x7BBE);
    for (int car = 3; car >= 0; car--) {
        if (!in(car)) continue;
        G8(0x4F88 + car) = start;
        G8(0x4EFE + car) = start;
        G8(0x4F78 + car) = 0;
    }
    G8(0x4E60) = start & 7;
    G8(0x4E61) = uint8_t(start >> 3);
    uint8_t type = md::rd8(0xFF0000 + start * 16);
    G8(0x4E66) = uint8_t(type == 0x15 || type == 0x16 ? type - 0x15 : type - 4);
    for (int car = 3; car >= 0; car--)
        if (in(car)) G8(0x4F02 + car) = type;
    G8(0x4E62) = uint8_t(G8(0x4E60) * 12);
    G8(0x4E63) = uint8_t(G8(0x4E61) * 12);
    int d2 = uint8_t(((G8(0x4E66) << 2) + G8(-0x7BBD)) * 2 - 2);
    for (int view = 0; view < 2; view++) {
        G8(0x4E64) = uint8_t(G8(0x4E62) - G8(0x4E63) + md::rd8(0xF3EE + view + d2));
        G8(0x4E65) = uint8_t(uint8_t(G8(0x4E62) + G8(0x4E63)) >> 1) + md::rd8(0xF3FE + view + d2);
        uint8_t gx = uint8_t(0x55 + G8(0x4E64));
        G8(0x41E2 + view) = gx;
        if (mask & (1 << view)) G32(0x4224 + view * 4) = Pos(gx, 0xA0);
        uint8_t gy = uint8_t(3 + G8(0x4E65));
        G8(0x41E4 + view) = gy;
        if (mask & (1 << view)) G32(0x423C + view * 4) = Pos(gy, 0x118);
        if (mask & (4 << view)) {
            G32(0x422C + view * 4) = Pos(uint8_t(G8(0x41E2 + view) + md::rd8(0xF40E + view + d2)), 0xA0);
            G32(0x4244 + view * 4) = Pos(uint8_t(G8(0x41E4 + view) + md::rd8(0xF41E + view + d2)), 0x118);
        }
    }
    if (G16(0x394C) && (mask & 1)) G8(0x41E4) = uint8_t(G8(0x41E4) - 7);
    for (int car = 0; car < 4; car++) {
        if (!(mask & (1 << car))) continue;
        int k = car & 1;
        uint8_t dir = md::rd8(0xF3CE + d2 + k);
        G8(0x4F4E + car) = dir;
        G8(0x4D50 + car) = dir;
        G8(0x50E6 + car) = md::rd8(0xF3DE + d2 + k);
    }
    for (int car = 3; car >= 0; car--) {
        if (!in(car)) continue;
        G32(0x4F26 + car * 4) = G32(0x4224 + car * 4);
        G32(0x4F36 + car * 4) = G32(0x423C + car * 4);
    }
    for (int car = 0; car < 4; car++) {
        if (!in(car)) continue;
        uint8_t v = uint8_t(md::rd8(0xF3CA + (G8(0x4F4E + car) >> 3)) + G8(0x4F84 + car));
        G8(0x4F7C + car) = v;
        G8(0x4F80 + car) = v;
        G8(0x4F9C + car) = v;
    }
}

} // namespace game
