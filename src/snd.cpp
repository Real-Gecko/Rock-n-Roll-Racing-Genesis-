#include "snd.hpp"

namespace snd {

// --- memory ------------------------------------------------------------------

uint8_t Driver::rd(uint16_t a) const {
    if (a < 0x4000) return ram[a & 0x1FFF];
    if (a >= 0x8000) {
        size_t r = size_t(bank) << 15 | (a & 0x7FFF);
        return r < rom->size() ? (*rom)[r] : 0xFF;
    }
    return 0;
}

void Driver::set_bank(uint16_t hl) { bank = hl & 0x1FF; } // 0x00B6: 9 bits written to 0x6000
void Driver::bank_base() { set_bank(uint16_t(ram[0x13] | ram[0x14] << 8)); } // 0x00B3

// --- init ----------------------------------------------------------------------

void Driver::reset(const std::vector<uint8_t>& r) {
    rom = &r;
    for (int i = 0; i < 0x2000; i++) ram[i] = r.size() > size_t(0x19000 + i) ? r[0x19000 + i] : 0;
    // The 68000's upload (0x12AAC): the data's address, 0x20000, at 0x87.
    ram[0x87] = 0x00;
    ram[0x88] = 0x00;
    ram[0x89] = 0x02;
    ram[0x8A] = 0x00;
    // 0x04D3: each channel's part, offset and key code.
    for (int h = 1; h <= 7; h++)
        for (int k = 0; k < 3; k++) ch(h, 12 + k) = ram[0x11D6 + 3 * (h - 1) + k];
    write(0, 0x22, 0x0C);
    // 0x00A7: the bank of the data (0x88..0x8A: a 68000 address).
    uint16_t hl = uint16_t((ram[0x89] | ram[0x8A] << 8) << 1 | ram[0x88] >> 7);
    ram[0x13] = uint8_t(hl);
    ram[0x14] = uint8_t(hl >> 8);
    set_bank(hl);
    // 0x03BE: pans off, keys off, levels down.
    for (int e : {2, 0})
        for (uint8_t c = 0xB4; c <= 0xB6; c++) write(e, c, 0);
    for (uint8_t k = 0; k < 6; k++) write(0, 0x28, k);
    for (int e : {0, 2}) {
        for (int c = 0x90; c < 0xA0; c++) write(e, uint8_t(c), 0);
        for (int c = 0x40; c < 0x50; c++) write(e, uint8_t(c), 0x7F);
    }
    // 0x09EA: Timer B.
    ram[0x8B] &= 0x15;
    write(0, 0x27, ram[0x8B]);
    write(0, 0x26, 0xC8);
    ram[0x8B] = uint8_t((ram[0x8B] & 0x55) | 0x2A); // 0x0A0F
    write(0, 0x27, ram[0x8B]);
}

// --- the main loop ---------------------------------------------------------------

void Driver::tick() {
    ram[0x8B] = uint8_t((ram[0x8B] & 0x55) | 0x2A); // 0x0A0F: Timer B again
    write(0, 0x27, ram[0x8B]);
    mute_all(); // 0x0371
    if (!ram[0x84]) {
        sfx_stop_cmd();
        music_start();
        sfx_start();
        sfx_params();
        uint8_t c = ram[0x17], a = uint8_t(ram[0x86] + c);
        ram[0x17] = a;
        if ((a ^ c) & 0x80) ram[0x85]--; // a music step due (0x85 = 0)
        for (int h = 1; h <= 7; h++) channel(h);
        volumes();
        if (!ram[0x85]) ram[0x85] = 1;
    }
}

// --- the channels -----------------------------------------------------------------
// A channel's fields (at h * 0x100): 0-1 the sequence, 2-3 the pattern
// list, 4 flags (0 legato, 4 slide, 5 lent to an effect), 5 the steps left,
// 6 the note length, 7 the note, 8-9 the instrument, 10 its number, 11 the
// volume, 12-14 part, offset, key code, 15 on (bit 7: an effect, low bits
// its number), 16 transpose, 0x13-0x17 vibrato, 0x18-0x1A loop, 0x22 the
// algorithm, 0x23-0x26 levels, 0x27-0x29 the pitch (fine, step, block),
// 0x2A-0x2C slide, 0x2D-0x2F its target.

void Driver::key_off(int h) { // 0x016F
    if (ch(h, 4) & 0x20) return;
    write(0, 0x28, ch(h, 14));
}

// The instrument's release time (ix + 0x1C) before the note's end: key off.
void Driver::release(int h, uint16_t de, uint16_t inst) { // 0x015B
    if (ch(h, 4) & 1) return;
    if (rd(de) == 0x82) return;
    uint8_t a = rd(uint16_t(inst + 0x1C));
    if (!a || a != ch(h, 5)) return;
    ch(h, 0x14) = 0;
    key_off(h);
}

void Driver::vibrato(int h) { // 0x0182
    if (ch(h, 0x13)) {
        ch(h, 0x13)--;
        return;
    }
    if (!ch(h, 0x14)) return;
    ch(h, 0x14)--;
    unsigned s = ch(h, 0x15) + ch(h, 0x16);
    ch(h, 0x16) = uint8_t(s);
    unsigned c = s >> 8;
    uint8_t a = ch(h, 0x17);
    if (!(a & 0x80)) {
        unsigned t = ch(h, 0x27) + a + c;
        ch(h, 0x27) = uint8_t(t);
        if (t > 0xFF) ch(h, 0x28)++;
        if (!ch(h, 0x28) || ch(h, 0x27) < 0x80) return;
        ch(h, 0x27) = uint8_t(ch(h, 0x27) - 0x80);
        ch(h, 0x28)--;
        ch(h, 0x29) = uint8_t(ch(h, 0x29) + 8);
        return;
    }
    int t = ch(h, 0x27) - uint8_t(-a) - int(c);
    ch(h, 0x27) = uint8_t(t);
    if (t >= 0) return;
    if (!(--ch(h, 0x28) & 0x80)) return;
    ch(h, 0x28) = uint8_t(ch(h, 0x28) + 2);
    ch(h, 0x27) = uint8_t(uint8_t(t) + 0x80);
    ch(h, 0x29) = uint8_t(ch(h, 0x29) - 8);
}

void Driver::mute_all() { // 0x01D7
    if (!ram[0x84]) return;
    for (int h = 1; h <= 7; h++)
        for (int k = 0; k < 4; k++) write(ch(h, 12), uint8_t(0x40 + ch(h, 13) + k * 4), 0x7F);
}

// The pitch slides toward its target (0x2D-0x2F) by 0x2B/0x2C a step.
void Driver::slide(int h) { // 0x0239
    if (!(ch(h, 4) & 0x10)) return;
    int k = 2;
    while (k >= 0 && ch(h, 0x2D + k) == ch(h, 0x27 + k)) k--;
    if (k < 0) return;
    bool down = ch(h, 0x2D + k) < ch(h, 0x27 + k);
    unsigned s = ch(h, 0x2A) + ch(h, 0x2B);
    ch(h, 0x2A) = uint8_t(s);
    unsigned c = s >> 8;
    if (!down) {
        unsigned t = ch(h, 0x2C) + ch(h, 0x27) + c;
        ch(h, 0x27) = uint8_t(t);
        if (t > 0xFF) ch(h, 0x28)++;
        if (ch(h, 0x28) && ch(h, 0x27) >= 0x80) {
            ch(h, 0x27) = uint8_t(ch(h, 0x27) - 0x80);
            ch(h, 0x28)--;
            ch(h, 0x29) = uint8_t(ch(h, 0x29) + 8);
        }
        // 0x0279: stop at the target (byte by byte, as the original).
        for (int i = 2; i >= 0; i--)
            if (ch(h, 0x27 + i) < ch(h, 0x2D + i)) return;
    } else {
        int t = ch(h, 0x27) - ch(h, 0x2C) - int(c);
        ch(h, 0x27) = uint8_t(t);
        if (t < 0 && (--ch(h, 0x28) & 0x80)) {
            ch(h, 0x28) = uint8_t(ch(h, 0x28) + 2);
            ch(h, 0x27) = uint8_t(uint8_t(t) + 0x80);
            ch(h, 0x29) = uint8_t(ch(h, 0x29) - 8);
        }
        for (int i = 2; i >= 0; i--) // 0x02AF
            if (ch(h, 0x2D + i) < ch(h, 0x27 + i)) return;
    }
    for (int i = 0; i < 3; i++) ch(h, 0x27 + i) = ch(h, 0x2D + i); // 0x02C1
}

void Driver::freq(int h) { freq(h, uint16_t(ch(h, 0x27) | ch(h, 0x28) << 8), ch(h, 0x29)); } // 0x02D0

void Driver::freq(int h, uint16_t de, uint8_t a) { // 0x02D7: the table at 0x0B72
    uint16_t t = uint16_t(0x0B72 + de * 2);
    uint8_t b = rd(t);
    a |= rd(uint16_t(t + 1));
    int e = ch(h, 12);
    uint8_t c = uint8_t(0xA4 + ch(h, 13));
    write(e, c, a);
    write(e, uint8_t(c - 4), b);
}

void Driver::note(int h, uint8_t a) { // 0x0330
    if (!(ch(h, 15) & 0x80)) a = uint8_t(a + ram[0x337]);
    a = uint8_t(a + ch(h, 0x10));
    uint8_t blk = rd(uint16_t(0x06CB + (a >> 1)));
    uint16_t de = uint16_t(rd(uint16_t(0x0630 + a)) * 2);
    if (ch(h, 4) & 0x10) {
        ch(h, 0x2D) = uint8_t(de);
        ch(h, 0x2E) = uint8_t(de >> 8);
        ch(h, 0x2F) = blk;
        ch(h, 0x2A) = 0;
        return;
    }
    ch(h, 0x27) = uint8_t(de);
    ch(h, 0x28) = uint8_t(de >> 8);
    ch(h, 0x29) = blk;
    if (!(ch(h, 4) & 0x20)) freq(h, de, blk);
}

void Driver::channel(int h) { // 0x0430
    uint8_t a = ch(h, 15);
    if (!a) return;
    ix = uint16_t(ch(h, 8) | ch(h, 9) << 8);
    uint16_t de = uint16_t(ch(h, 0) | ch(h, 1) << 8);
    if ((a & 0x80) || !ram[0x85]) {
        if (!--ch(h, 5)) return events(h, de);
        release(h, de, ix);
    }
    vibrato(h);
    slide(h);
    if (!(ch(h, 4) & 0x20)) freq(h);
}

// The sequence from de: notes (0-0x7F), commands (0x80-0x9F), instruments
// (0xA0-0xDF), note lengths (0xE0-0xFF), up to the next note.
void Driver::events(int h, uint16_t de) { // 0x0466
    for (;;) {
        uint8_t a = rd(de++);
        if (a < 0x80) {
            ch(h, 7) = a;
            ch(h, 0) = uint8_t(de);
            ch(h, 1) = uint8_t(de >> 8);
            if (!(ch(h, 4) & 0x21)) write(0, 0x28, ch(h, 14));
            note(h, ch(h, 7));
            if (!(ch(h, 4) & 0x20)) write(0, 0x28, uint8_t(ch(h, 14) | 0xF0));
            ch(h, 5) = ch(h, 6);
            return;
        }
        if (a >= 0xE0) { // 0x0461
            ch(h, 6) = uint8_t(a - 0xDF);
            continue;
        }
        if (a >= 0xA0) { // 0x06AE
            instrument(h, a);
            continue;
        }
        auto save = [&] { // 0x06C5
            ch(h, 0) = uint8_t(de);
            ch(h, 1) = uint8_t(de >> 8);
        };
        switch (a) { // the table at 0x091D
        case 0x80: { // 0x0964: the next pattern (the list's end: loop, or stop)
            ram[0x749] = ram[0x80];
            uint16_t bc = uint16_t(ch(h, 2) | ch(h, 3) << 8);
            for (;;) {
                de = uint16_t(rd(bc) | rd(uint16_t(bc + 1)) << 8);
                bc = uint16_t(bc + 2);
                if (de) {
                    ch(h, 2) = uint8_t(bc);
                    ch(h, 3) = uint8_t(bc >> 8);
                    ch(h, 0) = uint8_t(de);
                    ch(h, 1) = uint8_t(de >> 8);
                    break;
                }
                if (!ram[0x956]) { // 0x0955: no loop (the original reads on from 0)
                    stop_music();
                    break;
                }
                ch(h, 2) = rd(bc);
                ch(h, 3) = rd(uint16_t(bc + 1));
                ram[0x749] = ram[0x80];
                bc = uint16_t(ch(h, 2) | ch(h, 3) << 8);
            }
            continue;
        }
        case 0x81: // 0x06BC: a rest
            key_off(h);
            [[fallthrough]];
        case 0x82: // 0x06BF: a tie
            ch(h, 5) = ch(h, 6);
            return save();
        case 0x83: // 0x00EF: vibrato
            ch(h, 0x13) = rd(de);
            ch(h, 0x14) = rd(uint16_t(de + 1));
            ch(h, 0x15) = rd(uint16_t(de + 2));
            ch(h, 0x16) = 0;
            ch(h, 0x17) = rd(uint16_t(de + 3));
            de = uint16_t(de + 4);
            continue;
        case 0x84: // 0x00E7: volume
            ch(h, 11) = rd(de++) & 0x7F;
            continue;
        case 0x85:
        case 0x89:
        case 0x96:
        case 0x97: // 0x0980
            return stop_music();
        case 0x86: // 0x005A: transpose
            ch(h, 0x10) = rd(de++);
            continue;
        case 0x87: // 0x0060: the music's transpose
            ram[0x337] = rd(de++);
            continue;
        case 0x88: // 0x0B44: the effect's end
            sfx_end(h);
            return;
        case 0x8A: // 0x04A8: tempo
            ram[0x4B0] = rd(de++);
            tempo();
            continue;
        case 0x8B: pan(h, uint8_t((rd(uint16_t(ix + 0x19)) & 0x3F) | 0x80)); continue; // 0x09A8: left
        case 0x8C: pan(h, uint8_t((rd(uint16_t(ix + 0x19)) & 0x3F) | 0x40)); continue; // 0x09B1: right
        case 0x8D: pan(h, uint8_t(rd(uint16_t(ix + 0x19)) | 0xC0)); continue;          // 0x09BA: both
        case 0x8E: // 0x06B4: the end (stays here)
            de--;
            ch(h, 5) = 0xFF;
            return save();
        case 0x8F: { // 0x0029: a loop's start and count
            uint8_t n = rd(de++);
            ch(h, 0x18) = uint8_t(de);
            ch(h, 0x19) = uint8_t(de >> 8);
            ch(h, 0x1A) = n;
            continue;
        }
        case 0x90: // 0x0230: the loop's end
            if (--ch(h, 0x1A)) de = uint16_t(ch(h, 0x18) | ch(h, 0x19) << 8);
            continue;
        case 0x91: // 0x00D9
            ch(h, 11) = uint8_t((rd(de++) + ch(h, 11)) & 0x7F);
            continue;
        case 0x92: // 0x00DF
            ch(h, 11) = uint8_t((ch(h, 11) - rd(de++)) & 0x7F);
            continue;
        case 0x93: ch(h, 4) |= 1; continue;              // 0x0033: legato
        case 0x94: ch(h, 4) &= uint8_t(~1); continue;    // 0x02F9
        case 0x95: // 0x09D7: jump
            ram[0x749] = ram[0x80];
            de = uint16_t(rd(de) | rd(uint16_t(de + 1)) << 8);
            continue;
        case 0x98: ram[0x8E] = rd(de++); continue; // 0x09E4: the music's volume
        case 0x99: // 0x03E3: slide
            ch(h, 0x2B) = rd(de++);
            ch(h, 0x2C) = rd(de++);
            ch(h, 4) |= 0x10;
            continue;
        case 0x9A: ch(h, 4) &= uint8_t(~0x10); continue; // 0x03F1
        case 0x9B: ch(h, 6) = rd(de++); continue;          // 0x03F6: note length
        default: return; // not in the table (the original would run off)
        }
    }
}

// The tempo (0x86) from the music's two values (0x04B0, 0x04B6).
void Driver::tempo() { // 0x04AD
    uint16_t hl = uint16_t((ram[0x4B0] | ram[0x4B1] << 8) << 3);
    uint8_t b = ram[0x4B6], c = 0xFF, a = 0xE1;
    bool borrow;
    do {
        c++;
        borrow = a < b;
        a = uint8_t(a - b);
    } while (!borrow);
    a = uint8_t(a + b);
    b >>= 1;
    if (a >= b) c++;
    a = 0;
    uint16_t bc = c;
    borrow = false;
    do {
        a++;
        int r = int(hl) - int(bc) - int(borrow);
        borrow = r < 0;
        hl = uint16_t(r);
    } while (!borrow);
    ram[0x86] = a;
}

void Driver::instrument(int h, uint8_t a) { // 0x0530
    ch(h, 10) = a;
    uint16_t base = (ch(h, 15) & 0x80) ? 0x0E72 : 0x1400;
    ix = uint16_t(base + uint8_t(a - 0xA0) * 0x20);
    ch(h, 8) = uint8_t(ix);
    ch(h, 9) = uint8_t(ix >> 8);
    ch(h, 0x22) = rd(uint16_t(ix + 0x18)) & 7;
    for (int k = 0; k < 4; k++) ch(h, 0x23 + k) = rd(uint16_t(ix + 4 + k));
    if (ch(h, 4) & 0x20) { // 0x05B7: lent to an effect: no writes
        ch(h, 0x10) = rd(uint16_t(ix + 0x1B));
        ch(h, 4) = 0x20;
        ch(h, 11) = 0x7F;
        return;
    }
    int e = ch(h, 12);
    uint8_t c = uint8_t(0x30 + ch(h, 13));
    for (int k = 0; k < 4; k++, c = uint8_t(c + 4)) write(e, c, rd(uint16_t(ix + k)));  // multiply, detune
    for (int k = 0; k < 4; k++, c = uint8_t(c + 4)) write(e, c, 0x7F);                    // levels off
    for (int k = 0; k < 16; k++, c = uint8_t(c + 4)) write(e, c, rd(uint16_t(ix + 8 + k))); // envelopes
    c = uint8_t(c + 0x20);
    write(e, c, rd(uint16_t(ix + 0x18))); // feedback, algorithm
    write(e, uint8_t(c + 4), rd(uint16_t(ix + 0x19))); // pan, modulation
    ch(h, 0x10) = rd(uint16_t(ix + 0x1B));
    ch(h, 4) = 0;
    ch(h, 11) = 0x7F;
}

// 0x8D: an effect stopped (0xFF: both).
void Driver::sfx_stop_cmd() { // 0x05CA
    uint8_t a = ram[0x8D];
    if (!a) return;
    ram[0x8D] = 0;
    if (a == 0xFF) {
        sfx_end(sfx_end(6) + 1);
        return;
    }
    a |= 0x80;
    if (a == ram[0x60F]) sfx_end(6);
    if (a == ram[0x70F]) sfx_end(7);
}

// 0x80: a music started (bit 7: it loops), from the table at bank 0x8002.
void Driver::music_start() { // 0x0730
    uint8_t a = ram[0x81] ? ram[0x749] : ram[0x80];
    if (!a) return;
    ram[0x956] = a & 0x80;
    stop_music();
    bank_base();
    a &= 0x7F;
    if (uint8_t(a - 1) >= rd(0x8002)) return;
    uint16_t hl = uint16_t(0x8004 + uint8_t(a - 1) * 4);
    ram[0x81] = a;
    uint8_t dh = rd(uint16_t(hl + 2)), dl = rd(uint16_t(hl + 3));
    hl = uint16_t(0x8000 | (dh & 0x7F) << 8 | dl);
    uint16_t de = uint16_t(rd(hl) | rd(uint16_t(hl + 1)) << 8);
    hl = uint16_t(hl + 2);
    for (int i = 0; i < 0xBFF; i++) ram[0x1400 + i] = rd(uint16_t(hl + i)); // the music to RAM
    ram[0x4B0] = rd(de++);
    ram[0x4B6] = rd(de++);
    tempo();
    write(0, 0x22, rd(de++)); // LFO
    ram[0x8E] = rd(de++);
    for (int h = 1; h <= 6; h++) channel_start(h, de);
    ram[0x337] = 0;
    ram[0x84] = 0;
    ram[0x17] = 0;
    ram[0x85] = 1;
}

void Driver::channel_start(int h, uint16_t& de) { // 0x07D4
    ch(h, 4) = 0;
    ch(h, 5) = 1;
    ch(h, 10) = 0;
    ch(h, 0x10) = 0;
    ch(h, 0x14) = 0;
    uint16_t bc = uint16_t(rd(de) | rd(uint16_t(de + 1)) << 8);
    de = uint16_t(de + 2);
    if (!bc) return;
    ch(h, 0) = rd(bc);
    ch(h, 1) = rd(uint16_t(bc + 1));
    bc = uint16_t(bc + 2);
    ch(h, 2) = uint8_t(bc);
    ch(h, 3) = uint8_t(bc >> 8);
    ch(h, 15)++;
}

// 0x82: an effect (table 0x10F2) on channel 6, else on 5 (taken from the
// music; struct 7), else instead of channel 6's.
void Driver::sfx_start() { // 0x07FD
    uint8_t a = ram[0x82];
    if (!a) return;
    ram[0x83] = a;
    if (uint8_t(a - 1) >= 0x1F) return;
    uint16_t de = uint16_t(rd(uint16_t(0x10F2 + (a - 1) * 2)) | rd(uint16_t(0x10F3 + (a - 1) * 2)) << 8);
    int h = 6;
    if (!ram[0x60F]) { // 0x082F
        ram[0x60F] = uint8_t(ram[0x83] | 0x80);
        ram[0x82] = 0;
        ch(6, 4) = 0;
        ch(6, 0x14) = 0;
        return events(6, de);
    }
    if (!ram[0x70F]) {
        key_off(5);
        ch(5, 4) |= 0x20;
        h = 7;
    }
    ch(h, 15) = uint8_t(ram[0x83] | 0x80); // 0x0842
    ram[0x82] = 0;
    ch(h, 4) = 0;
    ch(h, 0x14) = 0;
    key_off(h);
    ch(h, 5) = 4;
    ch(h, 0) = uint8_t(de);
    ch(h, 1) = uint8_t(de >> 8);
}

void Driver::volumes() { // 0x0861
    for (int h : {1, 2, 3, 4, 6}) volume(h);
    volume((ch(5, 4) & 0x20) ? 7 : 5);
}

// The operators' levels: the carriers (by algorithm, 0x05EF) scaled by
// the channel's volume and, for the music, its volume (0x8E).
void Driver::volume(int h) { // 0x0892
    ix = uint16_t(h << 8);
    uint16_t hl = 0;
    uint8_t e = ch(h, 11);
    if (e) {
        uint8_t a = 0x80;
        bool on = true;
        if (!(ch(h, 15) & 0x80)) {
            a = ram[0x8E] & 0x7F;
            if (!a) on = false;
            else a++;
        }
        if (on) {
            uint16_t de = uint8_t(e + 1);
            for (int i = 0; i < 8; i++, de = uint16_t(de << 1))
                if (a >> i & 1) hl = uint16_t(hl + de);
            hl = uint16_t(hl << 1);
        }
    }
    uint8_t b = uint8_t(hl >> 8);
    int pe = ch(h, 12);
    uint8_t c = uint8_t(0x40 + ch(h, 13));
    uint8_t carriers = rd(uint16_t(0x05EF + ch(h, 0x22)));
    for (int k = 0; k < 4; k++, c = uint8_t(c + 4)) {
        uint8_t tl = ch(h, 0x23 + k);
        if (carriers & (8 >> k)) scaled_tl(pe, c, uint8_t(0x7F - tl), b);
        else write(pe, c, tl);
    }
}

void Driver::scaled_tl(int e, uint8_t c, uint8_t a, uint8_t b) { // 0x0130
    if (!a) return write(e, c, 0x7F);
    uint16_t hl = uint16_t(a * b * 2);
    write(e, c, uint8_t(0x7F - (hl >> 8)));
}

void Driver::stop_music() { // 0x0981
    ram[0x81] = 0;
    ram[0x749] = 0;
    ram[0x80] = 0;
    for (int h = 1; h <= 7; h++) {
        ch(h, 15) = 0;
        ch(h, 4) = 0;
        for (int k = 0; k < 4; k++) ch(h, 0x23 + k) = 0x7F;
    }
}

void Driver::pan(int h, uint8_t a) { // 0x09BF
    if (ch(h, 4) & 0x20) return;
    write(ch(h, 12), uint8_t(0xB4 + ch(h, 13)), a);
}

// 0x91: an effect's slide target (0x92-0x94).
void Driver::sfx_params() { // 0x0B1D
    uint8_t a = ram[0x91];
    if (!a) return;
    ram[0x91] = 0;
    a |= 0x80;
    int h;
    if (a == ram[0x60F]) h = 6;
    else if (a == ram[0x70F]) h = 7;
    else return;
    ch(h, 0x2D) = ram[0x92];
    ch(h, 0x2E) = ram[0x93];
    ch(h, 0x2F) = uint8_t(ram[0x94] * 8);
    ch(h, 0x2B) = 0;
}

int Driver::sfx_end(int h) { // 0x0B45
    ram[0x83] = 0;
    ch(h, 15) = 0;
    ch(h, 0x14) = 0;
    ch(h, 4) = 0;
    key_off(h);
    if (h != 7) return h;
    ram[0x504] &= uint8_t(~0x20); // channel 5 back to the music
    uint8_t v = ram[0x50B];
    instrument(5, ram[0x50A]);
    ram[0x50B] = v;
    freq(5);
    return 7;
}

} // namespace snd
