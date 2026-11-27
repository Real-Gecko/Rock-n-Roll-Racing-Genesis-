// The race background (0x1A400..0x1FFFF, compiled C in the original):
// the track's walls and slopes drawn into the two plane maps from the
// cells' height profiles, then each planet's scenery scattered around.
//
// Layer A map 0xFF0458 (a5) and layer B map 0xFF5A98 (a3), 96 x 115 words
// each (row = 0xC0 bytes); positions are byte offsets into them. Tables
// hold word offsets from 0x1A400. The original's stack frame (a6) is `f`.
#include "game.hpp"

namespace game {

namespace {

constexpr uint32_t kBase = 0x1A400;
constexpr uint32_t kCells = 0xFF0000;
constexpr uint32_t kLevel = 0xFF0444;
constexpr uint32_t kSeed = 0xFF0446;
constexpr int kMapEnd = 0x5640;
constexpr int kRow = 0xC0;

struct Frame {
    int16_t x0, cell, w, n, h, pos, limit, count, x12, x14, check, place, prof, colb, alt, rows, stamp;
} f;

uint16_t R(uint32_t a) { return md::rd16(a); }
uint32_t P(uint16_t off) { return kBase + int16_t(off); }
uint16_t Row(int h) { return R(0x1AAB8 + h); } // height (x2) -> map offset
uint8_t Cell(int k) { return md::rd8(kCells + int16_t(f.cell) + k); }

uint32_t A(int16_t d) { return 0xFF0458 + d; }
uint32_t B(int16_t d) { return 0xFF5A98 + d; }

// The level's own random numbers (seed bytes 0xFF0446..0xFF0450).
uint16_t Rand() { // 0x1C132
    auto b = [](int k) { return md::rd8(kSeed + k); };
    auto movep = [&](int k) { return uint16_t(b(k) << 8 | b(k + 2)); };
    auto put = [](int k, uint16_t v) { md::wr16(kSeed + k, v); };
    auto swap = [](uint16_t v) { return uint16_t(v << 8 | v >> 8); };
    uint32_t sum = uint16_t(R(kSeed) + 1) + uint16_t((movep(4) & 0xFF00) | b(3));
    put(6, swap(uint16_t(sum)));
    sum = uint32_t(R(kSeed + 2)) + uint16_t((movep(6) & 0xFF00) | b(5)) + (sum >> 16);
    put(8, swap(uint16_t(sum)));
    put(0, swap(uint16_t((movep(4) & 0xFF00) | b(3))));
    put(2, swap(uint16_t((movep(6) & 0xFF00) | b(5))));
    put(4, swap(uint16_t((movep(8) & 0xFF00) | b(7))));
    return uint16_t((movep(2) & 0xFF00) | b(1));
}

void ClearMaps() { // 0x1AA82
    for (int i = 0; i < 0x2B20; i++) {
        md::wr16(A(int16_t(i * 2)), 0);
        md::wr16(B(int16_t(i * 2)), 1);
    }
}

// A layer A tile: 0 keeps, bit 15 adds, else replaces (flipped with flip).
void PutA(uint16_t v, int16_t d, uint16_t flip) { // 0x1A78E / 0x1A7A2
    if (!v) return;
    if (v & 0x8000) md::wr16(A(d), uint16_t(R(A(d)) + (v & 0x7FFF)));
    else md::wr16(A(d), v ^ flip);
}

// A column of layer B tiles drawn upwards from the position.
void Column(uint32_t a, uint16_t x) { // 0x1A75C
    f.h = int16_t(R(a));
    if (!f.h) return;
    a = P(R(a + 2));
    int16_t d = int16_t(f.colb + f.pos);
    for (;;) {
        if (d < kMapEnd) {
            md::wr16(B(d), R(a) ^ x);
            a += 2;
        }
        d = int16_t(d - kRow);
        if (d < 0 || !--f.h) return;
    }
}

// A slope segment: rows of 6 tiles stepping diagonally.
void Slope(uint32_t a, int16_t d, int step, uint16_t flip) { // 0x1A646 / 0x1A730
    f.h = int16_t(R(a));
    a += 2;
    if (!f.h) return;
    do {
        int16_t row = d;
        for (f.w = 6; f.w; f.w--) {
            PutA(R(a), d, flip);
            a += 2;
            d = int16_t(d - step);
        }
        d = int16_t(row + kRow);
    } while (--f.h);
}

// The wall along a cell edge from its height profile (bytes 3..9): down
// the profile (0x1A592) or up it (0x1A678, mirrored).
void Wall(bool up) {
    int k0 = up ? 5 : 3;
    f.pos = int16_t(f.pos + (up ? 0xD2 : 0xBE));
    if (up) f.cell = int16_t(f.cell + 4);
    for (;;) {
        int idx = int8_t(uint8_t(Cell(4) - Cell(k0) + 2)) * 2;
        if (f.alt) {
            uint16_t t = R(P(uint16_t(f.alt + f.prof)));
            uint16_t d0 = uint16_t(int8_t(Cell(4)) * 10 + idx + t);
            Column(P(R(P(d0))), up ? 2 : 0);
        }
        int16_t d = int16_t(f.pos - Row(Cell(k0) * 2));
        uint16_t list = R(0x1AA98 + f.prof);
        f.prof ^= 2;
        uint32_t a = P(R(P(list) + idx));
        if (up) Slope(a, d, 0xC2, 2);
        else Slope(a, d, 0xBE, 0);
        f.pos = int16_t(f.pos + (up ? 0xBE : 0xC2));
        if (up) {
            f.cell = int16_t(f.cell - 1);
            if ((f.cell & 0xF) == f.rows) return;
        } else {
            f.cell = int16_t(f.cell + 1);
            if ((f.cell & 0xF) >= f.rows) return;
        }
    }
}

void WallDown() { // 0x1A58C
    f.rows = 6;
    Wall(false);
}

void WallUp() { // 0x1A672
    f.rows = 0xE;
    Wall(true);
}

// A rectangle of layer A tiles (w, h, tiles) at the position.
void Rect(uint32_t& a) {
    f.w = int16_t(R(a));
    f.h = int16_t(R(a + 2));
    a += 4;
    if (!f.h) return;
    do {
        int16_t d = f.pos;
        for (f.n = f.w; f.n; f.n--) {
            PutA(R(a), d, 0);
            a += 2;
            d = int16_t(d + 2);
        }
        f.pos = int16_t(f.pos + kRow);
    } while (--f.h);
}

// The cliff faces of layer B under a raised piece (planets with them).
void Cliffs(int16_t h2, int16_t move, uint16_t x, int16_t step) { // 0x1A960 / 0x1A972
    f.pos = int16_t(f.pos + move);
    f.x12 = int16_t(x);
    f.x14 = step;
    f.count = 6;
    f.cell = int16_t(uint16_t(h2) * 5 + 4);
    do {
        uint16_t d0 = uint16_t(f.prof + f.alt);
        f.prof ^= 2;
        uint16_t d2 = uint16_t(R(P(d0)) + f.cell);
        Column(P(R(P(d2))), uint16_t(f.x12));
        f.pos = int16_t(f.pos + f.x14);
    } while (--f.count);
}

// A track piece (wall bank, corner...) from list a: offset, then a
// rectangle; then the level's layer B decoration for it.
void Piece(uint32_t a, int hk) { // 0x1A844
    int h2 = (Cell(hk) & 0xFF) * 2;
    f.pos = int16_t(f.pos + R(a) - Row(h2));
    a += 2;
    Rect(a);
    if (!f.alt) return;
    switch (R(0x1A8C0 + (md::rd8(kCells + int16_t(f.cell)) & 0x1F) * 2)) {
    case 0x500: { // 0x1A900
        uint16_t d0 = R(a + int8_t(md::rd8(kLevel)) * 2);
        if (!d0) return;
        a = P(R(P(uint16_t(d0 + h2))));
        int16_t d = int16_t(f.pos + R(a));
        a += 2;
        if (d >= kMapEnd) return;
        for (;;) {
            f.h = int16_t(R(a));
            if (!f.h) return;
            f.w = int16_t(R(a + 2));
            uint32_t src = P(R(a + 4));
            a += 6;
            do {
                int16_t row = d;
                for (f.n = f.w; f.n; f.n--) {
                    md::wr16(B(d), R(src));
                    src += 2;
                    d = int16_t(d + 2);
                }
                d = int16_t(row + kRow);
                if (d >= kMapEnd) return;
            } while (--f.h);
        }
    }
    case 0x560: return Cliffs(int16_t(h2), int16_t(0xF940), 0, 0xC2);
    case 0x572: return Cliffs(int16_t(h2), int16_t(0xF954), 2, 0xBE);
    }
}

// A wall drawn, then a piece over it (pos and cell kept).
void WallPiece(bool up, int16_t rows, uint32_t list) { // 0x1A7EC
    int16_t pos = f.pos, cell = f.cell;
    f.rows = rows;
    Wall(up);
    f.cell = cell;
    f.pos = pos;
    Piece(list, 3);
}

void Pass1(uint16_t h) { // table 0x1A50A
    switch (h) {
    case 0x18A: return;
    case 0x18C: return WallDown();
    case 0x272: return WallUp();
    case 0x3BA: return WallPiece(false, 5, 0x1BA80);
    case 0x3CA: return WallPiece(true, 0xF, 0x1BB30);
    case 0x3DA: return WallPiece(false, 6, 0x1B9F0);
    case 0x3E4: return WallPiece(true, 0xE, 0x1BA38);
    case 0x402: return Piece(0x1B2FC, 3);
    case 0x408: return Piece(0x1B068, 3);
    case 0x40E: return Piece(0x1B446, 3);
    case 0x414: return Piece(0x1B1B2, 3);
    case 0x41A: return Piece(0x1B590, 5);
    case 0x42E: return Piece(0x1AC20, 3);
    case 0x434: return Piece(0x1AD26, 3);
    case 0x43A: return Piece(0x1AE2C, 3);
    case 0x440: return Piece(0x1AF60, 3);
    }
    untranslated(P(h));
}

// A rectangle relative to the cell's height, position kept.
void Ledge(int16_t off, uint32_t a) { // 0x1AA2C
    int16_t pos = f.pos;
    f.pos = int16_t(f.pos + off - Row(int8_t(Cell(3)) * 2));
    Rect(a);
    f.pos = pos;
}

void Pass2(uint16_t h) { // table 0x1A54A
    switch (h) {
    case 0x18A: return;
    case 0x5D4: return Ledge(0x188, 0x1B928);
    case 0x5DE: return Ledge(0x17E, 0x1B98C);
    case 0x5E8: return Ledge(0xBC, 0x1BBEA);
    case 0x5F2: return Ledge(0xD4, 0x1BBE0);
    case 0x5FC: { // 0x1A9FC: both, at the far height
        uint8_t h3 = Cell(3);
        md::wr8(kCells + int16_t(f.cell) + 3, Cell(5));
        int16_t pos = f.pos;
        Ledge(0xBC, 0x1BBEA);
        f.pos = pos;
        Ledge(0xD4, 0x1BBE0);
        md::wr8(kCells + int16_t(f.cell) + 3, h3);
        return;
    }
    }
    untranslated(P(h));
}

// --- stamps (s = f.stamp: w, h, flags, tiles) --------------------------

void StampB() { // 0x1BEE2
    uint32_t a = P(uint16_t(f.stamp));
    f.w = int16_t(R(a));
    f.h = int16_t(R(a + 2));
    a += 6;
    int16_t d = f.pos;
    do {
        int16_t row = d;
        for (f.n = f.w; f.n; f.n--) {
            md::wr16(B(d), R(a));
            a += 2;
            d = int16_t(d + 2);
        }
        d = int16_t(row + kRow);
    } while (--f.h);
}

void StampBMirrored() { // 0x1BF1A
    uint32_t a = P(uint16_t(f.stamp));
    f.w = int16_t(R(a));
    f.h = int16_t(R(a + 2));
    int k = f.w * 2 + 6;
    int16_t d = f.pos;
    do {
        int16_t row = d;
        for (f.n = f.w; f.n; f.n--) {
            k -= 2;
            md::wr16(B(d), R(a + k) | 2);
            d = int16_t(d + 2);
        }
        d = int16_t(row + kRow);
        k += f.w * 4;
    } while (--f.h);
}

// Mirrored over mirrored ground (if the stamp allows), else plain.
void Stamp() { // 0x1BEC4
    uint16_t m = R(B(f.pos)) & 2;
    if (!m) return StampB();
    if (m & R(P(uint16_t(f.stamp)) + 4)) StampBMirrored();
}

void StampA1() { md::wr16(A(f.pos), R(P(uint16_t(f.stamp)) + 6)); } // 0x1BF6E

// --- placement checks ---------------------------------------------------

bool FreeB() { // 0x1BD0C
    uint32_t a = P(uint16_t(f.stamp));
    f.w = int16_t(R(a));
    f.h = int16_t(R(a + 2));
    int16_t d = f.pos;
    do {
        int16_t row = d;
        for (f.n = f.w; f.n; f.n--) {
            if (R(B(d))) return false;
            d = int16_t(d + 2);
        }
        d = int16_t(row + kRow);
    } while (--f.h);
    return true;
}

bool FlatB() { // 0x1BDFE: all the same plain ground
    uint32_t a = P(uint16_t(f.stamp));
    f.w = int16_t(R(a));
    f.h = int16_t(R(a + 2));
    int16_t d = f.pos;
    f.x0 = int16_t(R(B(d)) & 2);
    do {
        int16_t row = d;
        for (f.n = f.w; f.n; f.n--) {
            if (R(B(d)) != uint16_t(f.x0)) return false;
            d = int16_t(d + 2);
        }
        d = int16_t(row + kRow);
    } while (--f.h);
    return true;
}

bool MarkedA() { return R(A(f.pos)) & 0x4000; } // 0x1BD94

// Down to the first plain ground, maybe a row further, if it fits there.
bool GroundBelow() { // 0x1BDAA
    f.limit = int16_t(kMapEnd - R(P(uint16_t(f.stamp)) + 2) * kRow);
    int16_t d = f.pos;
    while (R(B(d)) & 0xFFFD) {
        d = int16_t(d + kRow);
        if (d >= f.limit) return false;
    }
    f.pos = d;
    int16_t d0 = int16_t((Rand() & 1) * kRow + f.pos);
    if (d0 >= f.limit) return false;
    f.pos = d0;
    return FlatB();
}

// Layer A empty too; the original scans past the stamp (to the first
// tile at all) and would break its stack had it found none.
bool AlsoEmptyA() { // 0x1BD5A
    for (int16_t d = f.pos;;) {
        if (R(A(d))) return false;
        d = int16_t(d + 2);
        if (!d) untranslated(0x1BD82);
    }
}

bool Check(int k) { // table 0x1BBF4
    switch (k) {
    case 0: return FreeB();
    case 2: return MarkedA();
    case 4: return FlatB();
    case 6: return GroundBelow();
    case 8: return FreeB() && AlsoEmptyA();      // 0x1BD4C
    case 0xA: return FlatB() && AlsoEmptyA();    // 0x1BD52
    }
    untranslated(0x1BBF4 + k);
}

void Place(int k) { // table 0x1BC00
    switch (k) {
    case 0: return StampB();
    case 2: return StampBMirrored();
    case 4: return Stamp();
    case 6: return StampA1();
    }
    untranslated(0x1BC00 + k);
}

void RandomSpot(uint32_t s) {
    int d1, d2;
    do d1 = Rand() & 0xFE;
    while ((d1 >> 1) + int16_t(R(s + 2)) >= 0x73);
    do d2 = Rand() & 0xFE;
    while ((d2 >> 1) + int16_t(R(s)) >= 0x60);
    f.pos = int16_t(d2 + Row(d1));
}

// Stamps at random spots: (stamp, tries) pairs, 0-ended.
void ScatterList(uint16_t off) { // 0x1BC7E
    for (uint32_t a = P(off); R(a); a += 4) {
        uint16_t s = R(a);
        for (int n = R(a + 2); n; n--) { // 0x1BC9C
            f.stamp = int16_t(s);
            RandomSpot(P(s));
            if (Check(f.check)) Place(f.place);
        }
    }
}

void ClearMarks() { // 0x1BC68
    for (int i = 0; i < 0x2B20; i++) {
        md::wr16(A(int16_t(i * 2)), R(A(int16_t(i * 2))) & 0xBFFE);
        md::wr16(B(int16_t(i * 2)), R(B(int16_t(i * 2))) & 0xBFFE);
    }
}

// Where n plain cells stand in a column, a stamp on the topmost; the map
// walked column by column from the bottom right.
template <class Hit> void Columns(int n, Hit hit) {
    int16_t d = 0x563E;
    for (;;) {
        int k = n;
        for (;;) {
            if (R(B(d)) & 0xFFFD) break;
            if (!--k) {
                d = hit(d);
                break;
            }
            d = int16_t(d - kRow);
            if (d < 0) goto wrap;
        }
        d = int16_t(d - kRow);
        if (d >= 0) continue;
    wrap:
        if (d == -kRow) return;
        d = int16_t(d + 0x563E);
    }
}

// (n, stamp) entries, 0-ended.
void OnGround(uint16_t off) { // 0x1BF82
    for (uint32_t a = P(off);; a += 4) {
        f.count = int16_t(R(a));
        if (!f.count) return;
        f.stamp = int16_t(R(a + 2));
        Columns(f.count, [](int16_t d) {
            f.pos = d;
            Stamp();
            return d;
        });
    }
}

// (choices, mask, n, skip, stamps...) entries, 0-ended: a random stamp
// of the choices, then `skip` further down the column.
void OnGroundRandom(uint16_t off) { // 0x1BFD6
    for (uint32_t a = P(off);;) {
        f.x14 = int16_t(R(a));
        if (!f.x14) return;
        f.x12 = int16_t(R(a + 2));
        f.count = int16_t(R(a + 4));
        f.limit = int16_t(R(a + 6));
        uint32_t list = a + 8;
        Columns(f.count, [list](int16_t d) {
            int k;
            do k = Rand() & f.x12;
            while (k >= f.x14);
            f.stamp = int16_t(R(list + k * 2));
            f.pos = d;
            Stamp();
            return int16_t(d + f.limit);
        });
        a = list + f.x14 * 2;
    }
}

void Callback(uint32_t addr) {
    switch (addr) {
    case 0x1BC3A: // 0x1BC3A / 0x1BC3E: the start line's flag tile
    case 0x1BC3E: {
        int k = addr == 0x1BC3A ? 2 : 0;
        int16_t d = f.pos;
        uint16_t m = R(A(d)) & 2;
        d = int16_t(d + R(0x1B920 + m));
        md::wr16(A(d), m | R(0x1B924 + k));
        return;
    }
    case 0x1F536:
        f.stamp = int16_t(R(0x1F548 + (Rand() & 6)));
        return Stamp();
    case 0x1F550:
        f.stamp = int16_t(R(0x1F562 + (Rand() & 0xE)));
        return Stamp();
    }
    untranslated(addr);
}

// Where a column matches a tile pattern (n, n tiles, callback; 0-ended),
// the callback at its top. In layer A (0x1C056) or B (0x1C0C4).
void Match(uint16_t off, uint32_t (*map)(int16_t)) {
    for (uint32_t e = P(off);; e += (R(e) + 2) * 2) {
        int16_t d = 0x563E;
        for (;;) {
            f.x14 = d;
            int n = R(e);
            if (!n) return;
            int k = 2;
            for (;;) {
                if ((R(map(d)) & 0xFFFD) != R(e + k)) break;
                k += 2;
                if (!--n) {
                    f.pos = d;
                    f.x14 = d;
                    Callback(P(R(e + k)));
                    break;
                }
                d = int16_t(d - kRow);
                if (d < 0) goto wrap;
            }
            d = int16_t(f.x14 - kRow);
            if (d >= 0) continue;
        wrap:
            if (d == -kRow) break;
            d = int16_t(d + 0x563E);
        }
    }
}

// Rocks in runs: a run where there is room, the count's last piece the end.
int16_t Run(bool mirrored) { // 0x1BE4E / 0x1BE88
    f.x0 = 0;
    int16_t d = f.pos;
    for (;;) {
        int16_t col = d;
        for (int k = f.h; k; k--) {
            if (mirrored ? R(B(d)) != 2 : R(B(d)) != 0) return f.x0;
            d = int16_t(d + kRow);
        }
        f.x0++;
        if (!--f.n) return f.x0;
        d = int16_t(col + (mirrored ? 0xBE : 0xC2));
    }
}

void Rocks() { // 0x1CD5C
    for (f.x14 = 0xFA; f.x14; f.x14--) {
        int d2;
        do d2 = Rand() & 0xFE;
        while (d2 >= 0xDA);
        int d0;
        do d0 = Rand() & 0xFE;
        while (d0 < 8 || d0 >= 0xB6);
        f.pos = int16_t(d0 + Row(d2));
        int m = R(B(f.pos)) & 2;
        f.h = 2;
        f.w = 2;
        f.n = 5;
        f.cell = int16_t(R(0x1CDF4 + m));
        if (uint16_t(Run(m != 0)) < uint16_t(f.w)) continue;
        uint16_t stamp = 0x2074;
        int16_t d = f.pos;
        f.x0--;
        for (;;) {
            f.stamp = int16_t(stamp);
            f.pos = d;
            Stamp();
            if (!--f.x0) break;
            d = int16_t(f.pos + f.cell);
            stamp = R(0x1CDFC + (Rand() & 3) * 2);
        }
        f.pos = int16_t(f.pos + f.cell);
        f.stamp = 0x2088;
        Stamp();
    }
}

// Groups of stamps where layer B is free: (w, h, tries, step, n,
// n stamps) entries, 0-ended.
void Groups(uint16_t off) { // 0x1D764
    for (f.cell = int16_t(off);;) {
        uint32_t s = P(uint16_t(f.cell));
        if (!R(s)) return;
        f.x14 = int16_t(R(s + 4));
        f.count = int16_t(R(s + 6));
        do {
            RandomSpot(s);
            f.stamp = f.cell;
            if (FreeB()) {
                uint32_t a = s + 8;
                f.x12 = int16_t(R(a));
                a += 2;
                do {
                    f.stamp = int16_t(R(a));
                    a += 2;
                    StampB();
                    f.pos = int16_t(f.pos + f.count);
                } while (--f.x12);
            }
        } while (--f.x14);
        f.cell = int16_t(f.cell + (R(s + 8) + 5) * 2);
    }
}

void Scatter(int check, int place, uint16_t off) {
    f.check = int16_t(check);
    f.place = int16_t(place);
    ScatterList(off);
}

void Scenery() { // 0x1BC08
    Match(0x1512, A);
    switch (R(0x1BC2A + int8_t(md::rd8(kLevel)) * 2)) {
    case 0: return;
    case 0x28F2: // 0x1CCF2
        Scatter(2, 6, 0x2874);
        Scatter(6, 4, 0x2850);
        Rocks();
        Scatter(0xA, 4, 0x2866);
        OnGroundRandom(0x2886);
        ClearMarks();
        Scatter(8, 0, 0x28CE);
        return OnGround(0x28E0);
    case 0x325E: // 0x1D65E
        OnGroundRandom(0x31FE);
        ClearMarks();
        Groups(0x3290);
        Scatter(0, 0, 0x3230);
        return OnGround(0x3408);
    case 0x3D84: // 0x1E184
        OnGroundRandom(0x3D20);
        OnGround(0x3D3A);
        ClearMarks();
        Scatter(0, 0, 0x3D48);
        return OnGroundRandom(0x3D6A);
    case 0x46D4: // 0x1EAD4
        Scatter(2, 6, 0x46B4);
        ClearMarks();
        Scatter(0, 0, 0x467A);
        OnGroundRandom(0x46B6);
        return OnGround(0x46C6);
    case 0x50F2: // 0x1F4F2
        Match(0x511C, B);
        ClearMarks();
        Scatter(0, 0, 0x50B0);
        return OnGround(0x5172);
    case 0x5ADE: // 0x1FEDE
        ClearMarks();
        Groups(0x5B08);
        Scatter(0, 0, 0x5B3E);
        return OnGround(0x5B70);
    }
    untranslated(0x1BC08);
}

// A cell's track feature (slick, boost...) stamped onto layer B.
void Feature() { // 0x1C2A0
    uint32_t cell = kCells + int16_t(f.cell);
    if (!R(cell + 0xE)) return;
    uint32_t t;
    switch (R(0x1C2C2 + (md::rd8(cell) & 0x1F) * 2)) {
    case 0x1E22: t = 0x1C202; break;
    case 0x1E28: t = 0x1C212; break;
    default: return;
    }
    int16_t pos = f.pos;
    t += ((md::rd8(cell + 0xE) & 3) - 1) * 4;
    f.pos = int16_t(f.pos - Row(md::rd8(cell + 6) * 2) + R(t));
    int k = md::rd8(cell + 0xF) - 1;
    if (k >= 0 && k < 6) {
        f.stamp = int16_t(R(0x1C1F6 + k * 2));
        if (f.stamp) {
            if (R(t + 2)) StampBMirrored();
            else StampB();
        }
    }
    f.pos = pos;
}

} // namespace

void MakeBackground() { // 0x1A400
    f = {};
    ClearMaps();
    if (!md::rd8(kLevel)) md::wr8(kLevel, 1);
    int lvl = md::rd8(kLevel) * 2;
    f.colb = int16_t(R(0x1AA9C + lvl));
    f.alt = int16_t(R(0x1AAAA + lvl));
    uint8_t s = md::rd8(kSeed);
    for (int k = 0; k < 10; k += 2) md::wr16(kSeed + k, uint16_t(s << 8 | s));
    for (int i = 0; i < 0x80; i += 2) {
        f.x0 = int16_t(i);
        f.pos = int16_t(R(0x1AB9E + i));
        f.prof = 0;
        f.cell = int16_t(i * 8);
        Pass1(R(0x1A50A + (md::rd8(kCells + i * 8) & 0x1F) * 2));
    }
    for (int i = 0; i < 0x80; i += 2) {
        f.x0 = int16_t(i);
        f.pos = int16_t(R(0x1AB9E + i));
        f.cell = int16_t(i * 8);
        Pass2(R(0x1A54A + (md::rd8(kCells + i * 8) & 0x1F) * 2));
        Feature();
    }
    Scenery();
}

} // namespace game
