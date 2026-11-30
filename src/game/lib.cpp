// Core library: pads, random numbers, palette fades, the VDP DMA
// descriptors, resources.
#include "game.hpp"

#include "../display.hpp"
#include "../host.hpp"

#include <algorithm>

namespace game {

void WaitVBlank() { host::frame(); } // 0x10B8 (the status flag wait) / 0x10C8 + 0x10B8 (0xA10)

void SetVdpMode2(uint16_t w) {
    vdp_mode2 = w;
    display::reg(w);
}

// --- pads ------------------------------------------------------------------

// A pad's state as 0xCF6 reads it: high word nonzero when present; buttons
// active high: 15 Start, 14 A, 13 C, 12 B, 11 Right, 10 Left, 9 Down, 8 Up,
// 2 X (six-button pad).
static uint32_t PadState(int player) {
    uint16_t p = host::pad(player);
    uint16_t b = uint16_t((p & 1 ? 0x100 : 0) | (p & 2 ? 0x200 : 0) | (p & 4 ? 0x400 : 0) | (p & 8 ? 0x800 : 0) |
                          (p & 16 ? 0x1000 : 0) | (p & 32 ? 0x2000 : 0) | (p & 64 ? 0x4000 : 0) |
                          (p & 128 ? 0x8000 : 0) | (p & 256 ? 4 : 0));
    return 0x01000000u | b;
}

void ReadPads() { // 0x6F8
    if (demo_mode) return;
    G16(0x429C) = pad_held1;
    G16(0x429E) = pad_held2;
    pad_held1 = 0;
    pad_held2 = 0;
    G32(0x4CD0) = PadState(0); // 0xCD8
    G32(0x4CDA) = PadState(1);
    uint32_t a2 = GA(0x4CC6);
    int slot = 0;
    uint16_t left = G16(0x427E);
    for (int d6 = 2; d6 >= 0;) {
        // dbne: skip absent pads.
        do {
            a2 += 10;
        } while (md::rd16(a2) == 0 && --d6 >= 0);
        if (d6 < 0) break;
        uint16_t b = md::rd16(a2 + 2);
        G16(0x4282 + slot) = b;
        G16(0x428C + slot) |= uint16_t((b ^ G16(0x429C + slot)) & b);
        slot += 2;
        if (--left == 0) break;
        d6--;
    }
}

void ClearInput() { // 0x1376
    G16(0x4280) = 0;
    G16(0x428A) = 0;
    pad_held1 = 0;
    pad_new1 = 0;
    G16(0x4294) = 0;
    pad_held2 = 0;
    pad_new2 = 0;
    G16(0x4296) = 0;
}

void LatchPresses() { // 0x139A
    uint16_t h = pad_held1, last = G16(0x4294);
    G16(0x4294) = h;
    pad_new1 = uint16_t((h ^ last) & h);
    h = pad_held2;
    last = G16(0x4296);
    G16(0x4296) = h;
    pad_new2 = uint16_t((h ^ last) & h);
}

void WaitPress() { // 0x136A
    while (pad_new1 == 0) host::frame();
    pad_new1 = 0;
}

void Delay(int) {} // 0x13C4: a busy loop of a fraction of a frame

// --- random numbers --------------------------------------------------------

void SeedRandom(uint16_t seed) { // 0x1300
    G16(0x51E6) = demo_mode ? 1 : seed;
    G16(0x51E8) = 0;
}

uint16_t Random() { // 0x131C
    if (demo_mode) return 1;
    uint32_t s = rng_state * 0x015A43E5u + 1;
    rng_state = s;
    return uint16_t((s >> 16) & 0x7FFF);
}

// --- DMA descriptors -------------------------------------------------------
// 16 bytes, as written to the VDP: registers 0x94/0x93 (length in words),
// 0x97/0x96/0x95 (source / 2) in the odd bytes, the destination command
// long at +0xC.

void SetDmaDesc(uint32_t desc, uint16_t vram, uint32_t src, uint16_t words) { // 0xBB0
    md::wr8(desc + 1, uint8_t(words >> 8));
    md::wr8(desc + 3, uint8_t(words));
    uint32_t s = src >> 1;
    md::wr8(desc + 5, uint8_t(s >> 24));
    md::wr8(desc + 7, uint8_t(s >> 16));
    md::wr8(desc + 9, uint8_t(s >> 8));
    md::wr8(desc + 0xB, uint8_t(s));
    md::wr16(desc + 0xC, uint16_t((vram & 0x3FFF) | 0x4000));
    md::wr16(desc + 0xE, uint16_t(((vram >> 14) & 3) | 0x80));
}

void SetCramDmaDesc(uint32_t desc, uint16_t addr, uint32_t src, uint16_t words) { // 0xBDA
    md::wr8(desc + 1, uint8_t(words >> 8));
    md::wr8(desc + 3, uint8_t(words));
    uint32_t s = src >> 1;
    md::wr8(desc + 5, uint8_t(s >> 24));
    md::wr8(desc + 7, uint8_t(s >> 16));
    md::wr8(desc + 9, uint8_t(s >> 8));
    md::wr8(desc + 0xB, uint8_t(s));
    md::wr16(desc + 0xC, uint16_t((addr & 0xFFEF) | 0xC000));
    md::wr16(desc + 0xE, 0x80);
}

void InitDmaDescs() { // 0xB88
    uint32_t a = GA(0x776C);
    for (int i = 0; i < 8; i++, a += 16) {
        md::wr8(a, 0x94);
        md::wr8(a + 2, 0x93);
        md::wr8(a + 4, 0x00);
        md::wr8(a + 6, 0x97);
        md::wr8(a + 8, 0x96);
        md::wr8(a + 0xA, 0x95);
    }
    G32(0x38E6) = md::rd32(0xCD4); // RunDma's last command write, run from RAM
}

void RunDma(uint32_t desc) { // 0xBFA
    uint32_t words = uint32_t(md::rd8(desc + 1) << 8 | md::rd8(desc + 3));
    if (words == 0) words = 0x10000;
    uint32_t src = uint32_t(md::rd8(desc + 7) << 16 | md::rd8(desc + 9) << 8 | md::rd8(desc + 0xB)) << 1;
    uint32_t cmd = md::rd32(desc + 0xC);
    uint16_t addr = uint16_t(((cmd >> 16) & 0x3FFF) | ((cmd & 3) << 14));
    int target = int(((cmd >> 30) & 3) | ((cmd >> 2) & 4)); // CD bits: 1 VRAM, 3 CRAM, 5 VSRAM
    int step = display::cfg.autoinc;
    for (uint32_t i = 0; i < words; i++, src += 2, addr = uint16_t(addr + step)) {
        uint16_t v = md::rd16(src);
        if (target == 1) display::vram_w16(addr, v);
        else if (target == 3) display::cram_w16((addr >> 1) & 63, v);
        else if (target == 5) display::vsram_w16((addr >> 1) & 63, v);
    }
}

// --- palette -----------------------------------------------------------------

void UploadPaletteAll() { RunDma(GA(0x777C)); } // 0x163C

void UploadPalette() { // 0x1612
    if (G16(0x4264) | G16(0x4266) | G16(0x4268) | G16(0x426A) | G16(0x426C) | G16(0x426E)) {
        UploadPaletteAll();
        return;
    }
    if (int8_t(fade_level) < 0x10) return;
    RunDma(GA(0x776C));
}

static void ClearCram() { // 0x7D0
    for (int i = 0; i < 64; i++) display::cram_w16(i, 0);
}

void ApplyFade() { // 0x11CE
    int level = int8_t(fade_level);
    uint32_t src = palette, dst = palette_out;
    for (int line = 3; line >= 0; line--) {
        bool fade = (fade_lines >> line) & 1;
        for (int i = 0; i < 16; i++, src += 2, dst += 2) {
            uint16_t c = md::rd16(src);
            if (!fade) {
                md::wr16(dst, c);
                continue;
            }
            uint16_t o = 0;
            for (int k = 0; k < 3; k++) {
                int comp = (c >> (4 * k)) & 0xE;
                o = uint16_t(o | ((((comp * level) & 0xFFFF) >> 4) & 0xE) << (4 * k));
            }
            md::wr16(dst, o);
        }
    }
}

void ApplyTint() { // 0x1224
    int r = G16(0x4264) | G16(0x426A), g = G16(0x4266) | G16(0x426C), b = G16(0x4268) | G16(0x426E);
    bool darken = int8_t(G8(0x4271)) < 0;
    // Word arithmetic as the original: sub.w then negative -> 0, add.w then
    // above the maximum (unsigned) -> the maximum.
    auto down = [](int c, int d) { return int16_t(c - d) < 0 ? 0 : uint16_t(c - d); };
    auto up = [](int c, int d, int top) { return uint16_t(c + d) > top ? top : uint16_t(c + d); };
    for (int i = 1; i < 64; i++) {
        int c = md::rd16(palette + i * 2);
        int cr = c & 0xE, cg = c & 0xE0, cb = c & 0xE00;
        if (darken) {
            cr = down(cr, r);
            cg = down(cg, g);
            cb = down(cb, b);
        } else {
            cr = up(cr, r, 0xE);
            cg = up(cg, g, 0xE0);
            cb = up(cb, b, 0xE00);
        }
        md::wr16(palette_out + i * 2, uint16_t(cr + cg + cb));
    }
}

static void FadeStep() {
    ApplyFade();
    WaitVBlank();
    ReadPads();
    UploadPaletteAll();
    Delay(8);
}

void FadeIn() { // 0x10F6
    fade_lines = 0xF;
    ClearCram();
    SetVdpMode2(0x8164);
    fade_level = 0;
    do {
        FadeStep();
        fade_level++;
    } while (int8_t(fade_level) <= 0x10);
    ApplyTint();
}

void FadeOut() { // 0x1136
    fade_level = 0x10;
    fade_lines = 0xF;
    do {
        FadeStep();
        fade_level--;
    } while (int8_t(fade_level) >= 0);
    SetVdpMode2(0x8124);
    vdp_mode1 = 0x8004;
    display::reg(0x8004);
}

void FadeOutLines(uint8_t lines) { // 0x117C
    fade_lines = lines;
    fade_level = 0x10;
    do {
        FadeStep();
        fade_level--;
    } while (int8_t(fade_level) >= 0);
    uint32_t a = palette;
    for (int line = 3; line >= 0; line--, a += 0x20)
        if ((fade_lines >> line) & 1)
            for (int i = 0; i < 16; i++) md::wr16(a + i * 2, 0);
}

// --- VDP set-up ------------------------------------------------------------

void SetupVdp() { // 0x938
    static const uint16_t dims[4] = {0x20, 0x40, 0, 0x80}, shifts[4] = {6, 7, 0, 8};
    uint16_t size = G16(0x4CB4);
    display::reg(uint16_t(0x9000 | size));
    display::reg(uint16_t(0x8D00 | ((G16(0x4CB6) >> 10) & 0xFF)));
    display::reg(uint16_t(0x8200 | ((G16(0x4CBC) >> 10) & 0xFF)));
    display::reg(uint16_t(0x8300 | ((G16(0x4CBE) >> 10) & 0xFF)));
    display::reg(uint16_t(0x8400 | ((G16(0x4CC0) >> 13) & 0xFF)));
    display::reg(uint16_t(0x8500 | ((G16(0x4CC2) >> 9) & 0xFF)));
    uint16_t w = dims[size & 3];
    G16(0x3A74) = w;
    G16(0x3A76) = uint16_t(w - 1);
    G16(0x3A84) = shifts[size & 3];
    uint16_t h = dims[(size & 0x30) >> 4];
    G16(0x3A78) = h;
    G16(0x3A7A) = uint16_t(h - 1);
    G16(0x3A7C) = uint16_t(w * h);
    G16(0x3A7E) = uint16_t(G16(0x4CB8) >> 5);
    G16(0x3A80) = uint16_t(G16(0x4CBA) >> 5);
    G16(0x3A82) = uint16_t(G16(0x4CC4) >> 5);
    for (int i = 0; i < 6; i++) G16(0x4264 + i * 2) = 0;
}

// --- resources -------------------------------------------------------------
// The table at 0x6B000 has a long per resource: bits 0-23 the offset from
// the table, bit 30 packed (LZSS), bit 29 an odd byte count.

constexpr uint32_t kResTable = 0x6B000;

bool ResPacked(uint16_t id) { return md::rd32(kResTable + id * 4) & 0x40000000; } // 0xE20

uint32_t ResSize(uint16_t id) { // 0xE38
    uint32_t a = kResTable + uint32_t(id) * 4;
    uint32_t start = md::rd32(a) & 0xFFFFFF, end = md::rd32(a + 4) & 0xFFFFFF;
    uint32_t n = end - start;
    if (md::rd32(a) & 0x20000000) n = (n & 0xFFFF0000) | uint16_t(n - 1);
    return n;
}

uint32_t ResPtr(uint16_t id) { return (md::rd32(kResTable + uint32_t(id) * 4) & 0xFFFFFF) + kResTable; } // 0xE74

// LZSS: a flag byte per 8 items (bit set: a literal byte; clear: two bytes,
// offset low 8 bits + (high nibble of the second << 8)... see below), a 4 KB
// window at RAM 0xFF5328 cleared first. Returns the end of the output.
uint32_t Unpack(uint32_t src, uint32_t n, uint32_t dest) { // 0xEDC
    const uint32_t win = GA(0x5328);
    for (uint32_t i = 0; i < 0x1000; i++) md::wr8(win + i, 0);
    if (const std::vector<uint8_t>* u = md::unpacked ? md::unpacked(src) : nullptr) { // data from files
        for (size_t i = 0; i < u->size(); i++) {
            md::wr8(win + (i & 0xFFF), (*u)[i]);
            md::wr8(dest++, (*u)[i]);
        }
        return dest;
    }
    int32_t left = int32_t(n) - 1;
    uint32_t wp = 0;
    uint16_t flags = 0;
    while (left >= 0) {
        if (!(flags & 0x100)) {
            flags = uint16_t(0xFF00 | md::rd8(src++));
            left--;
        }
        bool lit = flags & 1;
        flags >>= 1;
        if (lit) {
            uint8_t b = md::rd8(src++);
            md::wr8(win + wp, b);
            md::wr8(dest++, b);
            wp = (wp + 1) & 0xFFF;
            left--;
            continue;
        }
        uint8_t lo = md::rd8(src), hi = md::rd8(src + 1);
        src += 2;
        uint32_t off = uint32_t((hi & 0xF) << 8 | lo);
        int count = (hi >> 4) + 3;
        for (int k = 0; k < count; k++) {
            uint8_t b = md::rd8(win + off);
            md::wr8(win + wp, b);
            md::wr8(dest++, b);
            wp = (wp + 1) & 0xFFF;
            off = (off + 1) & 0xFFF;
        }
        left -= 2;
    }
    return dest;
}

uint32_t ResLoad(uint16_t id, uint32_t dest) { // 0xEAE
    if (id == 0xFFFF) {
        G32(0x38DE) = dest;
        return dest;
    }
    uint32_t src = ResPtr(id);
    uint32_t n = ResSize(id) - 2;
    dest = Unpack(src + 2, n, dest); // the end, as a1 after the unpack
    G32(0x38DE) = dest;
    return dest;
}

// Unpacks resource id straight into VRAM at vram: the output bytes go out
// as words (each second byte completes one).
void ResToVram(uint16_t id, uint16_t vram) { // 0xF88
    if (id == 0xFFFF) return;
    uint32_t src = ResPtr(id) + 2;
    int32_t left = int32_t(ResSize(id) - 2) - 1;
    uint8_t* win = md::ram_ptr(GA(0x5328));
    std::fill(win, win + 0x1000, 0);
    uint32_t wp = 0;
    uint16_t flags = 0, word = 0, phase = 0x5555;
    int step = display::cfg.autoinc;
    auto out = [&](uint8_t b) {
        win[wp] = b;
        wp = (wp + 1) & 0xFFF;
        word = uint16_t(word << 8 | b);
        bool carry = phase & 0x8000;
        phase = uint16_t(phase << 1 | (carry ? 1 : 0));
        if (carry) {
            display::vram_w16(vram, word);
            vram = uint16_t(vram + step);
        }
    };
    if (const std::vector<uint8_t>* u = md::unpacked ? md::unpacked(src) : nullptr) { // data from files
        for (uint8_t b : *u) out(b);
        return;
    }
    while (left >= 0) {
        if (!(flags & 0x100)) {
            flags = uint16_t(0xFF00 | md::rd8(src++));
            left--;
        }
        bool lit = flags & 1;
        flags >>= 1;
        if (lit) {
            out(md::rd8(src++));
            left--;
            continue;
        }
        uint8_t lo = md::rd8(src), hi = md::rd8(src + 1);
        src += 2;
        uint32_t off = uint32_t((hi & 0xF) << 8 | lo);
        int count = (hi >> 4) + 3;
        for (int k = 0; k < count; k++) {
            out(win[off]);
            off = (off + 1) & 0xFFF;
        }
        left -= 2;
    }
}

// An unpacked resource copied to VRAM.
void ResCopyToVram(uint16_t id, uint16_t vram) { // 0x107C -> 0x852
    uint32_t src = ResPtr(id), n = ResSize(id);
    int step = display::cfg.autoinc;
    // The count's low word only: a word, then longs (dbra: 0 is 0x10000).
    uint32_t words = ((n & 2) ? 1 : 0) + (uint16_t((uint16_t(n) >> 2) - 1) + 1u) * 2;
    for (uint32_t i = 0; i < words; i++, src += 2, vram = uint16_t(vram + step))
        display::vram_w16(vram, md::rd16(src));
}


// --- VDP memory helpers ----------------------------------------------------

void ClearHScroll(int longs) { // 0x826
    for (int i = 0; i < longs * 2; i++) display::vram_w16(uint16_t(G16(0x4CB6) + i * 2), 0);
}

void ClearVram() { std::fill(display::vram, display::vram + 0x10000, 0); } // 0x7E2

void ClearSprites() { // 0x10D8
    for (int i = 0; i < 0x140; i++) display::vram_w16(uint16_t(G16(0x4CC2) + i * 2), 0);
}

// The sprite list(s) in RAM (0x42B2): every entry hidden (y 1), linked
// to the next.
static void InitSpriteList(uint32_t a, int n) {
    for (int i = 0; i < n; i++, a += 8) {
        md::wr16(a, 1);
        md::wr16(a + 2, uint16_t(i + 1));
        md::wr16(a + 4, 0);
        md::wr16(a + 6, 1);
    }
    md::wr8(a - 8 + 3, 0);
}

void InitSpriteList() { InitSpriteList(GA(0x42B2), 64); } // 0x880

void InitSpriteLists() { // 0x8B2
    for (int k = 0; k < 4; k++) InitSpriteList(GA(0x42B2) + k * 0x280, 80);
}

void SetSpriteDma() { SetDmaDesc(GA(0x778C), G16(0x4CC2), GA(0x42B2), 0x140); } // 0xC82

void SetSpriteDmas() { // 0xC96
    SetSpriteDma();
    SetDmaDesc(GA(0x779C), G16(0x4CC2), GA(0x42B2) + 0x500, 0x140);
}

void ClearPlaneA() { // 0x1422
    uint16_t a = G16(0x393C);
    for (int i = 0; i < G16(0x3A7C); i++, a = uint16_t(a + 2)) display::vram_w16(a, 0xE794);
}

void ClearScroll() { // 0x12D0
    display::vsram_w16(0, 0);
    display::vsram_w16(1, 0);
    display::vram_w16(G16(0x4CB6), 0);
    display::vram_w16(uint16_t(G16(0x4CB6) + 2), 0);
}

void FillPlane1(uint16_t a) { // 0x144A
    for (int i = 0; i < G16(0x3A7C); i++, a = uint16_t(a + 2)) display::vram_w16(a, 1);
}
void FillPlaneB1() { FillPlane1(G16(0x4CC0)); } // 0x1440
void FillPlaneA1() { FillPlane1(G16(0x4CBC)); } // 0x1446

static void WaitFrame() { host::frame(); } // 0xA10

// The shine across the SEGA logo: colours 2-12 cycle through 0xAAE.
void SegaShine() { // 0xA22
    for (int i = 0; i < 30; i++) WaitFrame();
    uint32_t t = GA(0x5328);
    md::wr8(t, 0);
    for (int k = 0; k < 10; k++) md::wr8(t + 1 + k, uint8_t(0x26 - k * 2));
    for (int n = 0; n < 20; n++) {
        for (int i = 0; i < 3; i++) WaitFrame();
        for (int k = 0; k <= 10; k++) {
            uint8_t v = uint8_t(md::rd8(t + k) + 2);
            if (v == 0x28) v = 0;
            md::wr8(t + k, v);
            display::cram_w16(2 + k, md::rd16(0xAAE + v));
        }
    }
    for (int i = 0; i < 30; i++) WaitFrame();
}

// The VBlank handlers, by vbl_mode (table 0x1576).
void VBlankMode(uint16_t mode) {
    display::race.on = false; // the race handlers set it again
    switch (mode >> 1) {
    case 0: return;                   // 0x15BE
    case 1: RaceVBlank0(); return;    // 0xB66C
    case 2: EquipVBlank(); return;    // 0x829C
    case 3: ShopVBlank(); return;     // 0x535A
    case 4: PasswordVBlank(); return; // 0x93C6
    case 5: HubVBlank(); return;      // 0x3146
    case 6: TitleVBlank(); return;    // 0x8888
    case 7: DivisionEndVBlank(); return; // 0x13B60
    case 8: SeasonVBlank(); return;   // 0x13B88
    case 9: ResultsVBlank(); return;  // 0x9C44
    case 10: ReadMenuKeys(); return;  // 0x1A42
    case 11: OptionsVBlank(); return; // 0x7996
    case 12: PickerVBlank(); return;  // 0x7210
    case 13: RaceVBlank1(); return;   // 0xB666
    case 14: RaceVBlank2(); return;   // 0xB672
    case 15: RaceVBlank3(); return;   // 0xB68A
    case 16: PauseVBlank(); return;   // 0xB6FA
    case 17: EndingVBlank(); return;  // 0x15600
    case 18: SavesVBlank(); return;   // port: the saves screen
    default: untranslated(md::rd32(0x1576 + (mode >> 1) * 4));
    }
}

} // namespace game
