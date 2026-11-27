// The track's edges: a car hitting the wall of its cell bounces off (new
// direction and speed from tables by the side hit and the travel octant);
// running off the outer edge of a curve drops it off the track.
#include "game.hpp"

namespace game {

// The car's position in its cell (0x4E3E/0x4E3F), mirrored and swapped by
// cell type so the walls handlers see one orientation.
static void CellCoords() { // 0x113D8
    G8(0x4E3E) = G8(0x4E77);
    G8(0x4E3F) = G8(0x4E79);
    int t = G8(0x4E72);
    if (md::rd8(0x11424 + t)) {
        uint8_t v = G8(0x4E3F);
        G8(0x4E3F) = G8(0x4E3E);
        G8(0x4E3E) = v;
    }
    if (md::rd8(0x11437 + t)) G8(0x4E3E) = uint8_t(0xBF - G8(0x4E3E));
    if (md::rd8(0x1144A + t)) G8(0x4E3F) = uint8_t(0xBF - G8(0x4E3F));
    G8(0x4E48) = G8(0x4E3E);
    G8(0x4E49) = G8(0x4E3F);
}

// The travel octant (0x4E51, 0-15) and speed (0x4E50).
static void WallDir() { // 0x11324
    CellCoords();
    G8(0x4E4A) = 0;
    G8(0x4E47) = 0;
    uint8_t s = G8(0x4E6E);
    G8(0x4E50) = int8_t(s) < 0 ? uint8_t(-s) : s;
    int8_t vx = int8_t(G8(0x4E93)), vy = int8_t(G8(0x4E94));
    int d0, d1 = 0, d2 = 0;
    bool diag = false;
    if (vx < 0) {
        if (vy < 0) d1 = 7, d0 = 6, d2 = 5, diag = true;
        else if (vy == 0) d0 = 8;
        else d1 = 9, d0 = 0xA, d2 = 0xB, diag = true;
    } else if (vx == 0) {
        d0 = vy < 0 ? 4 : vy == 0 ? 0 : 0xC;
    } else {
        if (vy < 0) d1 = 1, d0 = 2, d2 = 3, diag = true;
        else if (vy == 0) d0 = 0;
        else d1 = 0xF, d0 = 0xE, d2 = 0xD, diag = true;
    }
    G8(0x4E51) = uint8_t(d0);
    if (!diag) return;
    uint8_t ax = uint8_t(vx < 0 ? -vx : vx), ay = uint8_t(vy < 0 ? -vy : vy);
    G8(0x3A52) = ay;
    if (ax == ay) return;
    G8(0x4E51) = uint8_t(ax > ay ? d1 : d2);
}

// The bounce: new octant d0, speed factor d1 (table 0x12210).
static void Bounce(int d0, int d1) { // 0x1148E
    G8(0x4E47) = uint8_t(G8(0x4E47) + 1);
    G8(0x4E51) = uint8_t(d0);
    int16_t v = int16_t(int16_t(md::rd8(0x12210 + d1)) * int16_t(G8(0x4E50))) >> 8;
    if (uint8_t(v) < 0xA) v = 0xA;
    G8(0x4E50) = uint8_t(v);
    int o = G8(0x4E51);
    G8(0x4E93) = uint8_t((int16_t(v << 1) * int16_t(int8_t(md::rd8(0x12215 + o)))) >> 8);
    G8(0x4E94) = uint8_t((int16_t(G8(0x4E50) << 1) * int16_t(int8_t(md::rd8(0x12225 + o)))) >> 8);
    int car = G8(0x4EA1);
    G8(0x5314 + car) = 0;
    G8(0x4F90 + car) = 0;
    Sfx(5, car);
}

// Direction through dir_tab, octant through the two tables.
static void B(uint32_t dir_tab, uint32_t t1, uint32_t t0) {
    G8(0x4EA9) = md::rd8(dir_tab + G8(0x4EA9));
    int o = G8(0x4E51);
    Bounce(md::rd8(t0 + o), md::rd8(t1 + o));
}

static void OffTrack() { // 0x11EF2
    G8(0x4E44) = 1;
    int car = G8(0x4EA1);
    G8(0x41A4 + car) = 1;
    G8(0x41A8 + car) = 1;
}

static uint16_t Dist2() { // 0x11E9E
    int a = G8(0x4E3E), b = G8(0x4E3F);
    return uint16_t(a * a + b * b);
}

static int Angle() { // 0x11EB0
    int y = G8(0x4E3F) * 30, x = G8(0x4E3E);
    uint16_t q = x ? uint16_t(int16_t(y / x)) : 0x7FFF;
    if (q >= 0x96) return 4;
    if (q >= 0x2D) return 3;
    if (q >= 0x14) return 2;
    if (q >= 6) return 1;
    return 0;
}

static uint16_t X() { return G16(0x4E76); }
static uint16_t Y() { return G16(0x4E78); }

static void Straight(bool along_x) { // 0x11518 (y walls) / 0x11582 (x walls)
    uint16_t v = along_x ? X() : Y();
    if (!along_x) {
        if (v < 0x14) return B(0x11FD0, 0x121D0, 0x120D0);
        if (v >= 0x9A) return B(0x11FD0, 0x121E0, 0x120E0);
    } else {
        if (v < 0x14) return B(0x11F50, 0x12160, 0x12060);
        if (v >= 0x9A) return B(0x11F50, 0x12150, 0x12050);
    }
}

static void CellWalls(int type) {
    uint16_t x = X(), y = Y();
    auto inc = [] { G8(0x4E4A) = uint8_t(G8(0x4E4A) + 1); };
    switch (type) {
    case 4: case 0x15: return Straight(false);
    case 5: case 0x16: return Straight(true);
    case 6: case 7: case 0x17: return;
    case 0xC: case 0x11: // 0x115EC
        if (y < 0x14) return B(0x11FD0, 0x121D0, 0x120D0);
        if (y < 0xA0) return;
        inc();
        if (x < 8) return B(0x11F90, 0x121A0, 0x120A0);
        if (x >= 0xA0) return B(0x11F10, 0x12110, 0x12010);
        return;
    case 0xD: case 0x13: // 0x11696
        if (x >= 0xA0) return B(0x11F50, 0x12150, 0x12050);
        if (x >= 0x14) return;
        inc();
        if (y < 0x14) return B(0x11F10, 0x12120, 0x12020);
        if (y >= 0xB0) return B(0x11F90, 0x121A0, 0x120A0);
        return;
    case 0xE: case 0x10: // 0x11740
        if (x < 0x14) return B(0x11F50, 0x12160, 0x12060);
        if (x < 0xA0) return;
        inc();
        if (y < 8) return B(0x11F90, 0x12190, 0x12090);
        if (y >= 0xA0) return B(0x11F10, 0x12110, 0x12010);
        return;
    case 0xF: case 0x12: // 0x117EA
        if (y >= 0xA0) return B(0x11FD0, 0x121E0, 0x120E0);
        if (y >= 0x14) return;
        inc();
        if (x < 0x14) return B(0x11F10, 0x12120, 0x12020);
        if (x >= 0xB0) return B(0x11F90, 0x12190, 0x12090);
        return;
    case 0x14: // 0x11894
        if (x < 0x14) {
            if (y < 0x14) return B(0x11F10, 0x12120, 0x12020);
            if (y >= 0xB0) return B(0x11F90, 0x121A0, 0x120A0);
        } else if (x >= 0xA0) {
            if (y < 8) return B(0x11F90, 0x12190, 0x12090);
            if (y >= 0xA0) return B(0x11F10, 0x12110, 0x12010);
        }
        return;
    case 8: { // 0x11972: outer curve
        uint16_t r = Dist2();
        if (r < 0x169) return B(0x11F90, 0x121A0, 0x120A0);
        if (r >= 0x7900) return OffTrack();
        if (r < 0x5CA4) return;
        static const uint32_t t[5][3] = {{0x11F50, 0x12150, 0x12050}, {0x11F70, 0x12170, 0x12070},
                                         {0x11F90, 0x12190, 0x12090}, {0x11FB0, 0x121B0, 0x120B0},
                                         {0x11FD0, 0x121D0, 0x120D0}};
        const uint32_t* e = t[Angle()];
        return B(e[0], e[1], e[2]);
    }
    case 9: { // 0x11AC2
        uint16_t r = Dist2();
        if (r < 0x169) return B(0x11F90, 0x12190, 0x12090);
        if (r >= 0x7900) return OffTrack();
        if (r < 0x5CA4) return;
        static const uint32_t t[5][3] = {{0x11F50, 0x12160, 0x12060}, {0x11F70, 0x12180, 0x12080},
                                         {0x11F90, 0x121A0, 0x120A0}, {0x11FB0, 0x121C0, 0x120C0},
                                         {0x11FD0, 0x121E0, 0x120E0}};
        const uint32_t* e = t[Angle()];
        return B(e[0], e[1], e[2]);
    }
    case 0xA: { // 0x11C12
        uint16_t r = Dist2();
        if (r < 0x400) return B(0x11F10, 0x12110, 0x12010);
        if (r < 0x74E9) return;
        static const uint32_t t[5][3] = {{0x11F50, 0x12160, 0x12060}, {0x11F30, 0x12140, 0x12040},
                                         {0x11F10, 0x12120, 0x12020}, {0x11FF0, 0x121F0, 0x120F0},
                                         {0x11FD0, 0x121D0, 0x120D0}};
        const uint32_t* e = t[Angle()];
        return B(e[0], e[1], e[2]);
    }
    case 0xB: { // 0x11D58
        uint16_t r = Dist2();
        if (r < 0x169) return B(0x11F10, 0x12120, 0x12020);
        if (r < 0x5CA4) return;
        static const uint32_t t[5][3] = {{0x11F50, 0x12150, 0x12050}, {0x11F30, 0x12130, 0x12030},
                                         {0x11F10, 0x12110, 0x12010}, {0x11FF0, 0x12200, 0x12100},
                                         {0x11FD0, 0x121E0, 0x120E0}};
        const uint32_t* e = t[Angle()];
        return B(e[0], e[1], e[2]);
    }
    default: untranslated(md::rd32(0x112C2 + type * 4));
    }
}

void Scenery(int car) { // 0x1126C
    if (G8(0x4F56 + car) || !G8(0x519E + car)) return;
    if (!G8(0x4E2E) && !G8(0x50EA + car)) return;
    WallDir();
    if (int8_t(G8(0x4E9A)) < 0) return OffTrack();
    int8_t h = int8_t(G8(0x4E9A) - G8(0x4E9B));
    if (h >= 0 && h >= 0x13) return;
    CellWalls(G8(0x4E72));
}

} // namespace game
