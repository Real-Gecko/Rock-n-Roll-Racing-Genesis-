// The Z80 sound driver ("Sound Images v1.20", ROM 0x19000), translated:
// its RAM keeps the Z80 layout (the 68000 writes commands to 0x80..0xA6),
// the 68000's ROM is read through the driver's bank register. Its main
// loop ran once per YM2612 Timer B period: here tick(). Its speech part
// (0x0A40..) is left out: the port plays the samples apart (audio.cpp).
#pragma once

#include <cstdint>
#include <functional>
#include <vector>

namespace snd {

class Driver {
public:
    // part 0/1, register, value: the YM2612 writes.
    std::function<void(int, uint8_t, uint8_t)> out;
    uint8_t ram[0x2000] = {};

    void reset(const std::vector<uint8_t>& rom);
    // One pass of the main loop (after Timer B).
    void tick();

private:
    const std::vector<uint8_t>* rom = nullptr;
    uint16_t bank = 0;
    uint16_t ix = 0; // the Z80's IX (an instrument, or a channel)

    uint8_t rd(uint16_t a) const;
    uint8_t& ch(int h, int off) { return ram[(h << 8) | off]; }
    void write(int e, uint8_t reg, uint8_t v) { out(e >> 1, reg, v); } // 0x0A32
    void set_bank(uint16_t hl);                                        // 0x00B6
    void bank_base();                                                   // 0x00B3

    void key_off(int h);                     // 0x016F
    void release(int h, uint16_t de, uint16_t inst); // 0x015B
    void vibrato(int h);                     // 0x0182
    void mute_all();                         // 0x01D7
    void slide(int h);                       // 0x0239
    void freq(int h);                        // 0x02D0
    void freq(int h, uint16_t de, uint8_t a); // 0x02D7
    void note(int h, uint8_t a);             // 0x0330
    void channel(int h);                     // 0x0430
    void events(int h, uint16_t de);         // 0x0466
    void tempo();                            // 0x04AD
    void instrument(int h, uint8_t a);       // 0x0530
    void sfx_stop_cmd();                     // 0x05CA
    void music_start();                      // 0x0730
    void channel_start(int h, uint16_t& de); // 0x07D4
    void sfx_start();                        // 0x07FD
    void volumes();                          // 0x0861
    void volume(int h);                      // 0x0892
    void scaled_tl(int e, uint8_t c, uint8_t a, uint8_t b); // 0x0130
    void stop_music();                       // 0x0981
    void pan(int h, uint8_t a);              // 0x09BF
    void sfx_params();                       // 0x0B1D
    int sfx_end(int h);                      // 0x0B45
};

} // namespace snd
