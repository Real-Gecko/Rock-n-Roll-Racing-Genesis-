// The objects' behaviours: missiles, homing missiles, the scatter pack,
// smoke, explosions, wreck debris. Each object's handler (0x65DA, a 68000
// code address in the original) is the state it runs next frame; the
// handlers keep the original's addresses as their state ids.
//
// Per slot (word offset w = 0x6926, long offset 0x6928): 0x67BA timer,
// 0x67EA counter, 0x681A owner car (0x270F = anybody), 0x684A target.
#include "game.hpp"

namespace game {

static int W() { return G16(0x6926); }
static int L() { return G16(0x6928); }
static void Next(uint32_t handler) { G32(0x65DA + W() * 2) = handler; }

static void Remove() {
    G16(0x65A8) = uint16_t(G16(0x65A8) - 1);
    G16(0x65AA + W()) = 0;
}

static uint16_t Abs16(int16_t v) { return uint16_t(v < 0 ? -v : v); } // 0xF7CE

// Speed into position and height (not below 0).
static void ObjectMove() { // 0xF784
    int w = W(), l = L();
    G32(0x663A + l) = G32(0x663A + l) + uint32_t(int32_t(int16_t(G16(0x672A + w))) << 8);
    G32(0x669A + l) = G32(0x669A + l) + uint32_t(int32_t(int16_t(G16(0x675A + w))) << 8);
    int16_t h = int16_t(G16(0x678A + w) + G16(0x66FA + w));
    if (h < 0) h = 0;
    G16(0x66FA + w) = uint16_t(h);
}

// The ground under the object (0x692A).
static uint16_t ObjectGround() { // 0xF5EC
    int l = L();
    G16(0x4E84) = G16(0x663A + l);
    G16(0x4E86) = G16(0x669A + l);
    GroundAtPublic();
    G16(0x692A) = G8(0x4E7E);
    return G16(0x692A);
}

// Keeps the object above the ground (and falling at most `fall`).
static void KeepAbove(int fall) { // 0xFCD0
    G16(0x3A52) = uint16_t(fall + 1);
    int w = W();
    int16_t d = int16_t(G16(0x66FA + w) - G16(0x692A));
    if (d < 0 || uint16_t(d) < G16(0x3A52)) {
        G16(0x66FA + w) = uint16_t(G16(0x692A) + 1);
        return;
    }
    // The original subtracts the ROM word at 0x3A52 here (an absolute
    // address where a4 + 0x3A52 was meant).
    G16(0x66FA + w) = uint16_t(G16(0x66FA + w) - md::rd16(0x3A52) + 1);
}

// A car within (d5, d6, d7) of the object.
static bool Near(int car, int d5, int d6, int d7) { // 0xF6BA
    G16(0x3A52) = uint16_t(car);
    int l = L(), w = W();
    if (int16_t(Abs16(int16_t(G16(0x4224 + car * 4) + 8 - G16(0x663A + l)))) >= d5) return false;
    if (int16_t(Abs16(int16_t(G16(0x423C + car * 4) + 0xC - G16(0x669A + l)))) >= d6) return false;
    if (int16_t(Abs16(int16_t(G8(0x4D46 + car) - G16(0x66FA + w)))) >= d7) return false;
    return true;
}

static bool Alive(int car) { return G8(0x519E + car) && G8(0x51B0 + car); }

static bool HitAnyBut(int except) { // 0xF61A
    G8(0x4E52) = uint8_t(except);
    for (int car = 0; car < 4; car++) {
        if (car == G8(0x4E52) || !Alive(car)) continue;
        if (Near(car, 0x10, 0x14, 0xA)) {
            G16(0x692C) = uint16_t(car);
            return true;
        }
    }
    return false;
}

static bool HitPlayers() { // 0xF674 (cars 0 and 2)
    for (int car = 0; car < 4; car += 2) {
        if (!Alive(car)) continue;
        if (Near(car, 4, 4, 4)) {
            G16(0x692C) = uint16_t(car);
            return true;
        }
    }
    return false;
}

// Damage to the car hit (0x692C) by `attacker`'s weapon.
static void HitCar(int damage, int attacker) { // 0xF53E
    G16(0x3A52) = uint16_t(damage);
    G16(0x3A56) = uint16_t(attacker);
    int t = G16(0x692C);
    int16_t left = int16_t(G8(0x519E + t) - damage);
    if (left > 0) {
        G8(0x519E + t) = uint8_t(left);
        G8(0x4F4A + t) = uint8_t(G8(0x4F4A + t) + 0xA);
        G8(0x4F4E + t) = uint8_t((G8(0x4F4E + t) + 2) & 0x1F);
        return;
    }
    if (int16_t(attacker) < 2) {
        // A kill: $1000 to the attacker.
        uint32_t m = G32(0x50DA + attacker * 4), r = 0;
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
        G32(0x50DA + attacker * 4) = r;
        ShowMessage(5, attacker);
        KillSpeech(G16(0x692C), attacker); // 0x13D10
    }
    G8(0x4F98 + t) = 1;
    G8(0x519E + t) = 0;
}

static void Blast() { // 0x100B0 / 0x100B4
    int w = W();
    G16(0x687A + w) = 0x6D0;
    G16(0x68AA + w) = 0x8000;
    G16(0x68DA + w) = 5;
    Next(0x100E4);
}

static void Vanish() { // 0x1012A
    int w = W();
    G16(0x687A + w) = 0x6D0;
    G16(0x68AA + w) = 0x8000;
    G16(0x68DA + w) = 5;
    Next(0x1015E);
}

static bool Tick() {
    int w = W();
    G16(0x67BA + w) = uint16_t(G16(0x67BA + w) - 1);
    return G16(0x67BA + w) != 0;
}

static void Strike(int damage, uint32_t again) {
    if (HitAnyBut(G16(0x681A + W()))) {
        HitCar(damage, G16(0x681A + W()));
        PlaySfx(0xB);
        Blast();
        return;
    }
    Next(again);
}

// The target nearest to the object (not its owner): 0x684A; false: none.
static bool FindTarget() { // 0xFA62
    for (int i = 0; i < 4; i++) G16(0x3A54 + i * 2) = 0xFFFF;
    int owner = G16(0x681A + W()), l = L();
    for (int car = 0; car < 4; car++) {
        if (owner == car || !Alive(car)) continue;
        G16(0x3A54 + car * 2) = uint16_t(Abs16(int16_t(G16(0x4224 + car * 4) - G16(0x663A + l))) +
                                         Abs16(int16_t(G16(0x423C + car * 4) - G16(0x669A + l))));
    }
    int best = 0;
    uint16_t d = G16(0x3A54);
    for (int car = 1; car < 4; car++)
        if (!(d < G16(0x3A54 + car * 2))) {
            best = car;
            d = G16(0x3A54 + car * 2);
        }
    if (d == 0xFFFF) return false;
    G16(0x684A + W()) = uint16_t(best);
    return true;
}

// One axis of the homing: speed (8.8) turned by at most 1 toward the
// target, within [0x4212, 0x4210].
static uint16_t Approach(int16_t v) { // 0xFA18
    G16(0x3A5A) = uint16_t(v);
    int16_t d = int16_t(G16(0x3A56) - G16(0x3A58) - v);
    if (d >= 0) {
        if (uint16_t(d) >= 1) d = 1;
    } else if (uint16_t(d) < 0xFFFF) {
        d = -1;
    }
    uint16_t r = uint16_t((d + G16(0x3A5A)) << 8);
    if (int16_t(r) >= 0) {
        if (r >= G16(0x4210)) r = G16(0x4210);
    } else if (r < G16(0x4212)) {
        r = G16(0x4212);
    }
    return r;
}

static bool Home() { // 0xF964
    int t = G16(0x684A + W());
    if (!Alive(t) && !FindTarget()) return false;
    t = G16(0x684A + W());
    int l = L(), w = W();
    G16(0x3A56) = uint16_t(G16(0x4224 + t * 4) + 0xC);
    G16(0x3A58) = G16(0x663A + l);
    G16(0x4210) = 0xA00;
    G16(0x4212) = 0xF600;
    G16(0x672A + w) = Approach(int16_t(int16_t(G16(0x672A + w)) >> 8));
    G16(0x3A56) = uint16_t(G16(0x423C + t * 4) + 0xC);
    G16(0x3A58) = G16(0x669A + l);
    G16(0x4210) = 0x500;
    G16(0x4212) = 0xFB00;
    G16(0x675A + w) = Approach(int16_t(int16_t(G16(0x675A + w)) >> 8));
    return true;
}

// A smoke puff where the object is.
static void Smoke() { // 0xFC50
    if (G16(0x65A8) >= 0x11) return;
    int s;
    if (!FreeObjectSlot(s)) return;
    int p = W();
    G16(0x65A8) = uint16_t(G16(0x65A8) + 1);
    G16(0x65AA + s) = 1;
    G32(0x65DA + s * 2) = 0xFE90;
    G16(0x66FA + s) = G16(0x66FA + p);
    G16(0x687A + s) = 0x6D0;
    G16(0x68AA + s) = 0x8000;
    G16(0x68DA + s) = 5;
    G32(0x663A + s * 2) = G32(0x663A + L());
    G32(0x669A + s * 2) = G32(0x669A + L());
}

// The scatter pack: anyone's after frame 10; three pieces at frame 20.
static void Scatter() { // 0xFD8A
    int w = W();
    uint16_t t = G16(0x67BA + w);
    if (t == 0x1E) {
        G16(0x681A + w) = 0x270F;
        return;
    }
    if (t != 0x14) return;
    G16(0x3A56) = 3;
    G16(0x3A58) = 0;
    do {
        int s;
        if (!FreeObjectSlot(s)) return;
        int p = W();
        G16(0x65A8) = uint16_t(G16(0x65A8) + 1);
        G16(0x65AA + s) = 1;
        G32(0x65DA + s * 2) = 0xFD12;
        for (int off : {0x66FA, 0x687A, 0x68AA, 0x68DA}) G16(off + s) = G16(off + p);
        G16(0x67BA + s) = uint16_t(G16(0x67BA + p) - 1);
        G16(0x681A + s) = G16(0x681A + p);
        int k = G16(0x3A58);
        G16(0x672A + s) = md::rd16(0xFE78 + k);
        G16(0x675A + s) = md::rd16(0xFE84 + k);
        G16(0x678A + s) = 0;
        G16(0x3A58) = uint16_t(k + 2);
        G32(0x663A + s * 2) = G32(0x663A + L());
        G32(0x669A + s * 2) = G32(0x669A + L());
        G16(0x3A56) = uint16_t(G16(0x3A56) - 1);
    } while (G16(0x3A56));
}

static void HomingFlight() { // 0xF8CC
    if (!Tick() || !Home()) return Vanish();
    int w = W();
    if (!G16(0x672A + w) && !G16(0x675A + w)) {
        if (!G16(0x67EA + w)) return Vanish();
        G16(0x67EA + w) = uint16_t(G16(0x67EA + w) - 1);
    }
    ObjectMove();
    ObjectGround();
    KeepAbove(0xA);
    Strike(1, 0xF940);
}

// One object's frame.
void RunMarker();

static void RunHandler(uint32_t h) {
    int w = W();
    switch (h) {
    case 0xF7D6: G16(0x67BA + w) = 0x28; Next(0xF7F2); return; // missile
    case 0xF7F2: case 0xF82E:
        if (!Tick()) return Vanish();
        ObjectMove();
        ObjectGround();
        KeepAbove(0xA);
        return Strike(2, 0xF82E);
    case 0xF852: G16(0x67BA + w) = 5; Next(0xF86E); return; // homing missile
    case 0xF86E: case 0xF8AC:
        if (Tick()) {
            ObjectMove();
            ObjectGround();
            KeepAbove(0xA);
            return Strike(1, 0xF8AC);
        }
        // 0xF8AE: locks on.
        G16(0x67BA + w) = 0x32;
        G16(0x67EA + w) = 1;
        if (!FindTarget()) return Vanish();
        return HomingFlight();
    case 0xF8CC: case 0xF940: return HomingFlight();
    case 0xFBCC: G16(0x67BA + w) = 0x32; Next(0xFBE8); return; // smoking missile
    case 0xFBE8: case 0xFC2C:
        if (!Tick()) return Vanish();
        Smoke();
        ObjectMove();
        ObjectGround();
        KeepAbove(0xA);
        return Strike(3, 0xFC2C);
    case 0xFD08: G16(0x67BA + w) = 0x28; Next(0xFD24); return; // scatter pack
    case 0xFD12: Next(0xFD24); return;
    case 0xFD24: case 0xFD66:
        if (!Tick()) return Vanish();
        ObjectMove();
        ObjectGround();
        KeepAbove(5);
        Scatter();
        return Strike(1, 0xFD66);
    case 0xFE90: // smoke puff
        G16(0x687A + w) = md::rd16(0xFEE0 + G16(0x692E));
        G16(0x692E) = uint16_t((G16(0x692E) + 2) & 0xE);
        G16(0x67EA + w) = 4;
        Next(0xFEC8);
        return;
    case 0xFEC8:
        G16(0x67EA + w) = uint16_t(G16(0x67EA + w) - 1);
        if (G16(0x67EA + w)) Next(0xFEC8);
        else Remove();
        return;
    case 0xFFBE: G16(0x687A + w) = 0x6D0; Next(0xFFDA); return; // a puff
    case 0xFFDA: ObjectMove(); Next(0xFFF0); return;
    case 0xFFF0: ObjectMove(); Next(0x10006); return;
    case 0x10006: ObjectMove(); G16(0x687A + w) = 0x6D4; Next(0x10026); return;
    case 0x10026: ObjectMove(); Next(0x1003C); return;
    case 0x1003C: ObjectMove(); Next(0x10052); return;
    case 0x10052: ObjectMove(); G16(0x687A + w) = 0x6D8; Next(0x10072); return;
    case 0x10072: ObjectMove(); Next(0x10088); return;
    case 0x10088: ObjectMove(); Next(0x1009E); return;
    case 0x1009E: ObjectMove(); return Remove();
    case 0x100B4: return Blast();
    case 0x100E4: G16(0x687A + w) = 0x6D4; Next(0x10100); return;
    case 0x10100: G16(0x687A + w) = 0x6D8; Next(0x1011C); return;
    case 0x1011C: return Remove();
    case 0x1015E: G16(0x687A + w) = 0x6D4; Next(0x1017A); return;
    case 0x1017A: G16(0x687A + w) = 0x6D8; Next(0x10196); return;
    case 0x10196: return Remove();
    case 0x10208: case 0x10222: // a bumper (unused)
        if (HitPlayers()) {
            int c = G16(0x692C);
            G8(0x4200 + c) = uint8_t(-G8(0x4200 + c));
            G8(0x4204 + c) = uint8_t(-G8(0x4204 + c));
        }
        Next(0x10222);
        return;
    case 0x104FA: case 0x105BC: case 0x105E6: return RunMarker();
    case 0x10796: ObjectMove(); Next(0x107AC); return; // flame
    case 0x107AC: return Remove();
    case 0x1023A: // wreck debris
        G16(0x67BA + w) = 0;
        G16(0x67EA + w) = 0;
        Next(0x1025C);
        return;
    case 0x1024A: Next(0x1025C); return;
    case 0x1025C: {
        ObjectMove();
        uint16_t g = ObjectGround();
        if (g >= G16(0x66FA + w)) {
            if (G16(0x67EA + w)) return Remove();
            G16(0x67EA + w) = uint16_t(G16(0x67EA + w) + 1);
            G16(0x678A + w) = uint16_t(uint16_t(-G16(0x678A + w)) >> 1);
            Next(0x1025C);
            return;
        }
        G16(0x68AA + w) = md::rd16(0x102D2 + ((G16(0x67BA + w) & 0xC) >> 1));
        G16(0x678A + w) = uint16_t(G16(0x678A + w) - 2);
        G16(0x67BA + w) = uint16_t(G16(0x67BA + w) + 1);
        Next(0x1025C);
        return;
    }
    default: untranslated(h);
    }
}

void RunObjects() { // 0xF502
    for (int k = 0; k < 24; k++) {
        if (!G16(0x65AA + k * 2)) continue;
        G16(0x6926) = uint16_t(k * 2);
        G16(0x6928) = uint16_t(k * 4);
        RunHandler(G32(0x65DA + k * 4));
    }
}

// The blast of a mine under a car.
void MineBlast(int car) { // 0x102DA
    G8(0x4EA1) = uint8_t(car);
    int s;
    if (!FreeObjectSlot(s)) return;
    G16(0x6926) = uint16_t(s);
    G16(0x6928) = uint16_t(s * 2);
    CarAim(2, car);
    car = G8(0x4EA1);
    uint16_t h = uint16_t(G8(0x4D46 + car) + 1);
    int l = s * 2;
    G16(0x663A + l + 2) = 0;
    G16(0x663A + l) = uint16_t(G16(0x4224 + car * 4) + G16(0x3A54));
    G16(0x669A + l + 2) = 0;
    G16(0x669A + l) = uint16_t(G16(0x423C + car * 4) + G16(0x3A56));
    G16(0x65A8) = uint16_t(G16(0x65A8) + 1);
    G16(0x65AA + s) = 1;
    G32(0x65DA + l) = 0x100B4;
    G16(0x66FA + s) = h;
    G16(0x672A + s) = 0;
    G16(0x675A + s) = 0;
    G16(0x678A + s) = 0;
    G16(0x687A + s) = 0x6D0;
    G16(0x68AA + s) = 0x8000;
    G16(0x68DA + s) = 5;
}

// The car's place in the race (cars ahead by lap, then checkpoint).
int CarRank(int car) { // 0x103B2
    G16(0x3A56) = 0;
    for (int o = 3; o >= 0; o--) {
        uint8_t a = G8(0x4F0E + car), b = G8(0x4F0E + o);
        if (a < b) G16(0x3A56) = uint16_t(G16(0x3A56) + 1);
        else if (a == b && G8(0x4F12 + car) < G8(0x4F12 + o)) G16(0x3A56) = uint16_t(G16(0x3A56) + 1);
    }
    return G16(0x3A56);
}

} // namespace game

namespace game {

// The places: 0x4F1A rank by car (0x4F16 the last), 0x4F1E cars per rank.
void Ranks() { // 0x103EA
    for (int r = 3; r >= 0; r--) G8(0x4F1E + r) = 0;
    for (int car = 3; car >= 0; car--) {
        G8(0x4F16 + car) = G8(0x4F1A + car);
        int r = CarRank(car);
        G8(0x4F1A + car) = uint8_t(r);
        G8(0x4F1E + r) = uint8_t(G8(0x4F1E + r) + 1);
    }
}

// The marker object stays on the player's car.
static void FollowCar(int p, int w) { // 0x10422
    int l = G16(0x6928);
    G16(0x66FA + w) = G8(0x4D46 + (p == 1 ? 1 : 0));
    G32(0x663A + l) = G32(p == 1 ? 0x4228 : 0x4224);
    G32(0x669A + l) = G32(p == 1 ? 0x4240 : 0x423C);
}

// The player's place shown over the car when it changes (and every 128
// frames) for 20 frames.
void PlaceMarker(int p) { // 0x1047E
    int s;
    FreeObjectSlot(s);
    G16(0x6928) = uint16_t(s * 2);
    G16(0x65A8) = uint16_t(G16(0x65A8) + 1);
    G16(0x65AA + s) = 1;
    G32(0x65DA + s * 2) = 0x104FA;
    G16(0x687A + s) = uint16_t(0x6B0 + ((p & 1) ? 8 : 0));
    G16(0x68AA + s) = md::rd16(0x104F2 + p * 2);
    G16(0x68DA + s) = 0x101;
    G16(0x67EA + s) = 0;
    G16(0x67BA + s) = uint16_t(p);
    FollowCar(p, s);
}

static void Marker() { // 0x104FA
    int w = W();
    int p = G16(0x67BA + w);
    FollowCar(p, w);
    if (!G8(0x51B0 + p)) return Remove();
    auto hide = [&] { // 0x105C0
        G16(0x687A + w) = 1;
        G16(0x68DA + w) = 0;
        Next(0x105E6);
    };
    if (!G8(0x519E + p) || G8(0x4F56 + p)) return hide(); // 0x105FA
    if (!(G16(0x4F24) & 0x7F)) {
        G16(0x67EA + w) = 0x14;
    } else if (!G16(0x67EA + w)) {
        G16(0x3A52) = G8(0x4F16 + p);
        if (G8(0x4F16 + p) == G8(0x4F1A + p)) return hide();
        G16(0x67EA + w) = 0x14;
    }
    int r = G8(0x4F1A + p);
    if (G8(0x4F1E + r) != 1) return hide();
    G16(0x687A + w) = uint16_t(md::rd16(0x1061A + r * 2) + ((p & 1) ? 0x10 : 0));
    G16(0x68DA + w) = 5;
    G16(0x67EA + w) = uint16_t(G16(0x67EA + w) - 1);
    Next(0x105BC);
}

void RunMarker() { Marker(); }

} // namespace game

namespace game {

// A nitro flame behind the car (tile, aim kind), alive for two frames.
static void Flame(uint16_t tile, int kind) { // 0x10696
    G16(0x3A58) = tile;
    int s;
    if (!FreeObjectSlot(s)) return;
    G16(0x6926) = uint16_t(s);
    G16(0x6928) = uint16_t(s * 2);
    CarAim(kind, G8(0x4EA1));
    int car = G8(0x4EA1);
    uint16_t h = uint16_t(uint8_t(G8(0x4D46 + car) + 1));
    int l = s * 2;
    G16(0x663A + l + 2) = 0;
    G16(0x663A + l) = uint16_t(G16(0x4224 + car * 4) + G16(0x3A54));
    G16(0x669A + l + 2) = 0;
    G16(0x669A + l) = uint16_t(G16(0x423C + car * 4) + G16(0x3A56) + 8);
    G16(0x65A8) = uint16_t(G16(0x65A8) + 1);
    G16(0x65AA + s) = 1;
    G32(0x65DA + l) = 0x10796;
    G16(0x66FA + s) = h;
    int16_t vx = int16_t(int8_t(G8(0x4200 + car)) << 5);
    G16(0x3A52) = uint16_t(vx);
    G16(0x672A + s) = uint16_t((vx >> 1) + vx);
    G16(0x675A + s) = uint16_t(int16_t(int8_t(G8(0x4204 + car)) << 4));
    G16(0x678A + s) = 0;
    G16(0x687A + s) = G16(0x3A58);
    G16(0x68AA + s) = 0x8000;
    G16(0x68DA + s) = 5;
}

static void Flames() { // 0x10660
    uint8_t t = G8(0x6930);
    if (t) {
        G8(0x6930) = uint8_t(t - 1);
        Flame(0x6FC, 3);
        Flame(0x6F8, 1);
    } else {
        G8(0x6930) = uint8_t(t + 1);
        Flame(0x6F8, 3);
        Flame(0x6FC, 1);
    }
}

void NitroFlames() { // 0x10622
    for (int car = 3; car >= 0; car--) {
        G8(0x4EA1) = uint8_t(car);
        if (G8(0x519E + car) && G8(0x51B0 + car) && G8(0x511E + car) && !G8(0x4F56 + car)) Flames();
        car = G8(0x4EA1);
    }
}

} // namespace game
