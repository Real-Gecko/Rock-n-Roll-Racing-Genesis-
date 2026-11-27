// Driving: each car's steering, acceleration, friction and slides. The
// original works on one car at a time through byte variables (0x4E6E
// forward speed, 0x4E6F sideways speed, 0x4E93/0x4E94 the velocity on
// the map axes, 0x4EA9 the direction 0-31...).
#include "game.hpp"

namespace game {

// Adds to a byte variable; true on a carry out.
static bool AddCarry(U8 v, uint8_t d) {
    unsigned s = unsigned(v) + d;
    v = uint8_t(s);
    return s > 0xFF;
}

static uint8_t Abs8(uint8_t v) { return int8_t(v) < 0 ? uint8_t(-v) : v; }

// The sine table at 0xC848 (words; index (dir/2 + 4) * 2 is the cosine).
static int16_t Sin(int byte_off) { return int16_t(md::rd16(0xC848 + byte_off)); }

// High byte of (a * sin_a + b * sin_b + 0x80), through 0x4E88 as the
// original.
static uint8_t Rotate(uint8_t a, int ia, uint8_t b, int ib) {
    int16_t v = int16_t(int8_t(a) * Sin(ia));
    G16(0x4E88) = uint16_t(v);
    v = int16_t(int16_t(int8_t(b) * Sin(ib)) + int16_t(G16(0x4E88)) + 0x80);
    G16(0x4E88) = uint16_t(v);
    return G8(0x4E88);
}

static uint8_t Clamp(uint8_t v) { // 0xC8B8
    if (v < G8(0x4EA5)) return v;
    if (v >= G8(0x4EA6)) return v;
    return int8_t(v) >= 0 ? G8(0x4EA5) : G8(0x4EA6);
}

// Steering: the computer turns toward its wanted direction (0x4E9D), a
// player by the pad (Left 0x4D64, Right 0x4D68, faster with 0x4D74).
static void Steer(int car) { // 0xC8D4
    if (G8(0x4F90 + car) || G8(0x4F52 + car) || !G8(0x4E6E)) return;
    if (G8(0x50EA + car)) {
        uint8_t d = (G8(0x4E9D) - G8(0x4EA9)) & 0x1F;
        if (!d) return;
        G8(0x4EA9) = uint8_t((d >= 0x10 ? G8(0x4EA9) - 1 : G8(0x4EA9) + 1) & 0x1F);
        return;
    }
    if (!G8(0x4D64 + car) && !G8(0x4D68 + car)) {
        G8(0x4E9F) = 0xFF;
        return;
    }
    uint8_t rate = G8(0x4D74 + car) ? 0xC8 : 0x80;
    if (!AddCarry(G8(0x4E9F), rate)) return;
    if (G8(0x4D68 + car)) G8(0x4EA9) = uint8_t(G8(0x4EA9) + 2);
    else if (G8(0x4D64 + car)) G8(0x4EA9) = uint8_t(G8(0x4EA9) - 2);
    else return;
    G8(0x4EA9) &= 0x1F;
}

// The speeds from the velocity, then the forces, then back.
static void Move(int car) { // 0xC494
    if (G8(0x4EC0)) return;
    if (!G8(0x519E + car)) return;
    G8(0x4EA8) = uint8_t(G8(0x4EA9) >> 1);
    G8(0x4EA6) = uint8_t(-G8(0x4EA5));
    G8(0x4EAE) = md::rd8(0xDE54 + G8(0x395E));
    G8(0x4E6A) = G8(0x5196 + car);
    G8(0x4E6B) = G8(0x519A + car);
    if (G8(0x4EC3)) {
        G8(0x4E6A) = 0xA;
        G8(0x4EC3) = uint8_t(G8(0x4EC3) - 1);
        G8(0x4EAE) = 0xFF;
    }
    if (!G8(0x4F52 + car)) {
        bool skip_slope = false;
        if (G8(0x4E8A) & 1) {
            uint8_t add = int8_t(G8(-0x7BBF)) >= 4 ? 0x80 : 0x40;
            bool c = AddCarry(G8(0x4E69), add);
            skip_slope = !c;
        }
        if (!skip_slope) {
            uint8_t t = G8(0x4E72);
            if (t == 4 || t == 5) {
                // On a slope: pulled down it.
                uint8_t k = uint8_t(((t - 4) << 5) + G8(0x4EA8));
                uint8_t m = SignApply(uint8_t(-G8(0x4E8A)), md::rd8(0xC878 + k));
                if (int8_t(G8(-0x7BBF)) >= 8) m = uint8_t(m << 1);
                G8(0x4E93) = uint8_t(G8(0x4E93) + m);
                m = SignApply(uint8_t(-G8(0x4E8A)), md::rd8(0xC888 + k));
                if (int8_t(G8(-0x7BBF)) >= 8) m = uint8_t(m << 1);
                G8(0x4E94) = uint8_t(G8(0x4E94) + m);
            }
        }
    }
    int dir = G8(0x4EA9);
    int cos_i = ((dir >> 1) + 4) * 2, sin_i = dir & 0xFE, xs_i = ((dir >> 1) + 8) * 2;
    G8(0x4E6E) = Rotate(G8(0x4E93), cos_i, G8(0x4E94), xs_i);
    if (!G8(0x4F52 + car)) {
        if (G8(0x4EAD)) return;
        if (!AddCarry(G8(0x4EA0), G8(0x4E6A))) return;
    }
    G8(0x4E6F) = Rotate(G8(0x4E93), sin_i, G8(0x4E94), cos_i);
    if (G8(0x4F52 + car)) {
        G8(0x4E6C) = 0;
        G8(0x4E6D) = 0;
        G8(0x4EA5) = 0x30;
        G8(0x4EA6) = 0xD0;
    } else {
        uint8_t d0 = Abs8(G8(0x4E6F));
        if (int8_t(d0) < 5) {
            G8(0x4E6D) = 0;
            G8(0x4E6F) = 0;
        } else {
            if (int8_t(d0) >= 0x19) {
                uint8_t c = G8(0x50C6 + car);
                if (c != 0 && c != 1) Sfx(0xA, car); // 0x129D2
                SkidMark(1, car);                    // 0x568A
            }
            d0 = G8(0x4E6B);
            if (int8_t(G8(0x4E6F)) >= 0) d0 = uint8_t(-d0);
            G8(0x4E6D) = d0;
        }
        if (G8(0x511E + car)) {
            // Nitro.
            if (int8_t(d0) >= 5) d0 = 5;
            d0 = uint8_t(d0 + G8(0x51A4 + car));
            if (int8_t(d0) >= 0x30) d0 = 0x30;
            G8(0x4EA5) = d0;
            G8(0x4EA6) = uint8_t(-d0);
            G8(0x4E6C) = 0xC;
        } else if (G8(0x4EAA)) {
            // Braking.
            if (!AddCarry(G8(0x4EA4), G8(0x4EA3))) {
                G8(0x4E6C) = 0;
            } else if (int8_t(Abs8(G8(0x4E6E))) < 5) {
                G8(0x4E6E) = 0;
                G8(0x4E6C) = 0;
            } else {
                G8(0x4E6C) = int8_t(G8(0x4E6E)) >= 0 ? 0xFA : 6;
            }
        } else if (G8(0x4EAB)) {
            // Accelerating.
            if (!AddCarry(G8(0x4EA4), G8(0x4EA3))) G8(0x4E6C) = 0;
            else G8(0x4E6C) = 3;
        } else {
            if (G8(0x4E8A)) return;
            if (Abs8(G8(0x4E6E)) < 5) {
                G8(0x4E6E) = 0;
                G8(0x4E6C) = 0;
            } else {
                G8(0x4E6C) = int8_t(G8(0x4E6E)) >= 0 ? G8(0x4EAE) : uint8_t(-G8(0x4EAE));
            }
        }
    }
    G8(0x4E6F) = uint8_t(G8(0x4E6F) + G8(0x4E6D));
    G8(0x4E6E) = uint8_t(G8(0x4E6E) + G8(0x4E6C));
    G8(0x4E6E) = Clamp(G8(0x4E6E));
    G8(0x4E6F) = Clamp(G8(0x4E6F));
    G8(0x4E93) = Rotate(G8(0x4E6E), cos_i, G8(0x4E6F), sin_i);
    G8(0x4E94) = Rotate(G8(0x4E6E), xs_i, G8(0x4E6F), cos_i);
}

static void CarDrive(int car) { // 0xC1CA
    G8(0x4EA1) = uint8_t(car);
    if (!G8(0x4F52 + car)) {
        G8(0x4EAB) = G8(0x4D70 + car);
        G8(0x4EAA) = G8(0x4D6C + car);
        if (!G8(0x51B0 + car)) {
            uint8_t t = G8(0x4EEE + car);
            bool dec = true;
            if (int8_t(t) < 2) {
                G8(0x4EAA) = uint8_t(G8(0x4EAA) + 1);
                if (t == 1) {
                    G8(0x511E + car) = 0;
                    if (!G8(0x4F94 + car)) SetCarPalette(1, car);
                } else {
                    dec = false;
                }
            }
            if (dec) G8(0x4EEE + car) = uint8_t(G8(0x4EEE + car) - 1);
        }
    }
    G8(0x4E9D) = G8(0x4D50 + car);
    G8(0x4E6E) = G8(0x41DE + car);
    G8(0x4EA9) = G8(0x4F4E + car);
    G8(0x4E9F) = G8(0x4F74 + car);
    Steer(car);
    G8(0x4F74 + car) = G8(0x4E9F);
    G8(0x4F4E + car) = G8(0x4EA9);
    G8(0x4E93) = G8(0x4200 + car);
    G8(0x4E94) = G8(0x4204 + car);
    G8(0x4E72) = G8(0x4F02 + car);
    G8(0x4E73) = G8(0x4EFE + car);
    G8(0x4E8A) = G8(0x4EF2 + car);
    G8(0x4EA0) = G8(0x4F70 + car);
    G8(0x4E69) = G8(0x4F46 + car);
    CarStatsLoad(car); // 0xDD1E
    G8(0x4EA4) = G8(0x4F6C + car);
    G8(0x4EAD) = G8(0x4F68 + car);
    G8(0x4EC3) = G8(0x4F90 + car);
    Move(car);
    G8(0x4F90 + car) = G8(0x4EC3);
    G8(0x4F6C + car) = G8(0x4EA4);
    G8(0x4F46 + car) = G8(0x4E69);
    G8(0x4F70 + car) = G8(0x4EA0);
    G8(0x41DE + car) = G8(0x4E6E);
    G8(0x4200 + car) = G8(0x4E93);
    G8(0x4204 + car) = G8(0x4E94);
}

void CarsDrive() { // 0xC17E
    uint8_t t = G8(0x4EC0);
    if (t) {
        G8(0x4EC0) = uint8_t(t - 1);
        if (G8(0x4EC0) == 0) {
            // The start.
            G8(0x4EBC) = uint8_t(G8(0x4EBC) + 1);
            for (int i = 0; i < 4; i++) G32(0x5172 + i * 4) = 0;
        } else if (t == 0x28) {
            G8(0x6934) ^= 1;
            Speech(G8(0x6934) ? 4 : 0x20);
        }
    }
    for (int car = 0; car < 4; car++) CarDrive(car);
}

// The cars' sprite frame from the direction (0x4E18) and mirroring
// (0x4E20); jumping cars lean by their height change.
static void CarFrameSet(int car) { // 0xC346
    uint8_t spin = G8(0x4F94 + car);
    if (spin) {
        G8(0x4E18 + car) = md::rd8(0xC369 + spin);
        G8(0x4E20 + car) = 0;
        return;
    }
    int8_t d0;
    if (!G8(0x4F52 + car)) {
        uint8_t h = G8(0x4EF2 + car);
        if (!h) {
            uint8_t dir = G8(0x4F4E + car);
            G8(0x4E18 + car) = md::rd8(0x69D5 + dir);
            G8(0x4E20 + car) = md::rd8(0x69F5 + dir);
            return;
        }
        d0 = int8_t(h << 1);
    } else {
        if (G8(0x4F56 + car)) {
            d0 = -4;
        } else {
            uint8_t v = uint8_t(G8(0x4F4A + car) + 0x80);
            if (v < 0x70) d0 = -4;
            else if (v < 0x74) d0 = -3;
            else if (v < 0x78) d0 = -2;
            else if (v < 0x7C) d0 = -1;
            else if (v < 0x84) {
                uint8_t dir = G8(0x4F4E + car);
                G8(0x4E18 + car) = md::rd8(0x69D5 + dir);
                G8(0x4E20 + car) = md::rd8(0x69F5 + dir);
                return;
            } else if (v < 0x88) d0 = 1;
            else if (v < 0x8C) d0 = 2;
            else if (v < 0x90) d0 = 3;
            else d0 = 4;
        }
        uint8_t dir = G8(0x4F4E + car);
        if (int8_t(dir) >= 8 && int8_t(dir) < 0x18) d0 = int8_t(-d0);
    }
    d0 = int8_t(d0 + 4);
    if (d0 >= 5) d0--;
    uint8_t k = uint8_t((uint8_t(d0) << 5) + G8(0x4F4E + car));
    G8(0x4E18 + car) = uint8_t(md::rd8(0xDD48 + k) + 0xC);
    G8(0x4E20 + car) = md::rd8(0x69F5 + G8(0x4F4E + car));
}

void CarFrames() { // 0xC32C
    for (int car = 0; car < 4; car++) CarFrameSet(car);
}

} // namespace game

namespace game {

// A car's move for the frame: weapons, height and jumps, the track
// (surface, checkpoints), collisions with the scenery.
static void CarMove(int car) { // 0xC9A0
    G8(0x4EA1) = uint8_t(car);
    G8(0x4EEA + car) = G8(0x4EDE + car);
    G8(0x4EE2 + car) = G8(0x4ED6 + car);
    G8(0x4EE6 + car) = G8(0x4EDA + car);
    G8(0x4EDE + car) = G8(0x4F84 + car);
    G8(0x4ED6 + car) = G8(0x4FB0 + car);
    G8(0x4EDA + car) = G8(0x4FB4 + car);
    Weapons(car);
    G8(0x4E98) = G8(0x4EF6 + car);
    G8(0x4E99) = G8(0x4EFA + car);
    G8(0x4E8D) = G8(0x4F4A + car);
    G8(0x4E95) = G8(0x4F52 + car);
    G16(0x4E84) = G16(0x4224 + car * 4);
    G16(0x4E86) = G16(0x423C + car * 4);
    G8(0x4E93) = G8(0x4200 + car);
    G8(0x4E94) = G8(0x4204 + car);
    G8(0x4E8C) = G8(0x4EF2 + car);
    G8(0x4EA9) = G8(0x4F4E + car);
    G8(0x4E44) = G8(0x4F98 + car);
    G8(0x4E46) = G8(0x519E + car);
    G8(0x4EC5) = G8(0x51AC + car);
    CarHeight(car);
    G8(0x4E80 + car) = G8(0x4E7E);
    G8(0x4200 + car) = G8(0x4E93);
    G8(0x4204 + car) = G8(0x4E94);
    G8(0x4FB0 + car) = uint8_t(G16(0x4E76));
    G8(0x4FB4 + car) = uint8_t(G16(0x4E78));
    G8(0x4E45) = G8(0x4E95);
    G8(0x4EAD) = G8(0x4F68 + car);
    G8(0x4E9D) = G8(0x4D50 + car);
    G16(0x4E40) = G16(0x4FBC + car * 2);
    G8(0x4E9E) = G8(0x50EA + car);
    G8(0x4E6E) = G8(0x41DE + car);
    G8(0x4E48) = G8(0x4FA0 + car);
    G8(0x4E49) = G8(0x4FA4 + car);
    G8(0x4D61) = G8(0x4FAC + car);
    TrackCell(car);       // 0x12238
    G8(0x4F62) = G8(0x4F5E + car);
    G8(0x4FAC + car) = G8(0x4D61);
    Scenery(car);         // 0x1126C
    G8(0x4F5E + car) = 0;
    G8(0x4FA8 + car) = G8(0x4E4A);
    G8(0x4FA0 + car) = G8(0x4E48);
    G8(0x4FA4 + car) = G8(0x4E49);
    G8(0x4D50 + car) = G8(0x4E9D);
    G8(0x519E + car) = G8(0x4E46);
    G16(0x4FBC + car * 2) = G16(0x4E40);
    if (G8(0x4EC4) || G8(0x4E47)) {
        G8(0x4D54 + car) = 0;
        FixDamage();
    }
    G8(0x4F98 + car) = G8(0x4E44);
    G8(0x4EB0) = G8(0x4F78 + car);
    uint8_t racing = G8(0x51B0 + car);
    G8(0x4EB1) = racing;
    G8(0x4ED0) = racing;
    G8(0x4EB3) = G8(0x4F80 + car);
    G8(0x4EB2) = G8(0x4F7C + car);
    G8(0x4EB4) = G8(0x4F84 + car);
    G8(0x4EB5) = G8(0x4F88 + car);
    G8(0x4EC6) = G8(0x4F9C + car);
    G8(0x4EC7) = G8(0x4FB8 + car);
    G8(0x4F22) = G8(0x4F06 + car);
    G8(0x4E4A) = G8(0x4FA8 + car);
    G8(0x4EA1) = uint8_t(car);
    Checkpoints(car);     // 0x12280
    car = G8(0x4EA1);
    G8(0x4F06 + car) = G8(0x4F22);
    G8(0x4FB8 + car) = G8(0x4EC7);
    G8(0x4F9C + car) = G8(0x4EC6);
    G8(0x4F88 + car) = G8(0x4EB5);
    G8(0x4F84 + car) = G8(0x4EB4);
    G8(0x4F7C + car) = G8(0x4EB2);
    G8(0x4F80 + car) = G8(0x4EB3);
    G8(0x4F78 + car) = G8(0x4EB0);
    G8(0x4F68 + car) = G8(0x4EAD);
    G8(0x4F4E + car) = G8(0x4EA9);
    G8(0x4200 + car) = G8(0x4E93);
    G8(0x4204 + car) = G8(0x4E94);
    G8(0x4EFE + car) = G8(0x4E73);
    G8(0x4F02 + car) = G8(0x4E72);
    G8(0x4EF2 + car) = G8(0x4E8A);
    G8(0x4EF6 + car) = G8(0x4E98);
    G8(0x4EFA + car) = G8(0x4E99);
    uint8_t vz = G8(0x4E8E);
    if (vz >= 0x21 && vz < 0xE0) vz = vz >= 0x80 ? 0xE0 : 0x20;
    G8(0x4F4A + car) = vz;
    G8(0x4F52 + car) = G8(0x4E95);
    G8(0x4D4C + car) = G8(0x4E9B);
    G8(0x4D46 + car) = G8(0x4E9A);
    racing = G8(0x4EB1);
    G8(0x51B0 + car) = racing;
    if (!racing && racing != G8(0x4ED0)) {
        G8(0x51BC + car) = G8(0x4E68);
        G8(0x4E68) = uint8_t(G8(0x4E68) + 1);
    }
}

void CarsMove() { // 0xC97A
    for (int car = 0; car < 4; car++) CarMove(car);
    CarsAfterMove(); // 0xE85E
}

} // namespace game
