// Passwords: the game state packed into 60 bits (+ a checksum), shown
// as 12 characters; the password entry screen.
#include "game.hpp"

#include "../host.hpp"

#include <rl_achievements.h>

namespace game {

// --- the 64-bit shift register at 0x773C (4 words, 0x773C on top) --------

static uint64_t Bits() {
    return uint64_t(G16(0x773C)) << 48 | uint64_t(G16(0x773E)) << 32 | uint64_t(G16(0x7740)) << 16 | G16(0x7742);
}

static void SetBits(uint64_t v) {
    G16(0x773C) = uint16_t(v >> 48);
    G16(0x773E) = uint16_t(v >> 32);
    G16(0x7740) = uint16_t(v >> 16);
    G16(0x7742) = uint16_t(v);
}

// n bits of v, lowest first, shifted in at the top.
static void Push(uint16_t v, int n) { // 0x938E
    uint64_t b = Bits();
    for (int i = 0; i < n; i++, v >>= 1) b = (b >> 1) | (uint64_t(v & 1) << 63);
    SetBits(b);
}

// n bits from the top.
static uint16_t Pull(int n) { // 0x93AA
    uint64_t b = Bits();
    uint16_t v = 0;
    for (int i = 0; i < n; i++) {
        v = uint16_t(v << 1 | (b >> 63));
        b <<= 1;
    }
    SetBits(b);
    return v;
}

static uint16_t Checksum() { // 0x9372
    return uint16_t(G16(0x773C) ^ G16(0x773E) ^ G16(0x7740) ^ G16(0x7742) ^ 0x6573);
}

static void Scramble() { // 0x90DE
    G32(0x773C) ^= 0xB29A56B2u;
    G32(0x7740) ^= 0xB2EBB200u;
}

// The fields (the original's stack frame -0x14..-1 of link a6).
struct Fields {
    uint8_t f[0x14] = {};
    uint8_t& operator[](int off) { return f[0x14 + off]; }
};

static void Encode(Fields& fr, uint32_t levels) { // 0x9004
    G32(0x773C) = 0;
    G32(0x7740) = 0;
    Push(md::rd8(levels + uint8_t(fr[-0x12] << 2)), 3);
    Push(md::rd8(levels + uint8_t(fr[-0x11] << 2)), 3);
    Push(md::rd8(levels + uint8_t((fr[-0x10] << 2) + 0x18)), 3);
    Push(fr[-0xF], 2);
    Push(fr[-0xE], 2);
    Push(fr[-0xD], 2);
    Push(fr[-0xC], 2);
    Push(fr[-0xB], 3);
    Push(md::rd8(0x9497 + fr[-0xA]), 3);
    Push(fr[-9], 3);
    Push(fr[-8], 1);
    Push(fr[-7], 3);
    Push(uint8_t(fr[-4] >> 4), 4);
    Push(fr[-5], 4);
    Push(uint8_t(fr[-5] >> 4), 4);
    Push(fr[-2], 2);
    Push(Checksum(), 16);
    Scramble();
}

static void ToChars(int at) { // 0x934E
    for (int i = 0; i < 12; i++) G8(0x7754 + at + i) = md::rd8(0x93D8 + Pull(5));
}

static void MakePassword(int p) { // 0x8EC2 / 0x8F62
    Fields fr;
    fr[-0x12] = G8(0x50F8 + p);
    fr[-0x11] = G8(0x50FC + p);
    fr[-0x10] = G8(0x5100 + p);
    fr[-0xF] = G8(0x50CA + p);
    fr[-0xE] = G8(0x50CE + p);
    fr[-0xD] = G8(0x50D6 + p);
    fr[-0xC] = G8(0x50D2 + p);
    fr[-0xB] = G8(0x38FE + p);
    fr[-0xA] = G8(0x3900 + p);
    fr[-9] = G8(0x395E);
    fr[-8] = G8(0x395F);
    fr[-7] = G8(0x38FA + p);
    uint32_t money = G32(0x50DA + p * 4);
    fr[-6] = uint8_t(money >> 24);
    fr[-5] = uint8_t(money >> 16);
    fr[-4] = uint8_t(money >> 8);
    fr[-3] = uint8_t(money);
    fr[-2] = G8(0x390F);
    Encode(fr, GA(0x5132 + p));
    for (int i = 0; i < 4; i++) G16(0x7744 + p * 8 + i * 2) = G16(0x773C + i * 2);
    ToChars(p ? 0xC : 0);
}

void MakePasswords() { // 0x8EBA
    MakePassword(0);
    MakePassword(1);
}

// The secret password: the end of the season with Olaf on Inferno.
struct SecretEnding {};

// Decodes the 12 characters ending at 0x7754 + last; true when valid.
static bool Decode(int last) { // 0x8DF6
    G32(0x773C) = 0;
    G32(0x7740) = 0;
    for (int i = 11, k = last; i >= 0; i--, k--) Push(md::rd8(0x93E0 + G8(0x7754 + k)), 5);
    Scramble();
    if (G16(0x773C) == 0xDBB7 && G16(0x773E) == 0x6BA7 && G16(0x7740) == 0xC453 && G16(0x7742) == 0x4DF0) {
        G8(0x39D1) = 0;
        G8(0x38FA) = 6;
        G8(0x3904) = 6;
        G8(0x4ECE) = 1;
        G8(0x3962) = 0x1E;
        G8(0x395E) = 5;
        G8(0x395F) = 0;
        G8(0x390F) = 2;
        vbl_mode = 0;
        FadeOut();
        throw SecretEnding{};
    }
    G16(0x3A56) = Pull(16);
    return Checksum() == G16(0x3A56);
}

static void DecodeFields(Fields& fr, int last) { // 0x9296
    Decode(last);
    fr[-2] = uint8_t(Pull(2));
    fr[-6] = fr[-5] = fr[-4] = fr[-3] = 0;
    fr[-5] = uint8_t(Pull(4) << 4);
    fr[-5] |= uint8_t(Pull(4));
    fr[-4] = uint8_t(Pull(4) << 4);
    fr[-7] = uint8_t(Pull(3));
    fr[-8] = uint8_t(Pull(1));
    fr[-9] = uint8_t(Pull(3));
    fr[-0xA] = md::rd8(0x949D + Pull(3));
    fr[-0xB] = uint8_t(Pull(3));
    fr[-0xC] = uint8_t(Pull(2));
    fr[-0xD] = uint8_t(Pull(2));
    fr[-0xE] = uint8_t(Pull(2));
    fr[-0xF] = uint8_t(Pull(2));
    fr[-0x10] = uint8_t(Pull(3));
    fr[-0x11] = uint8_t(Pull(3));
    fr[-0x12] = uint8_t(Pull(3));
}

static void ApplyCar(Fields& fr, int p) {
    uint8_t car = G8(0x38FE + p);
    G8(0x50F8 + p) = md::rd8(0x1C80 + md::rd8(0x54A0 + car));
    G8(0x50FC + p) = md::rd8(0x1C80 + md::rd8(0x54A5 + car));
    uint8_t c = md::rd8(0x1C86 + md::rd8(0x54AA + car));
    G8(0x5100 + p) = c;
    G8(0x514A + p + uint8_t(c << 2)) = fr[-0x10];
    G8(0x5132 + p + uint8_t(G8(0x50FC + p) << 2)) = fr[-0x11];
    G8(0x5132 + p + uint8_t(G8(0x50F8 + p) << 2)) = fr[-0x12];
}

static void LoadPassword1() { // 0x9100
    Fields fr;
    DecodeFields(fr, 0xB);
    G8(0x390F) = fr[-2];
    G32(0x50DA) = uint32_t(fr[-6]) << 24 | fr[-5] << 16 | fr[-4] << 8 | fr[-3];
    G8(0x38FA) = fr[-7];
    G8(0x38F8) = md::rd8(0x1C88 + fr[-7]);
    G8(0x395F) = fr[-8];
    G8(0x395E) = fr[-9];
    G8(0x3900) = fr[-0xA];
    G8(0x38FE) = fr[-0xB];
    G8(0x50D2) = fr[-0xC];
    G8(0x50D6) = fr[-0xD];
    G8(0x50CE) = fr[-0xE];
    G8(0x50CA) = fr[-0xF];
    ApplyCar(fr, 0);
}

static void LoadPassword2() { // 0x91C0
    Fields fr;
    DecodeFields(fr, 0x17);
    if (int8_t(fr[-2]) < int8_t(G8(0x390F))) G8(0x390F) = fr[-2];
    G32(0x50DE) = uint32_t(fr[-6]) << 24 | fr[-5] << 16 | fr[-4] << 8 | fr[-3];
    G8(0x38FB) = fr[-7];
    G8(0x38F9) = md::rd8(0x1C88 + fr[-7]);
    G8(0x395F) |= fr[-8];
    if (int8_t(fr[-9]) < int8_t(G8(0x395E))) G8(0x395E) = fr[-9];
    G8(0x3901) = fr[-0xA];
    G8(0x38FF) = fr[-0xB];
    G8(0x50D3) = fr[-0xC];
    G8(0x50D7) = fr[-0xD];
    G8(0x50CF) = fr[-0xE];
    G8(0x50CB) = fr[-0xF];
    ApplyCar(fr, 1);
}

// --- the entry screen --------------------------------------------------------

static void ShowRow(int at, int row) { // 0x8C78
    PrintString(0x88, 8, 9);
    for (int i = 0; i < 12; i++) PutChar(G8(0x7754 + at + i), md::rd8(0x8CCC + i), row);
}

static void Show1() { ShowRow(0, 4); }    // 0x8CE8
static void Show2() { ShowRow(0xC, 7); }  // 0x8CF2

static void ShowBoth() { // 0x8CD8
    Show1();
    if (G16(0x398E)) Show2();
}

static void Cursors() { // 0x8D00
    G16(0x42F8) = uint16_t(md::rd8(0x948B + G8(0x3988)) + 0x80);
    G16(0x4300) = uint16_t(md::rd8(0x943B + G8(0x3989)) + 0x80);
    G16(0x42FA) = uint16_t(md::rd8(0x9463 + G8(0x3989)) + 0x80);
    G16(0x4308) = uint16_t(md::rd8(0x948B + G8(0x398A)) + 0x80);
    G16(0x4310) = uint16_t(md::rd8(0x943B + G8(0x398B)) + 0x80);
    G16(0x430A) = uint16_t(md::rd8(0x9463 + G8(0x398B)) + 0x80);
    if (G16(0x398E) && !G16(0x3996)) {
        if (G16(0x3992)) G8(0x42ED) = 0xA;
        return;
    }
    G8(0x42FD) = 0;
    if (G16(0x3992)) G8(0x42ED) = 0;
}

static void PasswordInit() { // 0x8DAC
    G16(0x3992) = 0;
    G8(0x3988) = 0;
    G8(0x3989) = 0;
    G8(0x398A) = 0;
    G8(0x398B) = 0;
    if (G8(0x4ECE) == 2) {
        G16(0x398E) = 1;
        G16(0x3996) = 0;
    } else {
        G16(0x398E) = 0;
        G16(0x3996) = 1;
    }
}

static void PutPasswordChar() { // 0x8C16
    uint8_t c = md::rd8(0x93D8 + G8(0x3986));
    int i = G8(0x3984);
    if (!G8(0x3937)) {
        G8(0x7754 + i) = c;
        Show1();
    } else {
        G8(0x7760 + i) = c;
        Show2();
    }
}

static void ClearPassword() { // 0x8C4C
    if (!G8(0x3937)) {
        MakePassword(0);
        Show1();
    } else {
        MakePassword(1);
        Show2();
    }
}

static uint8_t NextPos(uint8_t d) { return d == 0xB ? d : uint8_t(d + 1); } // 0x8C66
static uint8_t PrevPos(uint8_t d) { return d ? uint8_t(d - 1) : d; }       // 0x8C70

// One player's editing: pos (0-11) in the password, grid (0-0x27) on the
// character grid; done set when a valid password is confirmed.
static void Edit(U8 pos, U8 grid, U16 done) { // 0x8A76
    G8(0x3984) = pos;
    G8(0x3986) = grid;
    G8(0x398C) = 0;
    if (G8(0x3954)) {
        int8_t g = int8_t(G8(0x3986) + 8);
        if (g >= 0x28) g = int8_t(g - 0x28);
        G8(0x3986) = uint8_t(g);
        if (g >= 0x22 && g < 0x26) G8(0x3986) = uint8_t(g - 0x20);
    }
    if (G8(0x3953)) {
        int8_t g = int8_t(G8(0x3986) - 8);
        if (g < 0) g = int8_t(g + 0x28);
        G8(0x3986) = uint8_t(g);
        if (g >= 0x22 && g < 0x26) G8(0x3986) = uint8_t(g - 8);
    }
    if (G8(0x3952)) {
        uint8_t g = uint8_t((G8(0x3986) & 0xF8) | ((G8(0x3986) + 1) & 7));
        G8(0x3986) = g == 0x22 ? 0x26 : g;
    }
    if (G8(0x3951)) {
        uint8_t g = uint8_t((G8(0x3986) & 0xF8) | ((G8(0x3986) - 1) & 7));
        G8(0x3986) = g == 0x25 ? 0x21 : g;
    }
    bool right = G8(0x395A), left = G8(0x3959);
    if (G8(0x394E)) {
        switch (G8(0x3986)) {
        case 0x20: left = true; right = false; break;
        case 0x21: right = true; break;
        case 0x26:
            PlaySfx2();
            ClearPassword();
            G8(0x3984) = 0;
            break;
        case 0x27: {
            bool ok = Decode(G8(0x3937) ? 0x17 : 0xB); // 0x8DE0
            if (ok) {
                PlaySfx2();
                G8(0x398C) = uint8_t(G8(0x398C) + 1);
            } else {
                PrintString(0x86, 8, 9);
                PlaySfx3();
            }
            break;
        }
        default:
            PlaySfx2();
            PutPasswordChar();
            G8(0x3984) = NextPos(G8(0x3984));
            break;
        }
    }
    if (right) {
        if (G8(0x3984) == 0xB) PlaySfx3();
        else G8(0x3984) = NextPos(G8(0x3984));
    }
    if (left) {
        if (G8(0x3984) == 0) PlaySfx3();
        else G8(0x3984) = PrevPos(G8(0x3984));
    }
    pos = G8(0x3984);
    grid = G8(0x3986);
    done = G8(0x398C);
}

// Port: a typed key as the pad would do it for player p: a character
// picks its grid cell and presses A there; Enter presses A on END.
static void TypedKey(int p) {
    char c = host::typed();
    if (!c) return;
    U8 grid = G8(p ? 0x398B : 0x3989);
    if (c == '<') G8(0x3959) = 1;
    else if (c == '>') G8(0x395A) = 1;
    else if (c == '\r') grid = 0x27;
    else
        for (int i = 0; i < 0x20; i++)
            if (md::rd8(0x93D8 + i) == uint8_t(c)) grid = uint8_t(i);
    if (c != '<' && c != '>') G8(0x394E) = 1;
}

static void PasswordInput() { // 0x8A28
    // Port: the keyboard types for player 1, then for player 2.
    int typist = G16(0x3992) ? 1 : 0;
    if (G8(0x3937) == typist) TypedKey(typist);
    if (!G8(0x3937)) {
        if (!G16(0x3992)) Edit(G8(0x3988), G8(0x3989), G16(0x3992));
    } else if (G16(0x398E) && !G16(0x3996)) {
        Edit(G8(0x398A), G8(0x398B), G16(0x3996));
    }
}

void PasswordVBlank() { // 0x93C6
    G8(0x3937) ^= 1;
    ReadMenuKeys();
    FlushSpriteDma();
    TextFlush();
}

void PasswordScreen() { // 0x88DC
    try {
        ResetScreenState();
        G16(0x38FE) = 0x302;
        G16(0x3900) = 0x400;
        G32(0x50DA) = 0x2000;
        G32(0x50DE) = 0x2000;
        CancelSpriteDma();
        PasswordInit();
        LoadPicture(0x35, 3, 4);
        RunLoadList(8);
        LoadSpriteSet(8);
        PrintString(0x6B, 9, 2);
        PrintString(0, 4, 4);
        PutChar(0x31, 0xB, 4);
        if (G16(0x398E)) {
            PrintString(0, 4, 7);
            PutChar(0x32, 0xB, 7);
        }
        PrintString(0x6A, 8, 0xE);
        G16(0x50F2) = 5;
        G16(0x50C6) = 0x103;
        DrawCarAt(0x200, 3, 0);
        DrawCarAt(0x680, 0x8A, 1);
        Cursors();
        RequestSpriteDma();
        FlushSpriteDma();
        MakePasswords();
        ShowBoth();
        TextFlushAll();
        vbl_mode = 8;
        FadeIn();
        ClearMenuKeys();
        host::text_input(true);
        do {
            Cursors();
            RequestSpriteDma();
            while (G8(0x3915)) host::frame();
            if (host::escape()) { // port: back to the title menu
                host::text_input(false);
                PlaySfx2();
                vbl_mode = 0;
                FadeOut();
                throw BackToTitle{};
            }
            PasswordInput();
            for (int off : {0x394E, 0x3952, 0x3951, 0x3953, 0x3954, 0x395A, 0x3959}) G8(off) = 0;
        } while (!G16(0x3992) || !G16(0x3996));
        host::text_input(false);
        LoadPassword1();
        if (G16(0x398E)) LoadPassword2();
        vbl_mode = 0;
        FadeOut();
    } catch (SecretEnding&) {
        host::text_input(false);
        rl_ach_event("secret_password"); // port: RecompLauncher's achievement
        DivisionEnd(); // 0x13286 (jumped to)
    }
}

} // namespace game
