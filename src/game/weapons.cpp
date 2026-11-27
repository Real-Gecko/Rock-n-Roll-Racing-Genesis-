// The cars' weapons (forward weapon, rear drop, mines, the fourth kind,
// the jump), respawn after a wreck, the end of the race.
//
// Objects: 24 slots; 0x65AA active, 0x65DA their handler (a 68000 code
// address), 0x663A/0x669A x/y (16.16), 0x66FA height, 0x672A/0x675A/
// 0x678A speeds, 0x681A owner car, 0x687A tile, 0x68AA attributes,
// 0x68DA sprite size. 0x6926 the slot being set up (word offset), 0x6928
// the same as a long offset.
#include "game.hpp"

namespace game {

static void NewObject(int slot, uint32_t handler) { // 0xD16A
    G16(0x65A8) = uint16_t(G16(0x65A8) + 1);
    G32(0x65DA + slot * 2) = handler;
    G16(0x65AA + slot) = 1;
    G16(0x681A + slot) = G8(0x4EA1);
    G16(0x68DA + slot) = 5;
}

// The object at the car (offset by the aim of kind `forward`).
void ObjectAtCar(int kind, int car) { // 0xD19E
    CarAim(kind == 1 ? 0 : 1, car); // 0xD28A
    int w = G16(0x6926);
    G16(0x66FA + w) = uint16_t(G8(0x4D46 + car) + 1);
    int l = G16(0x6928);
    G32(0x663A + l) = (uint32_t(G16(0x3A54)) << 16) + G32(0x4224 + car * 4);
    G32(0x669A + l) = (uint32_t(G16(0x3A56)) << 16) + G32(0x423C + car * 4);
}

static bool Mirrored(int car) {
    uint8_t d = G8(0x4F4E + car);
    return d >= 8 && d < 0x18;
}

// The speed table index for the car's frame.
static int AimIndex(int car) { // 0xD1FE
    uint8_t f = G8(0x4E18 + car);
    return md::rd8((Mirrored(car) ? 0xD2F0 : 0xD31D) + f) * 2;
}

// Sets the object's attributes (flip) from the car's frame; returns the
// tile table index.
static int ObjectFlip(int car) { // 0xD110
    int d2 = G8(0x4E18 + car) * 2;
    uint8_t a = md::rd8(0xD34A + d2);
    if (!(int8_t(G8(0x4F4E + car)) >= 8 && int8_t(G8(0x4F4E + car)) < 0x18)) a ^= 8;
    int idx = md::rd8(0xD3A4 + (d2 >> 1)) * 2;
    G16(0x68AA + G16(0x6926)) = uint16_t(a << 8);
    return idx;
}

static void ObjectRise(int car) { // 0xD240
    int f = G8(0x4E18 + car) * 2;
    G16(0x678A + G16(0x6926)) = md::rd16(0xD4D2 + f);
}

// Backwards: the speeds and the flip reversed.
static void ObjectBackwards(int kind) { // 0xD260
    if (kind == 1) return;
    int w = G16(0x6926);
    G16(0x672A + w) = uint16_t(-G16(0x672A + w));
    G16(0x675A + w) = uint16_t(-G16(0x675A + w));
    G16(0x678A + w) = uint16_t(-G16(0x678A + w));
    G16(0x68AA + w) ^= 0x800;
}

static bool TakeSlot() {
    int slot;
    if (!FreeObjectSlot(slot)) return false;
    G16(0x6926) = uint16_t(slot);
    G16(0x6928) = uint16_t(slot * 2);
    return true;
}

// The forward weapon (missiles/beams).
static void Weapon1(int car) { // 0xCDF4
    if (!G8(0x5156 + car)) {
        ShowMessage(8, car);
        return;
    }
    if (G8(0x5122 + car)) return;
    G8(0x3A10 + car) = uint8_t(G8(0x3A10 + car) + 5);
    if (!TakeSlot()) return;
    NewObject(G16(0x6926), 0xF7D6);
    int i = AimIndex(car);
    int w = G16(0x6926);
    G16(0x672A + w) = md::rd16(0xD3D2 + i);
    G16(0x675A + w) = md::rd16(0xD412 + i);
    ObjectRise(car);
    PlaySfx(8);
    if (!G16(0x3A22)) G8(0x5156 + car) = uint8_t(G8(0x5156 + car) - 1);
    G8(0x5122 + car) = 4;
    int kind = G8(0x5176 + car);
    ObjectAtCar(kind, car);
    int t = ObjectFlip(car);
    G16(0x687A + G16(0x6926)) = md::rd16(0xD290 + t);
    ObjectBackwards(G8(0x5176 + car));
}

static void Weapon4(int car) { // 0xCECC
    if (!G8(0x5162 + car)) {
        ShowMessage(8, car);
        return;
    }
    if (G8(0x512A + car)) return;
    G8(0x3A10 + car) = uint8_t(G8(0x3A10 + car) + 5);
    if (!TakeSlot()) return;
    int w = G16(0x6926);
    // (the original indexes these three by the slot in d1: the same here)
    G16(0x687A + w) = 0x6A8;
    G16(0x68AA + w) = 0x8000;
    G16(0x68DA + w) = 5;
    NewObject(w, 0xF852);
    int i = AimIndex(car);
    G16(0x672A + w) = md::rd16(0xD452 + i);
    G16(0x675A + w) = md::rd16(0xD492 + i);
    G16(0x678A + w) = 0;
    PlaySfx(8);
    if (!G16(0x3A22)) G8(0x5162 + car) = uint8_t(G8(0x5162 + car) - 1);
    G8(0x512A + car) = 4;
    ObjectAtCar(G8(0x5182 + car), car);
}

static void Weapon2(int car) { // 0xCF96
    if (!G8(0x515E + car)) {
        ShowMessage(8, car);
        return;
    }
    if (G8(0x5126 + car)) return;
    G8(0x3A10 + car) = uint8_t(G8(0x3A10 + car) + 5);
    if (!TakeSlot()) return;
    NewObject(G16(0x6926), 0xFBCC);
    int i = AimIndex(car);
    int w = G16(0x6926);
    G16(0x672A + w) = md::rd16(0xD452 + i);
    G16(0x675A + w) = md::rd16(0xD492 + i);
    ObjectRise(car);
    PlaySfx(4);
    if (!G16(0x3A22)) G8(0x515E + car) = uint8_t(G8(0x515E + car) - 1);
    G8(0x5126 + car) = 5;
    ObjectAtCar(G8(0x517E + car), car);
    int t = ObjectFlip(car);
    G16(0x687A + G16(0x6926)) = md::rd16(0xD2B0 + t);
    ObjectBackwards(G8(0x517E + car));
}

// The mine (dropped where the car is).
static void Weapon3(int car) { // 0xD062
    if (!G8(0x5166 + car)) {
        ShowMessage(8, car);
        return;
    }
    if (G8(0x512E + car)) return;
    if (!TakeSlot()) return;
    int w = G16(0x6926);
    G16(0x672A + w) = 0;
    G16(0x675A + w) = 0;
    G16(0x678A + w) = 0;
    G16(0x687A + w) = 0x6AC;
    G16(0x68AA + w) = 0x8000;
    G16(0x68DA + w) = 5;
    NewObject(w, 0xFD08);
    PlaySfx(7);
    if (!G16(0x3A22)) G8(0x5166 + car) = uint8_t(G8(0x5166 + car) - 1);
    G8(0x512E + car) = 4;
    ObjectAtCar(G8(0x5186 + car), car);
}

static void Jump(int car) { // 0xD52C
    if (G8(0x4F52 + car)) return;
    if (!G8(0x516E + car)) {
        ShowMessage(8, car);
        return;
    }
    PlaySfx(0xF);
    G8(0x516E + car) = uint8_t(G8(0x516E + car) - 1);
    G8(0x4F4A + car) = uint8_t(G8(0x4F4A + car) + 0x64);
}

static void Tick(U8 v) {
    if (v) v = uint8_t(v - 1);
}

void Weapons(int car) { // 0xCD3E
    if (G8(0x4EC0) || !G8(0x51B0 + car)) return;
    Tick(G8(0x5122 + car));
    Tick(G8(0x5126 + car));
    Tick(G8(0x512E + car));
    Tick(G8(0x512A + car));
    if (G8(0x5176 + car)) Weapon1(car);
    if (G8(0x517E + car)) Weapon2(car);
    if (G8(0x5186 + car)) Weapon3(car);
    if (G8(0x5182 + car)) Weapon4(car);
    if (G8(0x518E + car)) Jump(car);
}

// --- wrecks ----------------------------------------------------------------

static void Respawn(int car) { // 0xD5B6
    G8(0x519E + car) = md::rd8(0xDE48 + G8(0x50D2 + car));
    G8(0x511E + car) = 0;
    G8(0x4200 + car) = 0;
    G8(0x4204 + car) = 0;
    G8(0x4E4C + car) = 0;
    uint8_t h = G8(0x4D4C + car);
    G8(0x4E80 + car) = h;
    if (G8(0x41A8 + car)) {
        // It fell off: dropped back from above.
        G8(0x41A8 + car) = 0;
        G8(0x4F5E + car) = 0;
        G8(0x4F98 + car) = 0;
        h = uint8_t(h + 0x10);
        G8(0x4D46 + car) = h;
        G8(0x4EF6 + car) = h;
        G8(0x4EFA + car) = 0;
        G8(0x4F4A + car) = 5;
        G8(0x4F52 + car) = 1;
        G16(0x39FE) = 0x258;
    } else {
        G8(0x4D46 + car) = h;
        G8(0x4EF6 + car) = h;
        G8(0x4EFA + car) = 0;
        G8(0x4F4A + car) = 0;
        G8(0x4F52 + car) = 0;
    }
    uint8_t cell = G8(0x4EFE + car);
    uint8_t d = uint8_t(((G8(0x4D9C + cell) - cell + 8) & 0xFF) >> 1);
    G8(0x4F4E + car) = md::rd8(0xD6A8 + d);
}

static void RespawnTick(int car) { // 0xD57E
    if (G8(0x41A4 + car) || !G8(0x51B0 + car)) return;
    U8 t = G8(0x5192 + car);
    if (!t) return;
    t = uint8_t(t - 1);
    if (t == 0) Respawn(car);
    else if (t == 3) SetCarPalette(0, car);
}

void Respawns() { // 0xD56A
    for (int car = 0; car < 4; car++) RespawnTick(car);
}

static void WreckTick(int car) { // 0xD6C6
    int w = car * 2;
    U8 boom = G8(0x4F94 + car);
    if (boom) {
        boom = uint8_t(boom - 1);
        if (boom) return;
        G16(0x4E10 + w) = HiddenY();
        G16(0x4E00 + w) = HiddenY();
        G8(0x5192 + car) = 0x28;
        G8(0x4F5A + car) = 0;
    }
    if (G8(0x5192 + car)) return;
    if (G8(0x4E2E)) {
        uint8_t k = G8(0x4F56 + car);
        bool fall = true;
        if (!k) {
            if (G8(0x4F52 + car) || G8(0x4F02 + car) != 0x17) fall = false;
            else k = 0xB;
        }
        if (fall) {
            FallOff(k, car); // 0xDB88
            if (!G8(0x4F56 + car)) {
                G8(0x41A4 + car) = 1;
                G8(0x41A8 + car) = 1;
                G8(0x4F98 + car) = 1;
            }
        }
    }
    if (!G8(0x4F98 + car) && G8(0x519E + car)) return;
    Explode(car); // 0xDBD4
    G8(0x4F94 + car) = 0xA;
    G8(0x519E + car) = 0;
    G8(0x4F98 + car) = 0;
    G8(0x4200 + car) = 0;
    G8(0x4204 + car) = 0;
    G8(0x41DE + car) = 0;
    G8(0x6936) = uint8_t((G8(0x6936) + 1) & 3);
    SetCarPalette(2, car);
    PlaySfx(9);
}

void Wrecks() { // 0xD6B2
    for (int car = 0; car < 4; car++) WreckTick(car);
}

// The race is over when the players are out (or, in the demo, any car
// finished); then a pause, then the race ends.
void RaceEndCheck() { // 0xD7DA
    if (G8(0x4ECD) && !SoundBusy()) {
        G8(0x4EBF) = uint8_t(G8(0x4EBF) - 1);
        if (G8(0x4EBF)) return;
        EndRace();
    }
    uint8_t n = G8(0x4ECE);
    if (n == 0) {
        if (G8(0x4EBE)) G8(0x4ECD) = 1;
    } else if (n == 2) {
        if (!G16(0x51B0)) G8(0x4ECD) = 1;
    } else if (!G8(0x51B0)) {
        G8(0x4ECD) = 1;
    }
    if (G8(0x4EBE)) return;
    for (int car = 0, bit = 1; car < 4; car++, bit <<= 1)
        if (!G8(0x51B0 + car) && G8(0x519E + car)) G8(0x4EBE) |= uint8_t(bit);
}

} // namespace game
