// The track view: the cars' movement, the cameras, and the two scrolling
// planes of each view kept filled from the block maps as the camera moves.
//
// The block maps (built by 0x1A400, translated by TrackTiles): 96 x 115
// words each, layer A at 0xFF0458 (-0x7BA8), layer B at 0xFF5A98
// (-0x2568); an entry is a block: 4 tiles in a row (32 x 8 pixels), from
// the planet's block table (-0x7BAC) or, with bit 14, from RAM at a4 +
// 0x30D8. Columns are built 2 cells wide x 32 rows, rows 44 cells wide x
// 2 rows, in buffers at a4 + 0x3AE4.. and written to the planes at VBlank.
#include "game.hpp"

#include "../display.hpp"

namespace game {

// --- the cars move ---------------------------------------------------------

// Drives a wrecked car back to its respawn point (0x4F26/0x4F36).
static void Homing(int car) { // 0x9E7C
    int l = car * 4;
    if (G16(0x4F26 + l) == G16(0x4224 + l) && G16(0x4F36 + l) == G16(0x423C + l)) {
        G8(0x4200 + car) = 0;
        G8(0x4204 + car) = 0;
        G8(0x41A4 + car) = 0;
        G8(0x5192 + car) = 4;
        G8(0x4F4A + car) = 0;
        return;
    }
    auto speed = [](int16_t d, int16_t lim) -> uint8_t {
        if (d == 0) return 0;
        if (d > 0) return uint16_t(d) < uint16_t(lim) ? uint8_t(d * 4) : 0x40;
        return uint16_t(d) >= uint16_t(-lim) ? uint8_t(-((-d) * 4)) : 0xC0;
    };
    G8(0x4200 + car) = speed(int16_t(G16(0x4F26 + l) - G16(0x4224 + l)), 0x10);
    G8(0x4204 + car) = speed(int16_t(G16(0x4F36 + l) - G16(0x423C + l)), 8);
    G8(0x4F4A + car) = 0;
}

// Position += velocity (0x41C4/0x41C8 the step, kept for the camera).
static bool Integrate(int car) { // 0x9D70
    if (G8(0x41A4 + car)) Homing(car);
    else if (!G8(0x519E + car)) return false;
    int32_t vx = int16_t(uint16_t(G8(0x4200 + car)) << 8);
    G32(0x41C4) = uint32_t(vx << 6);
    int32_t vy = int16_t(uint16_t(G8(0x4204 + car)) << 8);
    G32(0x41C8) = uint32_t(vy << 5);
    int l = car * 4;
    G32(0x4224 + l) = G32(0x4224 + l) + G32(0x41C4);
    G32(0x423C + l) = G32(0x423C + l) + G32(0x41C8);
    return true;
}

// The camera of the player's view follows the car and the panel's slide.
static void Camera(int car) { // 0x9E0A
    if (!G8(0x41A4 + car) && !G8(0x519E + car)) return;
    int w = car * 2, l = car * 4;
    uint32_t d2 = G32(0x41C4) << 1;
    G32(0x41C4) = d2;
    uint32_t d0 = uint32_t(uint16_t(G16(0x4DE6 + w) - G16(0x4DDE + w))) << 16;
    G32(0x3A94 + l) = G32(0x3A94 + l) + d0 + d2;
    d0 = uint32_t(uint16_t(G16(0x4DEA + w) - G16(0x4DE2 + w))) << 16;
    G32(0x3A9C + l) = G32(0x3A9C + l) + d0 + G32(0x41C8);
}

void CarsStep() { // 0x9D24
    for (int car = 0; car < 4; car++) {
        if (G8(0x4F94 + car)) continue;
        bool moved = Integrate(car);
        (void)moved;
        if (car < 2) Camera(car);
    }
}

// The block maps through the planet's tile translation (-0x7BB0).
void TrackTiles() { // 0xA14C
    uint32_t a = GA(-0x7BA8), b = GA(-0x2568), t = G32(-0x7BB0);
    for (int i = 0; i < 0x2B20; i++, a += 2, b += 2) {
        md::wr16(a, md::rd16(t + int16_t(md::rd16(a))));
        md::wr16(b, md::rd16(t + int16_t(md::rd16(b))));
    }
}

// --- the plane streaming ---------------------------------------------------

// VRAM copy as 0x852: bytes / 4 longs (one word first when bit 1 is set),
// at the current address step.
static void VramWrite(uint16_t vram, uint32_t src, uint16_t bytes) { // 0x852
    int step = display::cfg.autoinc;
    auto put = [&](uint16_t v) {
        display::vram_w16(vram, v);
        vram = uint16_t(vram + step);
    };
    if (bytes & 2) {
        put(md::rd16(src));
        src += 2;
    }
    uint32_t longs = uint16_t(bytes >> 2);
    if (longs == 0) longs = 0x10000; // dbra from -1
    for (uint32_t i = 0; i < longs; i++, src += 4) {
        put(md::rd16(src));
        put(md::rd16(src + 2));
    }
}

struct View {
    int col, row;             // a4 offsets: map position (cells, even)
    int cam_x, cam_y;         // the camera (long, high word used)
    int old_x, old_y;         // the last streamed camera words
    int flags, col_bit, row_bit;
    int start_x, start_y;     // the start position bytes
    int a_col, b_col, a_row, b_row;   // buffer offsets from 0x3AE4
    int col_addr, col_wrap, col_len, col_rest; // column A: plane address, top, lengths
    int row_addr, row_wrap, row_len, row_rest;
    int bcol_addr, bcol_wrap, brow_addr, brow_wrap;
    bool fixed;               // planes at 0x8000/0xA000 (else 0x4CBC/0x4CC0)
    uint16_t PlaneA() const { return fixed ? 0x8000 : G16(0x4CBC); }
    uint16_t PlaneB() const { return fixed ? 0xA000 : G16(0x4CC0); }
};

static const View kViews[2] = {
    {0x3A8C, 0x3A8E, 0x3A94, 0x3A9C, 0x3AA4, 0x3AA6, 0x3A88, 1, 2, 0x41E2, 0x41E4,
     0x0, 0x40, 0x100, 0x158,
     0x3AB4, 0x3AB6, 0x3AB8, 0x3ABA, 0x3ABC, 0x3ABE, 0x3AC0, 0x3AC2, 0x3AC4, 0x3AC6, 0x3AC8, 0x3ACA, false},
    {0x3A90, 0x3A92, 0x3A98, 0x3AA0, 0x3AA8, 0x3AAA, 0x3A8A, 3, 4, 0x41E3, 0x41E5,
     0x80, 0xC0, 0x1B0, 0x208,
     0x3ACC, 0x3ACE, 0x3AD0, 0x3AD2, 0x3AD4, 0x3AD6, 0x3AD8, 0x3ADA, 0x3ADC, 0x3ADE, 0x3AE0, 0x3AE2, true},
};

constexpr int kBuf = 0x3AE4;      // buffer origin
constexpr int kBufStep = 0x260;   // the next column / row buffer

static uint16_t Block(uint32_t table, uint16_t e, int k) { return md::rd16(table + e + k * 2); }

// Out of the map: the planet's filler blocks (-0x7BB0 + 4/6 or 8/10).
static uint16_t Filler(int k) {
    uint32_t t = G32(-0x7BB0);
    return md::rd16(t + ((G16(0x3A60) & 1) ? 8 + k * 2 : 4 + k * 2));
}

// One map entry's block: its table and index.
static uint32_t BlockSource(uint32_t layer, uint32_t off, uint16_t& e, uint16_t mask) {
    e = uint16_t(md::rd16(layer + off) & 0x7FF8);
    if (e & 0x4000) {
        e = uint16_t(e & mask);
        return GA(0x30D8);
    }
    return G32(-0x7BAC);
}

// The plane entry the streaming puts at map cell (cx, cy) of layer A (0)
// or B (1): for the port's race view, drawn straight from the maps.
uint16_t MapCell(int layer, int cx, int cy) {
    int k = cx & 3;
    if (uint16_t(cx) >= 0x180 || uint16_t(cy) >= 0x72) return Block(G32(-0x7BAC), uint16_t(Filler(cy & 1) & 0x7FF8), k);
    uint16_t e;
    uint32_t t = BlockSource(GA(layer ? -0x2568 : -0x7BA8), uint32_t(cy * 0xC0 + (cx >> 2) * 2), e, 0x3FF8);
    return Block(t, e, k);
}

// Two blocks (two map rows) of a column into the four column buffers.
static void BlockColumn(uint32_t layer, int bx, int by) { // 0xA278
    int o = G16(0x3A54);
    uint32_t tiles = G32(-0x7BAC);
    auto put = [&](uint32_t t, uint16_t e, int at) {
        G16(kBuf + o + at) = Block(t, e, 0);
        G16(0x3D44 + o + at) = Block(t, e, 1);
        G16(0x3FA4 + o + at) = Block(t, e, 2);
        G16(0x40A4 + o + at) = Block(t, e, 3);
    };
    if (uint16_t(bx) >= 0xC0 || uint16_t(by) >= 0x39) {
        put(tiles, uint16_t(Filler(0) & 0x7FF8), 0);
        put(tiles, uint16_t(Filler(1) & 0x7FF8), 2);
        return;
    }
    uint32_t off = uint32_t(by * 2 * 0xC0) + (bx & 0xFFFE);
    uint16_t e;
    uint32_t t = BlockSource(layer, off, e, 0x3FF8);
    put(t, e, 0);
    t = BlockSource(layer, off + 0xC0, e, 0x3FF8);
    put(t, e, 2);
}

static void BuildColumn(uint32_t layer, int bx, int by) { // 0xA252
    bx = int16_t(bx) >> 1;
    by = int16_t(by) >> 1;
    G16(0x3A56) = 0x10;
    do {
        BlockColumn(layer, bx, by++);
        G16(0x3A54) = uint16_t(G16(0x3A54) + 4);
    } while (--G16(0x3A56));
}

// Half a block (2 tiles) for each of two map rows into the row buffers.
static void BlockRow(uint32_t layer, int bx, int by) { // 0xA4AE
    int o = G16(0x3A54);
    uint32_t tiles = G32(-0x7BAC);
    int half = (bx & 1) ? 4 : 0;
    G16(0x41EA) = uint16_t(half);
    auto put = [&](int buf, uint32_t t, uint16_t e) {
        G16(buf + o) = md::rd16(t + e);
        G16(buf + o + 2) = md::rd16(t + e + 2);
    };
    if (uint16_t(bx) >= 0xC0 || uint16_t(by) >= 0x39) {
        put(kBuf, tiles, uint16_t((Filler(0) & 0x7FF8) + half));
        put(0x3D44, tiles, uint16_t((Filler(1) & 0x7FF8) + half));
        return;
    }
    uint32_t off = uint32_t(by * 2 * 0xC0) + ((bx >> 1) << 1);
    auto src = [&](uint32_t at, uint16_t& e) -> uint32_t {
        e = uint16_t((md::rd16(layer + at) & 0x7FF8) + half);
        if (e & 0x4000) {
            e &= 0x3FFF;
            return GA(0x30D8);
        }
        return G32(-0x7BAC);
    };
    uint16_t e;
    uint32_t t = src(off, e);
    put(kBuf, t, e);
    t = src(off + 0xC0, e);
    put(0x3D44, t, e);
}

static void BuildRow(uint32_t layer, int bx, int by) { // 0xA48A
    bx = int16_t(bx) >> 1;
    by = int16_t(by) >> 1;
    for (int i = 0; i < 22; i++, bx++) {
        BlockRow(layer, bx, by);
        G16(0x3A54) = uint16_t(G16(0x3A54) + 4);
    }
}

// A column (layer A) at plane column d0 of the view, map (bx, by).
static void ColumnA(const View& v, int d0, int bx, int by) { // 0xA1F0 / 0xAB3E
    G16(0x3A54) = uint16_t(v.a_col);
    BuildColumn(GA(-0x7BA8), bx, by);
    uint16_t top = uint16_t((((d0 + G16(v.col)) & G16(0x3A76)) * 2) + v.PlaneA());
    G16(v.col_wrap) = top;
    uint16_t r = uint16_t(by & G16(0x3A7A));
    G16(v.col_addr) = uint16_t((r << G16(0x3A84)) + top);
    uint16_t h2 = uint16_t(G16(0x3A78) * 2);
    G16(v.col_len) = uint16_t(h2 - r * 2);
    G16(v.col_rest) = uint16_t(h2 - G16(v.col_len));
}

static void ColumnB(const View& v, int d0, int bx, int by) { // 0xA71C / 0xAD56
    G16(0x3A54) = uint16_t(v.b_col);
    BuildColumn(GA(-0x2568), bx, by);
    uint16_t top = uint16_t((((d0 + G16(v.col)) & G16(0x3A76)) * 2) + v.PlaneB());
    G16(v.bcol_wrap) = top;
    G16(v.bcol_addr) = uint16_t(((by & G16(0x3A7A)) << G16(0x3A84)) + top);
}

static void RowA(const View& v, int d0, int bx, int by_rows) { // 0xA40A / 0xABA0
    G16(0x3A54) = uint16_t(v.a_row);
    BuildRow(GA(-0x7BA8), bx, by_rows);
    uint16_t base = v.PlaneA();
    G16(v.row_wrap) = base;
    uint16_t c = uint16_t(bx & G16(0x3A76));
    G16(v.row_addr) = uint16_t(c * 2 + base);
    uint16_t off = uint16_t(((d0 + G16(v.row)) & G16(0x3A7A)) << G16(0x3A84));
    G16(v.row_addr) = uint16_t(G16(v.row_addr) + off);
    G16(v.row_wrap) = uint16_t(G16(v.row_wrap) + off);
    uint16_t left = uint16_t(G16(0x3A74) - c);
    if (left < 0x2C) {
        G16(v.row_len) = uint16_t(left * 2);
        G16(v.row_rest) = uint16_t(0x58 - left * 2);
    } else {
        G16(v.row_len) = 0x58;
        G16(v.row_rest) = 0;
    }
}

static void RowB(const View& v, int d0, int bx, int by_rows) { // 0xA768 / 0xADA2
    G16(0x3A54) = uint16_t(v.b_row);
    BuildRow(GA(-0x2568), bx, by_rows);
    uint16_t base = v.PlaneB();
    G16(v.brow_wrap) = base;
    G16(v.brow_addr) = uint16_t((bx & G16(0x3A76)) * 2 + base);
    uint16_t off = uint16_t(((d0 + G16(v.row)) & G16(0x3A7A)) << G16(0x3A84));
    G16(v.brow_addr) = uint16_t(G16(v.brow_addr) + off);
    G16(v.brow_wrap) = uint16_t(G16(v.brow_wrap) + off);
}

// The four column buffers down the plane (address step = a row).
static void UploadColumns(const View& v, int buf, int addr, int wrap) { // 0xA5E6 / 0xA7BC ...
    display::reg(uint16_t(0x8F00 | ((G16(0x3A74) * 2) & 0xFF)));
    static const int kCol[4] = {0, kBufStep, kBufStep * 2, kBufStep * 2 + 0x100};
    for (int k = 0; k < 4; k++) {
        uint32_t src = GA(kBuf + buf + kCol[k]);
        VramWrite(uint16_t(G16(addr) + k * 2), src, G16(v.col_len));
        if (G16(v.col_rest))
            VramWrite(uint16_t(G16(wrap) + k * 2), src + G16(v.col_len), G16(v.col_rest));
    }
    display::reg(0x8F02);
}

static void UploadRows(const View& v, int buf, int addr, int wrap) { // 0xA6B6 / 0xA88C ...
    for (int k = 0; k < 2; k++) {
        uint32_t src = GA(kBuf + buf + k * kBufStep);
        uint16_t down = uint16_t(k * G16(0x3A74) * 2);
        VramWrite(uint16_t(G16(addr) + down), src, G16(v.row_len));
        if (G16(v.row_rest))
            VramWrite(uint16_t(G16(wrap) + down), src + G16(v.row_len), G16(v.row_rest));
    }
}

static void FlagSet(const View& v, int bit) { G8(v.flags + 1) |= uint8_t(1 << bit); } // 0x9F78 / 0xA8F2

static void StreamRight(const View& v) { // 0xA008
    G16(v.col) = uint16_t(G16(v.col) + 4);
    int bx = G16(v.col) + 0x28, by = G16(v.row);
    if (!(G16(v.cam_y) & 8)) by -= 2;
    ColumnA(v, 0x28, bx, by);
    ColumnB(v, 0x28, bx, by);
    FlagSet(v, v.col_bit);
}

static void StreamLeft(const View& v) { // 0xA03E
    G16(v.col) = uint16_t(G16(v.col) - 4);
    int bx = G16(v.col), by = G16(v.row);
    if (!(G16(v.cam_y) & 8)) by -= 2;
    ColumnA(v, 0, bx, by);
    ColumnB(v, 0, bx, by);
    FlagSet(v, v.col_bit);
}

static void StreamRow(const View& v, int d0, int by) {
    int bx = G16(v.col);
    RowA(v, d0, bx, by);
    RowB(v, d0, bx, by);
    FlagSet(v, v.row_bit);
}

static void StreamDown(const View& v) { // 0xA06E
    uint16_t y = G16(v.cam_y);
    G16(v.row) = uint16_t((int16_t(y) >> 3) & 0xFFFE);
    if (y & 8) StreamRow(v, 0x1E, G16(v.row) + 0x1E);
    else if (uint16_t(y - G16(v.old_y)) >= 9) StreamRow(v, 0x1C, G16(v.row) + 0x1C);
}

static void StreamUp(const View& v) { // 0xA0E0
    uint16_t y = G16(v.cam_y);
    G16(v.row) = uint16_t((int16_t(y) >> 3) & 0xFFFE);
    if (!(y & 8)) StreamRow(v, -2, G16(v.row) - 2);
    else if (uint16_t(G16(v.old_y) - y) >= 9) StreamRow(v, 0, G16(v.row));
}

static void Stream(const View& v) { // 0x9FC4 / 0xA93E
    int16_t d = int16_t((G16(v.cam_y) & 0xFFF8) - (G16(v.old_y) & 0xFFF8));
    if (d < 0) StreamUp(v);
    else if (d > 0) StreamDown(v);
    d = int16_t((G16(v.cam_x) & 0xFFE0) - (G16(v.old_x) & 0xFFE0));
    if (d < 0) StreamLeft(v);
    else if (d > 0) StreamRight(v);
}

void MapStream1() { Stream(kViews[0]); } // 0x9FC4
void MapStream2() { Stream(kViews[1]); } // 0xA93E

// VBlank: the view's scroll values and the streamed parts to VRAM.
static void Upload(const View& v, int scroll_x, int scroll_y, int sx2, int sy2) { // 0x9F7E / 0xA8F8
    uint16_t x = G16(v.cam_x);
    G16(v.old_x) = x;
    G16(scroll_x) = uint16_t(-x);
    uint16_t y = G16(v.cam_y);
    G16(v.old_y) = y;
    G16(scroll_y) = y;
    (void)sx2;
    (void)sy2;
    uint8_t f = uint8_t(G16(v.flags));
    if (!f) return;
    if (f & (1 << v.col_bit)) {
        UploadColumns(v, v.a_col, v.col_addr, v.col_wrap);
        UploadColumns(v, v.b_col, v.bcol_addr, v.bcol_wrap);
    }
    if (f & (1 << v.row_bit)) {
        UploadRows(v, v.a_row, v.row_addr, v.row_wrap);
        UploadRows(v, v.b_row, v.brow_addr, v.brow_wrap);
    }
    G16(v.flags) = 0;
}

void MapUpload1() { Upload(kViews[0], 0x3AAC, 0x3AAE, 0, 0); } // 0x9F7E
void MapUpload2() { Upload(kViews[1], 0x3AB0, 0x3AB2, 0, 0); } // 0xA8F8

// The whole view drawn at the start.
static void Fill(const View& v) { // 0xA172 / 0xAAC0
    G16(v.cam_x + 2) = 0;
    G16(v.cam_y + 2) = 0;
    G16(v.flags) = 0;
    uint16_t x = uint16_t(G8(v.start_x) << 4);
    G16(v.cam_x) = x;
    G16(v.old_x) = x;
    G16(v.col) = uint16_t((x >> 3) & 0xFFFC);
    int bx = G16(v.col);
    uint16_t y = uint16_t(G8(v.start_y) << 3);
    G16(v.cam_y) = y;
    G16(v.old_y) = y;
    G16(v.row) = uint16_t((y >> 3) & 0xFFFE);
    int by = G16(v.row);
    if (!(y & 8)) by -= 2;
    for (int d0 = 0; d0 != 0x2C; d0 += 4, bx += 4) {
        ColumnA(v, d0, bx, by);
        UploadColumns(v, v.a_col, v.col_addr, v.col_wrap);
        ColumnB(v, d0, bx, by);
        UploadColumns(v, v.b_col, v.bcol_addr, v.bcol_wrap);
    }
}

void MapFill1() { Fill(kViews[0]); } // 0xA172
void MapFill2() { Fill(kViews[1]); } // 0xAAC0

} // namespace game
