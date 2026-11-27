// The track's data (from its resource), the cars' race state, the track
// palette rotations.
#include "game.hpp"

namespace game {

// The track resource unpacked at 0xFF8458: 64 cells of 16 bytes (the
// track map) to 0xFF0000, then four 64-byte tables and a 16-byte one.
static void LoadTrackData(uint32_t a) { // 0xBBCC
    auto copy = [&](uint32_t dst, int longs) {
        for (int i = 0; i < longs; i++, a += 4, dst += 4) md::wr32(dst, md::rd32(a));
    };
    copy(0xFF0000, 0x100);
    copy(GA(0x4D9C), 0x10);
    copy(GA(0x5044), 0x10);
    copy(GA(-0x7C00), 0x10);
    copy(GA(0x5084), 4);
    G8(-0x7BBE) = md::rd8(a++);
    G8(-0x7BBD) = md::rd8(a++);
    G8(-0x7BC0) = md::rd8(a++);
    G8(-0x7BBF) = 4;
}

void LoadTrack(int track) { // 0x73D0
    ResLoad(uint16_t(track - 1 + 0x6B), GA(-0x7BA8));
    LoadTrackData(GA(-0x7BA8));
}

// The last checkpoint index (0x5084 is 0xFF-terminated) for car d1.
static uint8_t LastCheckpoint() { // 0xBC26
    int i = 0;
    while (int8_t(G8(0x5084 + i)) >= 0) i++;
    return uint8_t(i - 1);
}

// Rotates palette colours [from, to] by one (dir from table 0xBD10).
static void RotateUp(int k) { // 0xBC9E
    int lo = md::rd16(0xBCF4 + k * 2), hi = md::rd16(0xBD02 + k * 2);
    uint32_t p = palette;
    uint16_t last = md::rd16(p + hi);
    int i = hi;
    for (i -= 2; i >= lo; i -= 2) md::wr16(p + i + 2, md::rd16(p + i));
    md::wr16(p + i + 2, last);
}

static void RotateDown(int k) { // 0xBCC8
    int lo = md::rd16(0xBCF4 + k * 2), hi = md::rd16(0xBD02 + k * 2);
    uint32_t p = palette;
    uint16_t first = md::rd16(p + lo);
    int i = lo;
    for (i += 2; i <= hi; i += 2) md::wr16(p + i - 2, md::rd16(p + i));
    md::wr16(p + i - 2, first);
}

static void Rotate(int k) { // 0xBC7E
    if (int8_t(md::rd8(0xBD10 + k)) < 0) RotateDown(k);
    else RotateUp(k);
}

// The track's colour rotations (0x39A0: rotation numbers, 0xFF ends;
// 0x39C0: delays).
void TrackPaletteCycle() { // 0xBC46
    for (int i = 0;; i++) {
        int8_t k = int8_t(G8(0x39A0 + i));
        if (k < 0) return;
        if (G8(0x39C0 + i)) {
            G8(0x39C0 + i) = uint8_t(G8(0x39C0 + i) - 1);
            continue;
        }
        G8(0x39C0 + i) = md::rd8(0xBD17 + k);
        Rotate(k);
    }
}

// The car's damage level from its armour class (table 0xDE48).
static uint8_t StartDamage(int car) { return md::rd8(0xDE48 + G8(0x50D2 + car)); } // 0xC16A

static void CarReset(int car) { // 0xBE04
    uint8_t up = demo_mode ? 7 : 0;
    for (int off : {0x5152, 0x5156, 0x515E, 0x5166, 0x5162, 0x515A, 0x516A, 0x516E}) G8(off + car) = up;
    G8(0x42A6 + car) = 0xFF;
    G8(0x42AA + car) = 0xFF;
    G8(0x51B8 + car) = 5;
    G8(0x51B0 + car) = G8(-0x7BC0);
    G8(0x4EEE + car) = 8;
    G8(0x51BC + car) = 8;
    for (int off : {0x3A08, 0x3A0C, 0x3A10, 0x51C0, 0x51B4, 0x4F06}) G8(off + car) = 0;
    G8(0x4F0A + car) = LastCheckpoint();
    for (int off : {0x4F0E, 0x4F12, 0x41A4, 0x41A8, 0x4EF6, 0x4EFA, 0x4F46, 0x4F70, 0x4F74, 0x4FA0, 0x4FA4,
                    0x4FA8, 0x4FB0, 0x4FB4, 0x4FB8, 0x4D5C, 0x4ED2, 0x4EF2, 0x4E80, 0x4E4C, 0x5192, 0x4D54,
                    0x4F98, 0x4F68, 0x4F64, 0x4F52, 0x4F56, 0x4F5A, 0x4F5E, 0x4F4A, 0x4E30, 0x4E34, 0x41DE,
                    0x4200, 0x4204, 0x4F6C, 0x4F8C, 0x510A, 0x4F90, 0x5314, 0x4F94, 0x5116, 0x511A, 0x511E,
                    0x5122, 0x5126, 0x512A, 0x512E, 0x4D46, 0x4D4C, 0x4D7C, 0x4D80, 0x5112})
        G8(off + car) = 0;
    if (!G8(0x50EA + car)) {
        // A player's car.
        G8(0x50F2 + car) = G8(0x3900 + car);
        G8(0x519E + car) = StartDamage(car);
        PlayerCarStats(car); // 0xDF00
        DriverBonus(car);    // 0x72F2
        return;
    }
    // A computer driver: colour, car and its upgrades by planet/division.
    int n = G8(0x50F6);
    G8(0x50F2 + car) = md::rd8(0xDE76 + n);
    G8(0x50F6) = uint8_t(n + 1);
    uint8_t k = uint8_t(((G8(0x395E) * 2 + G8(0x395F)) * 4) + G8(0x50F7));
    uint8_t c = md::rd8(0xDE8F + k);
    G8(0x50C6 + car) = c;
    G8(0x50F7) = uint8_t(G8(0x50F7) + 1);
    G8(0x50F8 + car) = md::rd8(0xDEBF + c);
    G8(0x50FC + car) = md::rd8(0xDEC4 + c);
    G8(0x5100 + car) = md::rd8(0xDEC9 + c);
    if (attract) {
        G8(0x50D2 + car) = 3;
        G8(0x51A4 + car) = 0x2C;
        G8(0x51A8 + car) = 0xF0;
        G8(0x5196 + car) = 0xD0;
        G8(0x519A + car) = 8;
        G8(0x51AC + car) = 0x30;
    } else {
        AiCarStats(car); // 0xDFE2
    }
    G8(0x519E + car) = StartDamage(car);
}

void RaceSetup1() { // 0xBD20
    for (int off = 0x39D6; off <= 0x39DE; off += 2) G16(off) = 0;
    for (int car = 0; car < 4; car++) CarReset(car);
    G16(0x4E34) = 0;
    G16(0x3942) = 0;
    G16(0x3946) = 3;
    G16(0x3944) = 3;
    G8(0x4EBF) = 0xF;
    G8(0x4EC0) = md::rd8(0xDECE + demo_mode);
    G8(0x4ECD) = 0;
    G8(0x4EBE) = 0;
    G8(0x4E68) = 0;
    G8(0x4EBC) = 0;
    G32(0x4EB8) = 0;
    G8(0x6930) = 0;
    for (int off = 0x39F4; off <= 0x39FE; off += 2) G16(off) = 0;
    G16(0x3A04) = 0;
    G16(0x3A06) = 0;
    G16(0x3A00) = 0x78;
    G16(0x3A02) = 0x78;
    G32(0x7738) = 0;
    G16(0x4F24) = 0;
    G16(0x51EA) = 0;
    G16(0x528E) = 0;
    G16(0x65A8) = 0;
    G16(0x692E) = 0;
    for (int i = 0; i < 24; i++) G16(0x65AA + i * 2) = 0;
    G32(0x39A0) = md::rd32(0xDE5A + G8(0x395E) * 4);
    G32(0x39C0) = 0;
    G16(0x50E2) = 0;
    G16(0x51CE) = 0;
    G8(0x4EBD) = 0;
    G8(0x50E4) = 1;
}

} // namespace game

namespace game {

// A player's car: base stats by car (tables 0xE150..), plus the upgrades.
void PlayerCarStats(int car) { // 0xDF00
    int c = G8(0x50C6 + car);
    G8(0x51A4 + car) = md::rd8(0xE150 + c);
    G8(0x51A8 + car) = md::rd8(0xE155 + c);
    G8(0x5196 + car) = md::rd8(0xE15A + c);
    G8(0x519A + car) = md::rd8(0xE15F + c);
    G8(0x51AC + car) = md::rd8(0xE164 + c);
    int u = G8(0x50CA + car);
    G8(0x51A4 + car) = uint8_t(G8(0x51A4 + car) + md::rd8(0xE169 + u));
    G8(0x51A8 + car) = uint8_t(G8(0x51A8 + car) + md::rd8(0xE16D + u));
    u = G8(0x50CE + car);
    G8(0x5196 + car) = uint8_t(G8(0x5196 + car) + md::rd8(0xE171 + u));
    G8(0x519A + car) = uint8_t(G8(0x519A + car) + md::rd8(0xE175 + u));
    u = G8(0x50D6 + car);
    G8(0x51AC + car) = uint8_t(G8(0x51AC + car) + md::rd8(0xE179 + u));
    int p = G8(0x395E);
    G8(0x5196 + car) = uint8_t(G8(0x5196 + car) + md::rd8(0xE17D + p));
    // The original loads the planet's second table and then overwrites its
    // pointer with a4 + 0x519A: it adds that RAM byte to 0x5196 again.
    G8(0x5196 + car) = uint8_t(G8(0x5196 + car) + G8(0x519A + p));
}

static int StatIndex() { // 0xE144
    int i = G8(0x3984);
    G8(0x3984) = uint8_t(i + 6);
    return i;
}

// A computer car's stat: within the difficulty table's bounds around the
// players' value, plus its bonus.
static uint8_t AiStat(uint8_t p1, uint8_t p2) { // 0xE100
    uint8_t v = p1;
    if (!G8(0x50EB) && p2 < v) v = p2;
    uint32_t t = G32(0x3A4A);
    uint8_t lo = md::rd8(t + StatIndex());
    if (lo >= v) v = lo;
    int i = StatIndex();
    if (!G8(0x39D1)) {
        uint8_t hi = md::rd8(t + i);
        if (hi < v) v = hi;
    }
    return uint8_t(v + md::rd8(t + StatIndex()));
}

void AiCarStats(int car) { // 0xDFE2
    G8(0x3984) = G8(0x395E);
    int k = uint8_t(((G8(0x390F) * 2 + G8(0x395F)) << 2));
    G32(0x3A4A) = md::rd32((G8(0x4ECE) == 2 ? 0xE1A2 : 0xE18A) + k);
    G8(0x4EA1) = uint8_t(car);
    for (int off : {0x50D2, 0x51A4, 0x51A8, 0x5196, 0x519A, 0x51AC}) G8(off + car) = AiStat(G8(off), G8(off + 1));
    uint8_t lvl = AiStat(0, 0);
    for (int off : {0x5132, 0x513A, 0x5136, 0x513E, 0x5142, 0x5146, 0x514A, 0x514E}) G8(off + car) = lvl;
}

} // namespace game

namespace game {

// A weapon's charges from its level (the second weapon's doubled).
static void Charges(int item, int car) { // 0xF4DC
    int d2 = item * 4 + car;
    uint8_t v = G8(0x5132 + d2);
    if (d2 == 8 || d2 == 9) v = uint8_t(v * 2);
    G8(0x5152 + d2) = v;
}

// The cars' weapons charged as they first cross the start line (or at
// once with force).
void CarsSetup(int force) { // 0xF434
    for (int car = 3; car >= 0; car--) {
        if (!force) {
            if (G8(0x4ED2 + car)) continue;
            uint8_t t = G8(0x4F02 + car);
            bool line = false;
            if (t == 0x15) line = G8(0x4FB0 + car) >= 0x4F && G8(0x4FB0 + car) < 0x87;
            else if (t == 0x16) line = G8(0x4FB4 + car) >= 0x29 && G8(0x4FB4 + car) < 0x61;
            if (!line) continue;
            G8(0x4ED2 + car) = uint8_t(G8(0x4ED2 + car) + 1);
        }
        Charges(G8(0x50F8 + car), car);
        Charges(G8(0x50FC + car), car);
        Charges(G8(0x5100 + car) + 6, car);
        ChargesShown(car); // 0x13C30
    }
}

} // namespace game
