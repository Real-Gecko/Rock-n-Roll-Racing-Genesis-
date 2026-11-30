// Text: a 1 KB ring of drawing commands at 0x7338 filled by the printing
// functions and drawn into plane A at VBlank; numbers; the race messages
// made of sprites.
#include "game.hpp"

#include "../display.hpp"

namespace game {

constexpr uint32_t kRing = GA(0x7338);
static U16 ring_write = G16(0x4222), ring_read = G16(0x4220);

static void RingPut(uint16_t& i, uint8_t b) {
    md::wr8(kRing + i, b);
    if (++i >= 0x400) i = 0;
}

static void RingPutWord(uint16_t& i, uint16_t w) { // 0x36CC (low byte first)
    RingPut(i, uint8_t(w));
    RingPut(i, uint8_t(w >> 8));
}

static uint16_t CellAddr(int col, int row) { // 0x369C
    return uint16_t((row << G16(0x3A84)) + col * 2 + G16(0x393C));
}

static void RingPutChar(uint16_t& i, uint16_t c) { // 0x36AE
    c &= 0xFF;
    if (c >= 0xE) c = uint16_t(c - 0x20);
    RingPut(i, uint8_t(c));
}

void PutChar(uint16_t c, int col, int row) { // 0x353C
    uint16_t i = ring_write;
    RingPutWord(i, 0x8000);
    RingPutWord(i, CellAddr(col, row));
    RingPutChar(i, c);
    ring_write = i;
}

// String id from the table at 0x37CE (offsets from 0x398C), 0-terminated;
// 0x0D starts the next row.
void PrintString(uint16_t id, int col, int row) { // 0x3652
    uint32_t s = md::rd16(0x37CE + id * 2) + 0x398C;
    uint16_t i = ring_write;
    RingPutWord(i, CellAddr(col, row));
    for (uint8_t c; (c = md::rd8(s++)) != 0;) RingPutChar(i, c);
    RingPutChar(i, 0xFF);
    ring_write = i;
}

// Port: an ASCII string, as PrintString does it.
void PrintText(const char* s, int col, int row) {
    uint16_t i = ring_write;
    RingPutWord(i, CellAddr(col, row));
    for (; *s; s++) RingPutChar(i, uint8_t(*s));
    RingPutChar(i, 0xFF);
    ring_write = i;
}

void PrintHexDigit(uint16_t v, int col, int row) { // 0x3522
    PutChar(uint16_t(v < 10 ? v + 0x30 : v - 10 + 0x41), col, row);
}

// BCD numbers, leading zeros dropped, a comma after the thousands, padded
// with spaces to 10 characters.
static U16 num_col = G16(0x420C), num_row = G16(0x420E), num_count = G16(0x421C);

// Up to two digits, the tens at col when not zero, the units at col + 1.
void PrintDecimal2(uint16_t v, int col, int row) { // 0x34D6
    int tens = 0;
    while (int16_t(v) >= 10) {
        v = uint16_t(v - 10);
        tens++;
    }
    num_col = v; // (the units kept there)
    if (tens) PutChar(uint16_t(tens + 0x30), col, row);
    PutChar(uint16_t(v + 0x30), col + 1, row);
}

// Up to two digits from col (the tens only when not zero).
void PrintDecimal(uint16_t v, int col, int row) { // 0x3488
    U16 at = G16(0x4214);
    at = uint16_t(col);
    int tens = 0;
    while (int16_t(v) >= 10) {
        v = uint16_t(v - 10);
        tens++;
    }
    num_col = v; // (the units kept there)
    if (tens) PutChar(uint16_t(tens + 0x30), at++, row);
    PutChar(uint16_t(v + 0x30), int16_t(at), row);
}

static void NumDigit(uint32_t d) { // 0x3462
    uint16_t c = uint16_t(d + 0x30);
    if (c == 0x30 && num_count == 0) return;
    num_count++;
    PutChar(c, int16_t(num_col++), int16_t(num_row));
}

static void NumComma() { // 0x3442
    if (!num_count) return;
    num_count++;
    PutChar(0x2C, int16_t(num_col++), int16_t(num_row));
}

static void PrintBcdDigits(uint32_t v) { // 0x3396
    NumDigit((v >> 20) & 0xF);
    NumDigit((v >> 16) & 0xF);
    NumDigit((v >> 12) & 0xF);
    NumComma();
    NumDigit((v >> 8) & 0xF);
    NumDigit((v >> 4) & 0xF);
    NumDigit(v & 0xF);
    if (num_count == 0) {
        PutChar(0x30, int16_t(num_col++), int16_t(num_row));
        num_count++;
    }
    while (num_count < 10) {
        num_count++;
        PutChar(0x20, int16_t(num_col++), int16_t(num_row));
    }
}

void PrintBcd(uint32_t v, int col, int row) { // 0x335E
    num_col = uint16_t(col);
    num_row = uint16_t(row);
    num_count = 0;
    PrintBcdDigits(v << 8);
}

// The player's money ($ and up to 7 BCD digits).
void PrintMoney(int col, int row) { PrintMoneyValue(G32(0x5322), col, row); } // 0x3354

void PrintMoneyValue(uint32_t v, int col, int row) { // 0x3374
    num_count = 0;
    num_col = uint16_t(col);
    num_row = uint16_t(row);
    PutChar(0x24, int16_t(num_col++), int16_t(num_row)); // 0x3434
    NumDigit(uint32_t(v << 24)); // as the original: the low word of v << 24 is 0
    NumComma();
    PrintBcdDigits(v);
}

// Draws the queued text (VBlank): one command per call.
bool TextFlushOne() { // 0x36EE
    uint16_t i = ring_read;
    if (i == ring_write) return false;
    auto get = [&]() {
        uint8_t b = md::rd8(kRing + i);
        if (++i >= 0x400) i = 0;
        return b;
    };
    auto word = [&]() {
        uint8_t lo = get();
        return uint16_t(get() << 8 | lo);
    };
    uint16_t addr = word();
    uint16_t attr = G16(0x393A);
    if (addr == 0x8000) {
        addr = word();
        display::vram_w16(addr, uint16_t((get() + 0x794) | attr));
        ring_read = i;
        TextFlushOne();
        return true;
    }
    uint16_t row = addr;
    for (;;) {
        uint8_t c = md::rd8(kRing + i);
        if (c == 0xDF) break;
        if (c == 0x0D) {
            row = uint16_t(row + (1 << G16(0x3A84)));
            addr = row;
        } else {
            display::vram_w16(addr, uint16_t((c + 0x794) | attr));
            addr = uint16_t(addr + display::cfg.autoinc);
        }
        if (++i >= 0x400) i = 0;
    }
    if (++i >= 0x400) i = 0;
    ring_read = i;
    return true;
}

void TextFlush() { TextFlushOne(); } // 0x36EE

void TextFlushAll() { // 0x379A
    while (ring_write != ring_read) TextFlushOne();
}

// --- the race messages (sprites) -----------------------------------------

// Sets the sprites at a0 for message n (table 0x4BEE) at x, y; 0x270F
// hides the four.
void SetMessageSprites(uint32_t a0, uint16_t n, uint16_t x, uint16_t y) { // 0x35FE
    if (n == 0x270F) {
        for (int i = 0; i < 4; i++) md::wr16(a0 + i * 8, 1);
        return;
    }
    x = uint16_t(x + 0x80);
    y = uint16_t(y + 0x80);
    uint32_t t = md::rd32(0x4BEE + n * 4);
    int count = int16_t(md::rd16(t));
    t += 2;
    for (int k = 0; k <= count; k++) {
        md::wr16(a0, y);
        md::wr16(a0 + 4, md::rd16(t));
        md::wr8(a0 + 2, md::rd8(t + 2));
        md::wr16(a0 + 6, uint16_t(x + md::rd16(t + 4)));
        t += 6;
        a0 += 8;
    }
}

void MessageTimers() { // 0x356E
    for (int p = 0; p < 2; p++) {
        U16 t = G16(0x7738 + p * 2);
        if (!t) continue;
        t = uint16_t(t - 1);
        if (!t) SetMessageSprites(p ? GA(0x47B2) : GA(0x42B2), 0x270F, 0, 0);
    }
}

void ShowMessage(uint16_t n, int player) { // 0x35A4
    if (attract || demo_mode) return;
    if (player == 1) {
        if (G16(0x394C) || G16(0x773A)) return;
        SetMessageSprites(GA(0x47B2), n, 0x78, 0x90);
        G16(0x773A) = 0x3C;
    } else if (player == 0) {
        if (G16(0x7738)) return;
        SetMessageSprites(GA(0x42B2), n, 0x78, 0x20);
        G16(0x7738) = 0x3C;
    }
}

} // namespace game
