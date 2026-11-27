// The ground under a car: the isometric cell of the track map and its
// height (slopes, ramps), jumping and landing, falling off, wreck debris.
#include "game.hpp"

namespace game {

// d2 with the sign of d0 (0 when d0 is 0).
uint8_t SignApply(uint8_t d0, uint8_t d2) { // 0xDB78
    if (!d0) return 0;
    return int8_t(d0) > 0 ? d2 : uint8_t(-d2);
}

// One map axis: the cell coordinate (0-7, >= 8 off the map) of the
// position word in v (it is reduced by the cell's offset).
static int Axis(U16 v) {
    G16(0x4E74) = uint16_t(v << 2);
    uint8_t d2 = uint8_t(G8(0x4E74) + 0xC);
    uint8_t c = md::rd8(0xDED0 + d2);
    G8(0x4E7A) = uint8_t(c * 3);
    G8(0x4E7B) = 0;
    G16(0x4E7A) = uint16_t(int16_t(G16(0x4E7A)) >> 2);
    v = uint16_t(v - G16(0x4E7A));
    return c;
}

// The ground at (0x4E84, 0x4E86): 0x4E72 cell type, 0x4E7E height,
// 0x4E8A slope, 0x4E8E the vertical speed the slope gives.
static void GroundAt() { // 0xD996
    G16(0x4E78) = uint16_t(G16(0x4E86) * 2 - G16(0x4E84) + 0x471);
    int c = Axis(G16(0x4E78));
    auto off = [] {
        G8(0x4E72) = 0x17;
        G8(0x4E7E) = 0;
        G8(0x4E8A) = 0;
        G8(0x4E8E) = 0;
    };
    if (int8_t(c) >= 8) return off();
    G8(0x4E73) = uint8_t(c << 3);
    G16(0x4E76) = uint16_t(G16(0x4E86) * 2 + G16(0x4E84) + 0x5E);
    c = Axis(G16(0x4E76));
    if (int8_t(c) >= 8) return off();
    G8(0x4E73) = uint8_t(G8(0x4E73) + c);
    uint32_t cell = 0xFF0000 + uint32_t(G8(0x4E73)) * 16;
    uint8_t type = md::rd8(cell);
    G8(0x4E72) = type;
    uint8_t k = md::rd8(0xDB60 + type);
    if (!k) return off();
    if (k != 0x10 && k != 0x11) {
        G8(0x4E7E) = uint8_t(md::rd8(cell + k) << 3);
        G8(0x4E8A) = 0;
        G8(0x4E8E) = 0;
        return;
    }
    // A ramp along one axis: heights at 0x4E7C / 32 + 3 and + 4.
    G8(0x4E7C) = k == 0x10 ? uint8_t(G16(0x4E76)) : uint8_t(0xBF - G16(0x4E78));
    int d2 = (G8(0x4E7C) >> 5) + 4;
    uint8_t slope = uint8_t(md::rd8(cell + d2) - md::rd8(cell + d2 - 1));
    G8(0x4E8A) = slope;
    int8_t f = int8_t(G8(0x4E7C) & 0x1F);
    switch (slope) {
    case 2: f = int8_t(f >> 1); break;
    case 1: f = int8_t(f >> 2); break;
    case 0: f = 0; break;
    case 0xFF: f = int8_t(-(f >> 2)); break;
    default: f = int8_t(-(f >> 1)); break;
    }
    G8(0x4E7D) = uint8_t(f);
    G8(0x4E7E) = uint8_t((md::rd8(cell + d2 - 1) << 3) + f);
    int16_t a, b;
    if (G8(0x4E72) == 4) {
        a = int16_t(int8_t(G8(0x4E93)) >> 2);
        b = int8_t(G8(0x4E94));
    } else {
        a = int16_t(-int8_t(G8(0x4E94)) >> 2);
        b = int8_t(G8(0x4E93));
    }
    a = int16_t(a + (b >> 2));
    G8(0x4E8E) = uint8_t(int8_t(slope) * a);
}

void GroundAtPublic() { GroundAt(); }

static void Gravity() { // 0xDB52
    int16_t v = int16_t(int8_t(G8(0x4E8E)) << 5);
    G16(0x4E96) = uint16_t(v);
    G16(0x4E98) = uint16_t(G16(0x4E98) + v);
}

// Height and jumps of the car (0x4E95 airborne, 0x4E98 its height).
void CarHeight(int car) { // 0xD868
    G8(0x4EC4) = 0;
    G8(0x4EA1) = uint8_t(car);
    GroundAt();
    bool fly = G8(0x4E95);
    if (!fly) {
        int8_t d = int8_t(G8(0x4E8E) - G8(0x4E8D) + 8);
        if (d >= 0) {
            G8(0x4E9A) = G8(0x4E7E);
            G8(0x4E9B) = G8(0x4E7E);
            return;
        }
        // Takes off.
        G8(0x4E4C + car) = uint8_t(G8(0x4E4C + car) + 1);
        G8(0x4E95) = 1;
        G8(0x4E99) = 0xFF;
        uint8_t h = G8(0x4E7E);
        if (h < G8(0x4E80 + car)) h = G8(0x4E80 + car);
        G8(0x4E98) = h;
        G8(0x4ECB) = G8(0x4D50 + car);
        G8(0x4EC9) = G8(0x4EE2 + car);
        G8(0x4ECA) = md::rd8(0x4EE6 + car); // the original reads the ROM here
        G8(0x4EC8) = G8(0x4EEA + car);
    }
    G8(0x4E9C) = G8(0x4E8E);
    G8(0x4E8E) = G8(0x4E8D);
    Gravity();
    G8(0x4E8E) = uint8_t(G8(0x4E8E) - G8(-0x7BBF));
    if (uint8_t(G8(0x4E98) - G8(0x4E7E)) < 0xF0) {
        G8(0x4E9A) = G8(0x4E98);
        G8(0x4E9B) = G8(0x4E7E);
        return;
    }
    // Lands.
    G8(0x4E4C + car) = 0;
    G8(0x4F5E + car) = uint8_t(G8(0x4F5E + car) + 1);
    G8(0x4E95) = 0;
    G8(0x4ECC) = G8(0x4F84 + car);
    uint8_t d = uint8_t(G8(0x4E9C) - G8(0x4E8E));
    if (d >= G8(0x4EC5) && d < 0xE0) {
        if (G8(0x4F02 + car) != 0x17) {
            G8(0x4E8E) = 0xA;
            G8(0x4E93) = uint8_t(G8(0x4E93) - (int8_t(G8(0x4E93)) >> 2));
            G8(0x4E94) = uint8_t(G8(0x4E94) - (int8_t(G8(0x4E94)) >> 2));
            Sfx(5, car);
            SkidMark(0, car);
        }
        G8(0x4EC4) = 1;
    }
    G8(0x4E9A) = G8(0x4E7E);
    G8(0x4E9B) = G8(0x4E7E);
}

void FallOff(int k, int car) { // 0xDB88
    G8(0x4F56 + car) = uint8_t(k - 1);
    G8(0x4F52 + car) = 1;
    G8(0x4F64 + car) = 5;
    int8_t v = int8_t(G8(0x4200 + car));
    if (v < 0) {
        v = int8_t(v + 2);
        if (v >= 0) v = 0;
    } else {
        v = int8_t(v - 2);
        if (v < 0) v = 0;
    }
    G8(0x4200 + car) = uint8_t(v);
    G8(0x4204 + car) = uint8_t(G8(0x4204 + car) + 4);
    G8(0x4F4A + car) = 0;
}

// A piece of a wrecked car flying off.
static void Debris(uint16_t piece, int car) { // 0xDC72
    G16(0x3A52) = piece;
    G8(0x4EA1) = uint8_t(car);
    if (int16_t(G16(0x65A8)) >= 0x13) return;
    int slot;
    FreeObjectSlot(slot);
    G16(0x6926) = uint16_t(slot);
    G16(0x6928) = uint16_t(slot * 2);
    G16(0x65A8) = uint16_t(G16(0x65A8) + 1);
    G8(0x65AA + slot) = 1; // a byte into the word: as the original
    G32(0x65DA + slot * 2) = 0x1023A;
    G16(0x672A + slot) = uint16_t(((Random() & 7) << 8) - 0x300);
    G16(0x675A + slot) = 0;
    G16(0x678A + slot) = uint16_t((Random() & 7) + 0xF);
    G16(0x687A + slot) = uint16_t(G16(0x3A52) + 0x6DC);
    G16(0x68AA + slot) = 0x1F40;
    G16(0x68DA + slot) = 5;
    ObjectAtCar(1, car);
}

void Explode(int car) { // 0xDBD4
    if (G8(0x4F02 + car) == 0x17) {
        G8(0x41A4 + car) = 1;
        G8(0x41A8 + car) = 1;
    }
    if (G8(0x4F5A + car)) return;
    int r = Random() & 7;
    uint8_t c = G8(0x50C6 + car);
    if (c == 0 || c == 1) r &= 3;
    for (int k = 0; k < 4; k++) Debris(md::rd8(0xDC52 + r * 4 + k), car);
}

// The car's acceleration and top speed (by the surface 0x4F1A).
void CarStatsLoad(int car) { // 0xDD1E
    G8(0x4EA3) = G8(0x51A8 + car);
    G8(0x4EA5) = uint8_t(G8(0x51A4 + car) + md::rd8(0xDE4C + G8(0x4F1A + car)));
}

} // namespace game
