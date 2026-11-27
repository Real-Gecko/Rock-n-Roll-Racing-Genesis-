// Track features in a cell's zone (cell byte 0xE = zone, 0xF = kind):
// slick patches, mud, boost pads, lava; the timers of their effects.
#include "game.hpp"

namespace game {

static bool InZone(int z, int car) { // 0x12F74
    uint8_t x = G8(0x4FB0 + car), y = G8(0x4FB4 + car);
    if (x < md::rd8(0x12FC8 + z) || x >= md::rd8(0x12FCE + z)) return false;
    return y >= md::rd8(0x12FD4 + z) && y < md::rd8(0x12FDA + z);
}

static void Slick(int car) { // 0x12E56
    if (G8(0x4F90 + car) || G8(0x50C6 + car) == 1 || G8(0x41DE + car) < 0xA) return;
    if (!G16(0x39F6)) {
        G16(0x39F6) = 0x258;
        SpeechAt(0x1F, car);
    }
    car = G8(0x4EA1);
    uint8_t s = G8(0x41DE + car);
    if (int8_t(s) < 0) s = uint8_t(-s);
    G8(0x5314 + car) = s;
    G8(0x4F90 + car) = s;
}

static uint8_t Slow(uint8_t v) { // 0x12ED8
    if (int8_t(v) >= 0) return v < 0xA ? v : 0xA;
    return v >= 0xF6 ? v : 0xF6;
}

static void Mud(int car) { // 0x12EB6
    G8(0x4200 + car) = Slow(G8(0x4200 + car));
    G8(0x4204 + car) = Slow(G8(0x4204 + car));
}

static void Lava(int car) { // 0x12EEE
    if (G8(0x5112 + car) || !G8(0x519E + car)) return;
    G8(0x5112 + car) = 3;
    G8(0x519E + car) = uint8_t(G8(0x519E + car) - 1);
    if (int8_t(G8(0x519E + car)) <= 0) G8(0x4F98 + car) = 1;
}

static void Boost(int car, uint8_t dir) { // 0x12F20 / 0x12F3A
    G8(0x510E + car) = dir;
    G8(0x510A + car) = 0xA;
    if (G16(0x39FA)) return;
    G16(0x39FA) = 0x64;
    SpeechFor(G8(0x38F4 + car), car, 0xC);
}

void CarTrackFeatures(int car) { // 0x12D50
    car = G8(0x4EA1);
    if (G8(0x5314 + car)) {
        G8(0x5314 + car) = uint8_t(G8(0x5314 + car) - 1);
        G8(0x4F4E + car) = uint8_t((G8(0x4F4E + car) + 2) & 0x1F);
    }
    if (G8(0x510A + car)) {
        G8(0x510A + car) = uint8_t(G8(0x510A + car) - 1);
        int d = G8(0x510E + car);
        G8(0x4200 + car) = md::rd8(0x12FBA + d);
        G8(0x4204 + car) = md::rd8(0x12FBE + d);
    }
    if (G8(0x5112 + car)) G8(0x5112 + car) = uint8_t(G8(0x5112 + car) - 1);
    if (G8(0x4F52 + car) || !G8(0x519E + car)) return;
    uint32_t cell = 0xFF0000 + G8(0x4EFE + car) * 16;
    int z = md::rd8(cell + 0xE);
    if (!z) return;
    uint8_t t = md::rd8(cell);
    if (t == 4) {
        if (!InZone(md::rd8(0x12FC1 + z), car)) return;
    } else if (t == 5) {
        if (!InZone(md::rd8(0x12FC4 + z), car)) return;
    } else {
        return;
    }
    switch (md::rd8(cell + 0xF)) {
    case 1: return Slick(car);
    case 2: return Mud(car);
    case 3: return Boost(car, uint8_t(md::rd8(cell) - 4));
    case 4: return Boost(car, uint8_t(md::rd8(cell) - 2));
    case 7: return Lava(car);
    default: untranslated(md::rd32(0x12E36 + md::rd8(cell + 0xF) * 4));
    }
}

} // namespace game
