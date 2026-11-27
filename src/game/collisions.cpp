// Cars bumping into each other: speeds exchanged by weight (0x51B8),
// spins and damage by how hard.
#include "game.hpp"

namespace game {

// No negative damage left.
void FixDamage() { // 0x1296A
    for (int c = 3; c >= 0; c--)
        if (int8_t(G8(0x519E + c)) < 0) G8(0x519E + c) = 0;
}

static uint8_t ClampSpeed(int8_t v) { // 0x12954
    if (v >= 0x40) return 0x3E;
    if (v < -0x40) return 0xBE;
    return uint8_t(v);
}

// The elastic exchange of one axis' speeds (0x4E5C a, 0x4E5D b) into
// 0x4E5E (a) and 0x4E5F (b).
static void Exchange(int a, int b) { // 0x128B0
    int16_t m = int16_t(int8_t(G8(0x51B8 + b) - G8(0x51B8 + a)));
    int16_t dv = int16_t(int8_t(G8(0x4E5D) - G8(0x4E5C)));
    int32_t p = int32_t(m) * dv;
    int16_t sum = int16_t(int8_t(uint8_t(G8(0x51B8 + b) + G8(0x51B8 + a) + 1)));
    int16_t q = int16_t(p / sum);
    G8(0x4E5E) = ClampSpeed(int8_t(uint8_t(q + G8(0x4E5D))));
    G8(0x4E5F) = ClampSpeed(int8_t(uint8_t(q + G8(0x4E5C))));
}

// How hard: 0 (a spin), 4 (damage), 8 (double damage).
static int Severity(uint8_t v1, uint8_t v2) { // 0x12902
    G8(0x4E58) = int8_t(v1) < 0 ? 0xFF : 0;
    G8(0x4E5A) = v1;
    G8(0x4E59) = int8_t(v2) < 0 ? 0xFF : 0;
    uint8_t d = uint8_t(v2 - v1);
    int8_t s = int8_t(G8(0x4E59) - G8(0x4E58));
    if (s >= 0) {
        if (d < 8) return 0;
        return d < 0x1E ? 4 : 8;
    }
    if (d >= 0xF8) return 0;
    return d >= 0xE2 ? 4 : 8;
}

static void Damage(int car) { // 0x12896
    if (!G8(0x4E54 + car)) G8(0x519E + car) = uint8_t(G8(0x519E + car) - 1);
}

static void Effect(int kind, int car) { // table 0x12876
    if (kind == 0) G8(0x4F4E + car) = uint8_t((G8(0x4F4E + car) + 1) & 0x1F); // 0x12882
    else if (kind == 4) Damage(car);                                          // 0x12894
    else {                                                                    // 0x128AA
        Damage(car);
        Damage(car);
    }
}

static void Crash(int a, int b) { // 0x12764
    Sfx(0xC, a);
    G8(0x5314 + a) = 0;
    G8(0x5314 + b) = 0;
    G8(0x4F90 + a) = 0;
    G8(0x4F90 + b) = uint8_t(a); // (the original stores the car number here)
    uint8_t faster = G8(0x41DE + b) >= G8(0x41DE + a) ? 1 : 0;
    G8(0x4E54 + b) = faster;
    G8(0x4E54 + a) = faster ^ 1;
    G8(0x4E5C) = G8(0x4200 + a);
    G8(0x4E5D) = G8(0x4200 + b);
    Exchange(a, b);
    G8(0x4200 + a) = G8(0x4E5E);
    G8(0x4200 + b) = G8(0x4E5F);
    Effect(Severity(G8(0x4E5E), G8(0x4E5C)), G8(0x4E52));
    Effect(Severity(G8(0x4E5F), G8(0x4E5D)), G8(0x4E53));
    a = G8(0x4E52);
    b = G8(0x4E53);
    G8(0x4E5C) = G8(0x4204 + a);
    G8(0x4E5D) = G8(0x4204 + b);
    Exchange(a, b);
    G8(0x4204 + a) = G8(0x4E5E);
    G8(0x4204 + b) = G8(0x4E5F);
    G8(0x4200 + a) = uint8_t(G8(0x4200 + a) - 2);
    G8(0x4204 + a) = uint8_t(G8(0x4204 + a) + 2);
    G8(0x4200 + b) = uint8_t(G8(0x4200 + b) + 2);
    G8(0x4204 + b) = uint8_t(G8(0x4204 + b) - 2);
    G8(0x4F90 + a) = 0xA;
    FixDamage();
    FixDamage();
}

void CarCollisions() { // 0x1265C
    for (int c = 3; c >= 0; c--)
        if (G8(0x4F64 + c)) G8(0x4F64 + c) = uint8_t(G8(0x4F64 + c) - 1);
    G8(0x4E52) = 0;
    G8(0x4E53) = 1;
    for (;;) {
        int a = G8(0x4E52), b = G8(0x4E53);
        if (!(G8(0x4F64 + a) | G8(0x4F64 + b)) && G8(0x519E + a) && G8(0x519E + b) && G8(0x51B0 + a) &&
            G8(0x51B0 + b)) {
            int16_t dx = int16_t(G16(0x4224 + a * 4) - G16(0x4224 + b * 4));
            int16_t dy = int16_t(G16(0x423C + a * 4) - G16(0x423C + b * 4));
            int8_t dz = int8_t(G8(0x4D46 + a) - G8(0x4D46 + b));
            if (dx < 0) dx = int16_t(-dx);
            if (dy < 0) dy = int16_t(-dy);
            if (dz < 0) dz = int8_t(-dz);
            if (dx < 0xE && dy < 7 && dz < 4) {
                G8(0x4F64 + a) = 0xF;
                G8(0x4F64 + b) = 0xF;
                Crash(a, b);
            }
        }
        G8(0x4E53) = uint8_t(G8(0x4E53) + 1);
        if (G8(0x4E53) < 4) continue;
        G8(0x4E52) = uint8_t(G8(0x4E52) + 1);
        G8(0x4E53) = uint8_t(G8(0x4E52) + 1);
        if (G8(0x4E53) >= 4) return;
    }
}

} // namespace game
