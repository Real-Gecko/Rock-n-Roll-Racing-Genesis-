// Larry, the announcer, during the race: who leads, who is last, big
// air, wrong way, trigger-happy... each with its own pause (0x39F4..).
#include "game.hpp"

namespace game {

static uint8_t Name(int car) { return G8(0x38F4 + car); }

// A player's car crosses the line with 2 or 3 laps left.
void ChargesShown(int car) { // 0x13C30
    if (attract) return;
    uint8_t laps = G8(0x51B0 + car);
    if (laps != 2 && laps != 3) return;
    if (vbl_count & 7) return;
    SpeechFor(Name(car), car, 0x19);
}

void ShotSound(int car) { // 0x13C64
    if (G16(0x39F4)) return;
    G16(0x39F4) = 0x258;
    Announce(Name(car), 1);
}

void KillSpeech(int, int) {} // 0x13D10: computes a phrase and says nothing

static void BigAir() { // 0x13D46
    if (G16(0x39F8)) return;
    for (int car = 0; car < 4; car++) {
        if (uint8_t(G8(0x4D46 + car) - G8(0x4D4C + car)) < 0x30) continue;
        G16(0x39F8) = 0x258;
        SpeechFor(Name(car), car, 0x14);
        return;
    }
}

static bool RankChanged(int car, int r) { // 0x13EE4
    return G8(0x4F1E + r) == 1 && G8(0x4F1A + car) != G8(0x4F16 + car) && G8(0x4F1A + car) == r;
}

static bool Say(int timer, uint16_t pause, int car, int phrase) {
    G16(timer) = pause;
    Announce(Name(car), phrase);
    return true;
}

static void Places() { // 0x13D8A
    for (int car = 0; car < 4; car++) {
        int r = G8(0x4F1A + car);
        G8(0x3A08 + car) = uint8_t(G8(0x3A08 + car) + 1);
        if (r) G8(0x3A08 + car) = 0;
        G8(0x3A0C + car) = uint8_t(G8(0x3A0C + car) + 1);
        if (r != 3) G8(0x3A0C + car) = 0;
        if (G8(0x3A08 + car) == 0xFF) G8(0x3A08 + car) = 0xFE;
        if (G8(0x3A0C + car) == 0xFF) G8(0x3A0C + car) = 0xFE;
    }
    for (int car = 0; car < 4; car++) {
        if (!G8(0x51B0 + car)) continue;
        if (!G16(0x3A04) && G8(0x3A08 + car) == 0xFE && G8(0x4F1E) == 1 && Say(0x3A04, 0x320, car, 6)) return;
        if (!G16(0x3A06) && G8(0x3A0C + car) == 0xFE && G8(0x4F21) == 1 && Say(0x3A06, 0x320, car, 0x2A)) return;
        if (!G16(0x3A00) && RankChanged(car, 0) && Say(0x3A00, 0xC8, car, 0xE)) return;
        if (!G16(0x3A02) && RankChanged(car, 3) && Say(0x3A02, 0xC8, car, 7)) return;
    }
}

static void TriggerHappy() { // 0x13F0C
    for (int car = 3; car >= 0; car--)
        if (G8(0x3A10 + car)) G8(0x3A10 + car) = uint8_t(G8(0x3A10 + car) - 1);
    if (G16(0x39FC)) return;
    for (int car = 0; car < 4; car++) {
        if (G8(0x3A10 + car) < 6) continue;
        Say(0x39FC, 0xC8, car, 0x25);
        return;
    }
}

void Announcer() { // 0x13C80
    for (int off = 0x12; off >= 0; off -= 2)
        if (G16(0x39F4 + off)) G16(0x39F4 + off) = uint16_t(G16(0x39F4 + off) - 1);
    BigAir();
    Places();
    TriggerHappy();
    // Wrong way: back at the checkpoint before.
    for (int car = 0; car < 4; car++) {
        uint8_t k = G8(0x4F0A + car);
        if (G8(0x5084 + k) != G8(0x4EFE + car)) continue;
        int8_t prev = int8_t(k - 1);
        if (prev < 0) {
            int i = 0;
            while (int8_t(G8(0x5084 + i)) >= 0) i++;
            G8(0x4F0A + car) = uint8_t(i - 1); // 0xBC26
        } else {
            G8(0x4F0A + car) = uint8_t(prev);
        }
        if (!G8(0x519E + car) || G16(0x39FE)) continue;
        G16(0x39FE) = 0xC8;
        Announce(Name(car), 0x29);
    }
}

} // namespace game
