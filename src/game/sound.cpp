// The 68000 side of the sound (0x12980..): commands written into the Z80
// driver's RAM (0x80..0xA6).
#include "game.hpp"

#include "../audio.hpp"

namespace game {

// Z80 RAM: 0x80 music (bit 7: looping; 0xFF: stop), 0x81 the music
// playing, 0x82 sound effect, 0x84 pause, 0x8D an effect stopped, 0x8E
// the music's volume, 0x91-0x94 an effect's slide, 0x95 the speech rate,
// 0x96.. the speech queue (sample, delay pairs, 0-ended), 0xA6 the sample
// playing. Each access holds the Z80 bus, as the original.
struct Bus {
    Bus() { audio::bus(true); }
    ~Bus() { audio::bus(false); }
};

static void Z(uint16_t a, uint8_t v) { audio::z80_write(a, v); }
static uint8_t Zr(uint16_t a) { return audio::z80_read(a); }

static bool QueueBusy() { // 0x12CE2
    Bus b;
    return Zr(0x96) || Zr(0xA6);
}

static void MusicCmd(uint8_t v) { // 0x12B14
    Bus b;
    Z(0x80, v);
    Z(0x81, 0);
}

static void Cmd8E(uint8_t v) { // 0x12C3C
    Bus b;
    Z(0x8E, v);
}

static void Queue(uint32_t list) { // 0x12C58
    Bus b;
    uint16_t i = 0x96;
    while (Zr(i)) i = uint16_t(i + 2);
    for (;;) {
        uint8_t v = md::rd8(list++);
        if (!v) break;
        Z(i++, v);
        Z(i++, md::rd8(list++));
    }
    Z(i, 0);
}

void SoundInit() { // 0x12980: the driver loaded (audio::init), speech rate 0x16
    Bus b;
    Z(0x95, 0x16);
}

void StopMusic() { // 0x12B54
    Bus b;
    Z(0x80, 0xFF);
    Z(0x81, 0);
}

void PlayMusic(uint8_t n) { // 0x129B0
    if (G8(0x390D)) return;
    Cmd8E(1);
    StopMusic();
    MusicCmd(uint8_t(n | 0x80));
}

// The original dropped effects while Larry spoke (QueueBusy): the port's
// speech has no chip to share.
void PlaySfx(uint8_t n) { // 0x1299C -> 0x12BB8
    if (G8(0x390C)) return;
    Bus b;
    Z(0x82, n);
}

void PlaySfx1() { PlaySfx(1); } // 0x12996
void PlaySfx2() { PlaySfx(2); } // 0x1298A
void PlaySfx3() { PlaySfx(3); } // 0x12990

// Three parameters to the driver (0x91..0x94).
void SoundParams(uint8_t a, uint16_t b, uint8_t c) { // 0x12C92
    Bus bus;
    Z(0x91, a);
    Z(0x92, uint8_t(b));
    Z(0x93, uint8_t((b >> 8) & 0x7F));
    Z(0x94, c);
}

void SfxCommand(uint8_t v) { // 0x129A6 (0x129AA: 0xFF)
    Bus b;
    Z(0x8D, v);
}

static bool Heard(int car) { return G16(0x394C) ? car < 1 : car < 2; }

// A car's sound: only the players' cars are heard.
void Sfx(uint8_t n, int car) { // 0x129D2
    if (G8(0x390C) || !Heard(car)) return;
    PlaySfx(n);
}

// Larry says n (one-word sample).
void Speech(uint8_t n) { // 0x12A60
    if (G8(0x390E)) return;
    G8(0x39EC) = n;
    G8(0x39ED) = 0;
    G16(0x39EE) = 0;
    Queue(GA(0x39EC));
}

void SpeechAt(uint8_t n, int car) { // 0x129F0
    if (Heard(car)) Speech(n);
}

// Larry: a driver's name n and phrase `prio`, for a player's car.
void SpeechFor(uint8_t n, int car, int prio) { // 0x12A12
    if (G8(0x390E)) return;
    G16(0x3A52) = n;
    if (SoundBusy() || !Heard(car)) return;
    G8(0x39EC) = n;
    G8(0x39ED) = 0;
    G8(0x39EE) = uint8_t(prio);
    G8(0x39EF) = 0;
    G16(0x39F0) = 0;
    Queue(GA(0x39EC));
}

// Larry about any car (no player check).
void Announce(uint8_t n, int prio) { // 0x13C00
    if (G8(0x390E) || SoundBusy()) return;
    G8(0x39EC) = n;
    G8(0x39ED) = 0;
    G8(0x39EE) = uint8_t(prio);
    G8(0x39EF) = 0;
    G16(0x39F0) = 0;
    Queue(GA(0x39EC));
}

void SpeechQueue(uint32_t list) { Queue(list); } // 0x12C58

bool SoundBusy() { return QueueBusy(); } // 0x12A80

// Busy unless a new frame began and the queue is empty.
bool SfxBusyTick() { // 0x12A9A
    if (vbl_count == G16(0x425C)) return true;
    G16(0x425C) = vbl_count;
    return SoundBusy();
}

} // namespace game
