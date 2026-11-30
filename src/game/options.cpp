// The options screen: music, sound, Larry (the announcer), the password.
#include "game.hpp"

#include "../host.hpp"

namespace game {

static void OptionsValues() { // 0x7824
    PrintString(uint16_t((G8(0x390D) ^ 1) + 0x6D), 0x12, 6);
    PrintString(uint16_t((G8(0x390C) ^ 1) + 0x6D), 0x12, 8);
    PrintString(uint16_t((G8(0x390E) ^ 1) + 0x6D), 0x12, 0xA);
}

static void PasswordRow(uint32_t chars, char digit, int row) {
    PrintString(0, 4, row);
    PutChar(uint16_t(digit), 0xB, row);
    for (int i = 0; i < 12; i++) PutChar(md::rd8(chars + i), md::rd8(0x7948 + i), row);
}

static void OptionsPassword() { // 0x7872
    if (G8(0x39D1)) return;
    int d = G8(0x390F);
    PrintString(uint16_t(d + 0x6F), 8, 0x13);
    PrintString(0x72, md::rd8(0x79AE + d), 0x13);
    PasswordRow(GA(0x7754), '1', 0x15);
    if (TwoPlayers()) PasswordRow(GA(0x7760), '2', 0x17);
}

// Port: item 3 SAVES, EXIT (4) a row lower.
static void OptionsCursor() { G16(0x42B2) = uint16_t(0xB0 + G8(0x531F) * 0x10); } // 0x7974 (table 0x7986)

static void OptionsInput() { // 0x7954
    MenuDown(5);
    MenuUp(4);
    int b = CursorBlink();
    if (b == 1) OptionsCursor();
    else if (b == 2) G16(0x42B2) = 1;
}

void OptionsVBlank() { // 0x7996
    CheckSequence(0x79B2);
    TextFlushAll();
    FlushSpriteDma();
    ReadMenuKeys();
    OptionsInput();
}

// The screen's picture, the cursor and the four cars (also the saves screen's).
void OptionsPicture() {
    LoadPicture(0x11, 3, 4);
    RunLoadList(9);
    LoadSpriteSet(9);
    G16(0x50F2) = 0x400;
    G16(0x50F4) = 0x305;
    G16(0x50C6) = 0x100;
    G16(0x50C8) = 0x504;
    DrawCarAt(0x200, 3, 0);
    DrawCarAt(0x680, 0x30, 1);
    DrawCarAt(0xB00, 0x8A, 2);
    DrawCarAt(0xF80, 0xB7, 3);
}

static void Options(int sel);

void Options() { Options(4); }

// Port: sel the item the cursor starts on.
static void Options(int sel) { // 0x7654
    CancelSpriteDma();
    ResetScreenState();
    G8(0x531F) = uint8_t(sel);
    G16(0x39EC) = 0x1E;
    G16(0x39F0) = 0xFFFF;
    OptionsPicture();
    PrintString(0x6C, 0xC, 3);
    PrintText("SAVES", 0xC, 0xC); // port
    PrintText("EXIT", 0xC, 0xE);
    OptionsValues();
    OptionsPassword();
    TextFlushAll();
    G8(0x397A) = 0;
    OptionsCursor();
    RequestSpriteDma();
    FlushSpriteDma();
    vbl_mode = 0x16;
    FadeIn();
    ClearMenuKeys();
    for (;;) {
        if (G16(0x3A20)) {
            PlaySfx(2);
            G8(0x4E2E) = 0;
            G16(0x3A20) = 0;
        }
        MenuMoveSound();
        RequestSpriteDma();
        while (G8(0x3915)) host::frame();
        if (SoundBusy()) continue;
        if (G8(0x3951)) {
            G8(0x3951) = 0;
            if (G8(0x531F) == 2) {
                int16_t n = int16_t(G8(0x397A) - 1);
                if (n < 1) n = 0x2A;
                G8(0x397A) = uint8_t(n);
                Speech(uint8_t(n));
                continue;
            }
        }
        if (G8(0x3952)) {
            G8(0x3952) = 0;
            if (G8(0x531F) == 2) {
                int16_t n = int16_t(G8(0x397A) + 1);
                if (n >= 0x2B) n = 1;
                G8(0x397A) = uint8_t(n);
                Speech(uint8_t(n));
                continue;
            }
        }
        if (host::escape()) G8(0x531F) = 4, G8(0x394E) = 1; // port: Esc = EXIT
        if (!G8(0x394E)) continue;
        G8(0x394E) = 0;
        G8(0x3952) = 0;
        PlaySfx2();
        switch (G8(0x531F)) {
        case 0:
            G8(0x390D) ^= 1;
            if (G8(0x390D)) StopMusic();
            break;
        case 1:
            G8(0x390C) ^= 1;
            break;
        case 2:
            if (!G8(0x390E)) {
                Speech(0x18);
                G8(0x390E) = 1;
            } else {
                G8(0x390E) = 0;
                Speech(0x28);
            }
            break;
        case 3: // port: the saves screen, then the options again
            vbl_mode = 0;
            FadeOut();
            SavesScreen(false);
            Options(3);
            return;
        default:
            vbl_mode = 0;
            FadeOut();
            return;
        }
        OptionsValues();
    }
}

} // namespace game
