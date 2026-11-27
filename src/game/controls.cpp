// The players' pads as car controls (and the demo's recorded pads):
// 0x4D70 accelerate (B), 0x4D6C brake (Down), 0x4D64/0x4D68 turn
// (Right/Left), 0x4D74 fast turn; 0x5172 + item * 4: items fired (1 by
// A, 2 by C, 3 by X/Y/Z or a quick second tap of B).
#include "game.hpp"

namespace game {

void Trigger(int item, int car, uint8_t how) { G8(0x5172 + item * 4 + car) = how; } // 0x10A46

static void FireA(int car) { Trigger(G8(0x50F8 + car), car, 1); }     // 0x109F6
static void FireC(int car) { Trigger(G8(0x50FC + car), car, 2); }     // 0x10A10
static void FireX(int car) { Trigger(G8(0x5100 + car) + 6, car, 3); } // 0x10A2A

void ClearControls(int car) { // 0x10A54
    for (int off : {0x4D70, 0x4D6C, 0x4D68, 0x4D64, 0x4D74, 0x5172, 0x517A, 0x5176, 0x5186, 0x5182, 0x517E, 0x518A,
                    0x518E})
        G8(off + car) = 0;
}

static void Held(int car, uint16_t b) { // 0x10848
    if (!G8(0x519E + car)) return;
    if (b & 0x1000) G8(0x4D70 + car) = 1;
    U8 count = G8((b & 0x1000 ? 0x42A6 : 0x42AA) + car);
    if (count != 0xFF) count = uint8_t(count + 1);
    if (b & 0x400) G8(0x4D68 + car) = 1;
    if (b & 0x800) G8(0x4D64 + car) = 1;
    if ((b & 0x200) && !(b & 0x400) && !(b & 0x800)) G8(0x4D6C + car) = 1;
    if (G8(0x50FC + car) == 2 && (b & 0x2000)) FireC(car);
    if (b & 8) G8(0x4D74 + car) = 1;
}

static void Pressed(int car, uint16_t b) { // 0x108DE
    if (b & 0x8000) G8(0x394F + car) = 1;
    if (!G8(0x519E + car)) return;
    if (b & 0x4000) FireA(car);
    if (G8(0x50FC + car) != 2 && (b & 0x2000)) FireC(car);
    if (b & 7) {
        FireX(car);
    } else {
        if (!(b & 0x1000)) return;
        if (G8(0x42A6 + car) < 4 && G8(0x42AA + car) < 4) FireX(car);
    }
    G8(0x42A6 + car) = 0;
    G8(0x42AA + car) = 0;
}

// The demo: pads from the recording at 0x77BC (button word, frames).
static void DemoPad(int d2) { // 0x1096C
    G16(0x3924) = G16(0x4282 + d2);
    int left = G16(0x391C + d2);
    if (!left) {
        int at = G16(0x392C + d2);
        G16(0x3924 + d2) = G16(0x77BC + at);
        G16(0x391C + d2) = G16(0x77BC + at + 2);
        G16(0x392C + d2) = uint16_t(at + 4);
        left = G16(0x391C + d2);
    }
    G16(0x391C + d2) = uint16_t(left - 1);
    G16(0x429C + d2) = G16(0x4282 + d2);
    uint16_t now = G16(0x3924 + d2);
    G16(0x4282 + d2) = now;
    G16(0x428C + d2) |= uint16_t((now ^ G16(0x429C + d2)) & now);
}

static void DemoPads() { // 0x10958
    if (!demo_mode) return;
    DemoPad(0);
    DemoPad(2);
}

static void CarControls(int car) { // 0x107D4
    if (G8(0x50EA + car)) {
        AiControls(car); // 0x10AC0
        return;
    }
    int p = (G8(0x3936) || car == 1) ? 1 : car == 2 ? 2 : 0;
    ClearControls(car);
    Held(car, G16(0x4282 + p * 2));
    Pressed(car, G16(0x428C + p * 2));
    G16(0x428C + p * 2) = 0;
}

void Controls() { // 0x107BC
    Probe(0x107BC);
    DemoPads();
    for (int car = 0; car < 4; car++) CarControls(car);
}

} // namespace game
