// Start-up, the main loop, the logos, the screen sequence and its helpers.
#include "game.hpp"

#include "../display.hpp"
#include "../host.hpp"

#include <rl_achievements.h>

namespace game {

static void ClearRam() { // 0x17A4: all but the warm-start marker and the stack
    for (uint32_t a = 0xFF0000; a < GA(0x390A); a += 2) md::wr16(a, 0);
    for (uint32_t a = GA(0x3912); a < GA(0x3912) + ((0x8000 - 0x3D12) / 2) * 2; a += 2) md::wr16(a, 0);
}

static void InitHardware() { // 0xAD8: pads, PSG silent, VDP registers, VRAM cleared
    for (int i = 0; i < 24; i++) display::reg(uint16_t(0x8000 | i << 8 | md::rd8(0xB6A + i)));
    vdp_mode2 = 0x8124;
    InitDmaDescs();
    std::fill(display::vram, display::vram + 0x10000, 0);
}

static void InitPaletteDma() { // 0xCB2
    SetCramDmaDesc(GA(0x777C), 0, palette_out, 0x40);
    SetCramDmaDesc(GA(0x776C), 0, palette, 0x40);
}

static void InitVars() { // 0x1470
    fade_level = 0;
    G8(0x3A48) = 0;
    G16(0x427E) = 0;
    G16(0x42AE) = 0;
    vbl_count = 0;
    G16(0x4272) = 0;
    G16(0x4274) = 0;
    G16(0x425A) = 0;
    vbl_mode = 0;
    for (int i = 0; i < 7; i++) G16(0x4264 + i * 2) = 0;
    G16(0x38E2) = 0;
    G16(0x3A84) = 6;
    vdp_mode1 = 0x8004;
    pad_held1 = 0;
    pad_held2 = 0;
    G8(0x4E2E) = 1;
    vbl_mode = 0;
    G8(0x3A48) = 0;
    G8(0x3939) = 0;
    G16(0x3A22) = 0;
    G8(0x3904) = 0xFF;
    demo_mode = 0;
    if (G16(0x390A) != 0x1234 || G16(0x3910) != 0x5678) {
        // Power on (not a reset): sound and music on.
        G8(0x3939) = 1;
        G16(0x390A) = 0x1234;
        G8(0x390C) = 0;
        G8(0x390E) = 0;
        G16(0x3910) = 0x5678;
    }
    G8(0x3936) = 0;
    G8(0x39D1) = 0;
    ClearSprites();   // 0x10D8
    ClearVram();      // 0x7E2
}

// The title music cycles through six tunes, one per pass.
void NextTitleMusic() { // 0x17D4
    static const uint8_t tunes[6] = {1, 4, 2, 3, 5, 6};
    uint8_t i = uint8_t(G8(0x6932) + 1);
    if (i == 6) i = 0;
    G8(0x6932) = i;
    PlayMusic(tunes[i]);
}

void Reset() { // 0x210 -> 0x6C2 -> 0x1648
    host::set_vblank_handler(VBlank);
    ending_skippable = false; // port: the easiest level's ending resets itself
    SoundInit();      // 0x12980
    ClearRam();
    InitHardware();
    InitPaletteDma();
    InitVars();
    NextTitleMusic();
    vbl_enabled = 0;
    md::int_mask = 0;
    vbl_enabled = 1;  // 0x135C
    attract = 1;
    // Port: a loaded game goes on at the hub; the game is saved at each
    // race's end.
    bool loaded = false;
    for (;;) {
        try {
            // Port: Esc on the password screen or the driver selection, and
            // leaving the saves screen, go back to the title menu.
            while (!loaded) {
                try {
                    for (;;) {
                        ScreenSeq(0);
                        if (!attract) break;
                        SeedRandom(vbl_count);
                        AttractDemo();
                    }
                    SeedRandom(vbl_count);
                    ScreenSeq(1);
                    break;
                } catch (BackToTitle&) {
                }
            }
            for (;;) {
                ScreenSeq(2);
                NextRace();
                SaveGame(0);
            }
        } catch (GameLoaded&) {
            loaded = true;
        }
    }
}

// The VBlank interrupt (0x154E).
void VBlank() {
    vbl_count++;
    if (!vbl_enabled) return;
    VBlankMode(vbl_mode);
    ReadPads();
    EndingSkip();
}

// After a race: the next track of the division, or the season end.
void NextRace() { // 0x16B8
    static const uint8_t first[12] = {0x00, 0x08, 0x10, 0x1A, 0x24, 0x30, 0x3C, 0x4A, 0x58, 0x66, 0x74, 0x82};
    NextTitleMusic();
    uint8_t track;
    if (G8(0x39D1)) {
        uint8_t i = uint8_t(G8(0x39D3) + 1);
        if (i >= 0x48) i = 0;
        G8(0x39D3) = i;
        track = md::rd8(0x189A + i);
    } else {
        int k = (G8(0x395E) * 2 + G8(0x395F)) ^ 1;
        track = md::rd8(0x180A + first[k] + G8(0x3960));
    }
    G8(0x5326) = track;
    LoadTrack(track);
    RunRace();        // 0xB088
    G8(0x3937) = 0;
    // The original stopped the music here (0x129CE): the port keeps it
    // playing until the hub.
    RaceResults();    // 0x94A4
    uint8_t race = uint8_t(G8(0x3960) + 1);
    if (race != md::rd8(0x17F8 + G8(0x395E))) {
        G8(0x3960) = race;
        return;
    }
    DivisionEnd();    // 0x13286
}

// The attract mode demo race: the next division and track each time.
void AttractDemo() { // 0x1746
    NextTitleMusic();
    G8(0x4ECE) = 0;
    attract ^= 2;
    uint8_t div = uint8_t((G8(0x39D4) + 1) & 3);
    G8(0x39D4) = div;
    G8(0x395E) = div;
    uint8_t t = uint8_t((G8(0x39D3) + 1) & 0x1F);
    if (t == 0) t = 1;
    G8(0x39D3) = t;
    G8(0x5326) = t;
    LoadTrack(t);
    RunRace();
    StopMusic();
}

// --- screen layouts --------------------------------------------------------

// The layout of the menu screens: plane A 0xC000, plane B and window
// 0xE000, sprites 0xF000, 32 x 32 cells.
void TextScreenLayout() { // 0x1D6A
    G16(0x393A) = 0xE000;
    G16(0x4CB4) = 0;
    G16(0x393C) = 0xC000;
    G16(0x4CBC) = 0xC000;
    G16(0x4CC0) = 0xE000;
    G16(0x4CBE) = 0xE000;
    G16(0x4CB8) = 0x400;
    G16(0x4CC2) = 0xF000;
    G16(0x4CBA) = 0x8000;
    SetupVdp();
    SetSpriteDma();   // 0xC82
    LoadFont();       // 0x210C
}

void LoadFont() { // 0x210C
    ResLoad(2, palette);
    ResToVram(0, 0xF280);
}

// A full-screen picture: map to plane B, tiles, palette.
void LoadPicture(uint16_t map, uint16_t tiles, uint16_t pal) { // 0x1DB0
    ResToVram(map, G16(0x4CC0));
    ResToVram(tiles, G16(0x4CB8));
    ResLoad(pal, palette);
}

bool TwoPlayers() { return G8(0x4ECE) == 2; } // 0x1DD0

void ResetScreenState() { // 0x1DE0
    G8(0x395C) = 0;
    G8(0x395D) = 0;
    G8(0x531D) = 0;
    G8(0x531F) = 0;
    G8(0x39D2) = 0;
    G8(0x398B) = 0;
    G8(0x398C) = 0;
    G16(0x4220) = 0;
    G16(0x4222) = 0;
    G16(0x3A1E) = 0;
    G16(0x3A20) = 0;
    ClearCycles();    // 0x204E
    ClearMenuKeys();  // 0x1F06
    ClearScroll();    // 0x12D0
    ClearSprites();   // 0x10D8
    ClearPlaneA();    // 0x1422
}

// A table of sprites at 0x21EA (count - 1 in the first word, then 8-byte
// entries) copied to the sprite list.
void LoadSpriteSet(int n) { // 0x1E22
    uint32_t a = md::rd32(0x21EA + n * 4);
    int longs = md::rd16(a) * 2;
    a += 2;
    for (int i = 0; i <= longs; i++) md::wr32(GA(0x42B2) + i * 4, md::rd32(a + i * 4));
}

// A load list at 0x21BE: 1 = resource to a4+off, 2 = resource to tile VRAM
// 0x4CBA + addr, else the end.
void RunLoadList(int n) { // 0x1E3C
    uint32_t a = md::rd32(0x21BE + n * 4);
    for (;;) {
        uint16_t op = md::rd16(a);
        a += 2;
        if (op == 1) {
            int16_t off = int16_t(md::rd16(a));
            uint16_t id = md::rd16(a + 2);
            a += 4;
            ResLoad(id, GA(off));
        } else if (op == 2) {
            uint16_t vram = uint16_t(md::rd16(a) + G16(0x4CBA));
            uint16_t id = md::rd16(a + 2);
            a += 4;
            ResToVram(id, vram);
        } else {
            return;
        }
    }
}

// --- menu keys ---------------------------------------------------------------

// The fresh presses of the player at the menu as flags: 0x394F Start,
// 0x3958 A, 0x3956 C, 0x3955 B (each also sets 0x394E = confirm),
// 0x3952 Right, 0x3951 Left, 0x3954 Down, 0x3953 Up.
void ReadMenuKeys() { // 0x1E90
    uint16_t k;
    if (G8(0x3937) || G8(0x3936)) {
        k = pad_new2;
        pad_new2 = 0;
    } else {
        k = pad_new1;
        pad_new1 = 0;
    }
    if (k & 0x8000) G8(0x394F) = 1, G8(0x394E) = 1;
    if (k & 0x4000) G8(0x3958) = 1, G8(0x394E) = 1;
    if (k & 0x2000) G8(0x3956) = 1, G8(0x394E) = 1;
    if (k & 0x1000) G8(0x3955) = 1, G8(0x394E) = 1;
    if (k & 0x0800) G8(0x3952) = 1;
    if (k & 0x0400) G8(0x3951) = 1;
    if (k & 0x0200) G8(0x3954) = 1;
    if (k & 0x0100) G8(0x3953) = 1;
}

void ClearMenuKeys() { // 0x1F06
    G16(0x429C) = pad_held1;
    G16(0x429E) = pad_held2;
    pad_new1 = 0;
    pad_new2 = 0;
    for (int off : {0x3953, 0x3954, 0x3952, 0x3951, 0x3950, 0x394F, 0x3955, 0x3956, 0x3958, 0x3957, 0x395B, 0x3959,
                    0x395A, 0x394E})
        G8(off) = 0;
    host::escape(); // port: Esc pressed before the screen does not count
}

void MenuMoveSound() { // 0x1F56
    if (!G8(0x395B)) return;
    PlaySfx1();       // 0x12996
    G8(0x395B) = 0;
}

static void MenuNext(int count) { // 0x1F68
    G8(0x531F) = uint8_t(G8(0x531F) + 1);
    if (G8(0x531F) == uint8_t(count)) G8(0x531F) = 0;
    G8(0x3952) = 0;
    G8(0x3954) = 0;
    G8(0x395B) = uint8_t(G8(0x395B) + 1);
    G8(0x531D) = 0;
}

static void MenuPrev(int count) { // 0x1F8A
    int8_t i = int8_t(G8(0x531F) - 1);
    if (i < 0) i = int8_t(count);
    G8(0x531F) = uint8_t(i);
    G8(0x3951) = 0;
    G8(0x3953) = 0;
    G8(0x395B) = uint8_t(G8(0x395B) + 1);
    G8(0x531D) = 0;
}

void MenuRight(int count) { if (G8(0x3952)) MenuNext(count); } // 0x1FAA
void MenuDown(int count) { if (G8(0x3954)) MenuNext(count); }  // 0x1FB6
void MenuLeft(int last) { if (G8(0x3951)) MenuPrev(last); }    // 0x1FC2
void MenuUp(int last) { if (G8(0x3953)) MenuPrev(last); }      // 0x1FCE

// The cursor blink: 1 on its first frame, 2 on frame 20, else 0; 30 frames.
int CursorBlink() { // 0x1FDA
    uint8_t t = G8(0x531D);
    if (t == 0) {
        G8(0x531D) = 1;
        return 1;
    }
    if (t == 0x14) {
        G8(0x531D) = 0x15;
        return 2;
    }
    t++;
    if (t == 0x1E) t = 0;
    G8(0x531D) = t;
    return 0;
}

// --- colour cycles -----------------------------------------------------------
// Up to 16 cycles (0x39A0: cycle number or 0xFF, 0x39B0: position,
// 0x39C0: delay left); definitions at 0x2124.

void StartCycle(uint8_t n) { // 0x200C
    int i = 15;
    while (i >= 0 && int8_t(G8(0x39A0 + i)) >= 0) i--;
    // dbra ends with i = -1: the store then goes one byte below the table.
    G8(0x39A0 + i) = n;
    G8(0x39B0 + i) = 0;
    G8(0x39C0 + i) = 0;
}

void StopCycle(uint16_t n) { // 0x2034 (compares words: as the original)
    int i = 15;
    while (i >= 0 && G16(0x39A0 + i) != n) i--;
    G8(0x39A0 + i) = 0xFF;
}

void ClearCycles() { // 0x204E
    for (int i = 0; i < 16; i++) G8(0x39A0 + i) = 0xFF;
}

static void RunCycle(int n, int i) { // 0x2064
    if (int8_t(fade_level) < 10) return;
    if (G8(0x39C0 + i)) {
        G8(0x39C0 + i) = uint8_t(G8(0x39C0 + i) - 1);
        return;
    }
    uint32_t a = md::rd32(0x2124 + n * 4);
    uint8_t first = md::rd8(a), end = md::rd8(a + 1);
    G8(0x39C0 + i) = md::rd8(a + 2);
    int8_t step = int8_t(md::rd8(a + 3));
    uint8_t len = md::rd8(a + 4);
    a += 6;
    uint8_t pos = G8(0x39B0 + i);
    int8_t next = int8_t(pos + step);
    if (next < 0) next = int8_t(len - 1);
    else if (next >= int8_t(len)) next = 0;
    G8(0x39B0 + i) = uint8_t(next);
    for (uint8_t c = first; c != end; c++) {
        display::cram_w16(c & 63, md::rd16(a + uint8_t(pos * 2)));
        if (int8_t(++pos) >= int8_t(len)) pos = 0;
    }
}

void RunCycles() { // 0x20F2
    for (int i = 15; i >= 0; i--) {
        int8_t n = int8_t(G8(0x39A0 + i));
        if (n >= 0) RunCycle(n, i);
    }
}

// --- the cheat code and the hub blink ---------------------------------------

// A key sequence (words, 0xFFFF ends it) typed on the pad sets 0x3A20.
void CheckSequence(uint32_t seq) { // 0x1C90
    if (G16(0x3A20)) return;
    uint16_t held = G8(0x3937) ? pad_held2 : pad_held1;
    G16(0x3A2A) = held;
    if (!held) return;
    int16_t i = int16_t(G16(0x3A1E));
    if (md::rd16(seq + i) == held) {
        i += 2;
        G16(0x3A1E) = uint16_t(i);
        if (md::rd16(seq + i) == 0xFFFF) {
            G16(0x3A20) = 1;
            rl_ach_casual("cheats"); // port: RecompLauncher's achievements
        }
        return;
    }
    i -= 2;
    if (i >= 0 && md::rd16(seq + i) == held) return;
    G16(0x3A1E) = 0;
}

void RequestSpriteDma() { G8(0x3915) = 1; } // 0x1CF0
void CancelSpriteDma() { G8(0x3915) = 0; }  // 0x1CEA

void FlushSpriteDma() { // 0x1CF8
    if (!G8(0x3915)) return;
    G8(0x3915) = 0;
    RunDma(GA(0x778C));
}

// A blink sequence after the race (0x398B states): returns -1 while
// waiting, else the phase (1 show, 0 hide).
int BlinkStep() { // 0x1D0C
    uint8_t s = G8(0x398B);
    if (!s) return -1;
    uint8_t t = G8(0x398C);
    if (t) {
        G8(0x398C) = uint8_t(t - 1);
        return -1;
    }
    if (s & 1) {
        G8(0x398C) = 0x1E;
        G8(0x398B) = uint8_t(s + 1);
        return 1;
    }
    if (s == 6) {
        G8(0x398B) = 0;
        return 0;
    }
    G8(0x398C) = 0x14;
    G8(0x398B) = uint8_t(s + 1);
    return 0;
}

// --- the screen sequence ---------------------------------------------------

static void ShowLogo(uint16_t map, uint16_t tiles, uint16_t pal) { // 0x1A46
    if (!attract) return;
    LoadPicture(map, tiles, pal);
    vbl_mode = 0x14;
    FadeIn();
    WaitLogo();
    FadeOut();
    vbl_mode = 0;
}

// Three seconds, or until a button: then the demo is off.
void WaitLogo() { // 0x1A6A
    uint16_t end = uint16_t(vbl_count + 0xB4);
    while (end != vbl_count) {
        if (pad_held1 | pad_held2) {
            PlaySfx2();       // 0x1298A
            if (!G8(0x3939)) attract = 0;
            return;
        }
        host::frame();
    }
}

static void NewGameDefaults() { // 0x1A9C
    G8(0x395E) = 0;
    G8(0x395F) = 1;
    G8(0x3960) = 0;
    G8(0x4ECF) = 0;
    G16(0x38FA) = 1;
    G16(0x38FE) = 0x808;
    G16(0x3900) = 0x400;
    G16(0x50F8) = 0x101;
    G16(0x50FC) = 0x202;
    G16(0x5100) = 0x101;
    G16(0x50CA) = 0;
    G16(0x50CE) = 0;
    G16(0x50D2) = 0;
    G16(0x50D6) = 0;
    for (int off : {0x5132, 0x5136, 0x513A, 0x513E, 0x5142, 0x5146, 0x514A, 0x514E}) G16(off) = 0x101;
    G16(0x3962) = 0;
    G16(0x3966) = 0;
    G16(0x3968) = 0;
    G32(0x50DA) = 0x20000;
    G32(0x50DE) = 0x20000;
    dominated = 0; // port: RecompLauncher's Highway Star
}

// The SEGA logo with its shine, then the Interplay and Blizzard logos.
static void Logos() { // 0x1900
    G16(0x4CB4) = 1;
    SetupVdp();
    ClearPlaneA();
    display::reg(0x8C81);
    LoadPicture(0x13, 0x14, 0x15);
    FadeIn();
    SegaShine();      // 0xA22
    FadeOut();
    for (int i = 0; i < 2; i++) host::frame();
    G16(0x4CB4) = 0;
    SetupVdp();
    display::reg(0x8C00);
    for (int i = 0; i < 2; i++) host::frame();
    ShowLogo(0x19, 0x1A, 0x1B);
    ShowLogo(0x16, 0x17, 0x18);
}

// The player's stats (0x396E..) into his slot.
void StorePlayer(int p) { // 0x1B28
    if (G8(0x39D1)) return;
    int o = p;
    G8(0x5146 + o) = G8(0x396E);
    G8(0x5142 + o) = G8(0x396F);
    G8(0x513E + o) = G8(0x3970);
    G8(0x5136 + o) = G8(0x3971);
    G8(0x513A + o) = G8(0x3972);
    G8(0x5132 + o) = G8(0x3973);
    G8(0x514E + o) = G8(0x3974);
    G8(0x514A + o) = G8(0x3975);
    G8(0x50F8 + o) = md::rd8(0x1C80 + G8(0x3976));
    G8(0x50FC + o) = md::rd8(0x1C80 + G8(0x3977));
    G8(0x5100 + o) = md::rd8(0x1C86 + G8(0x3978));
    StoreMoney(p);      // 0x737A
}

void FetchPlayer(int p) { // 0x1BE8
    int o = p;
    G8(0x396E) = G8(0x5146 + o);
    G8(0x396F) = G8(0x5142 + o);
    G8(0x3970) = G8(0x513E + o);
    G8(0x3971) = G8(0x5136 + o);
    G8(0x3972) = G8(0x513A + o);
    G8(0x3973) = G8(0x5132 + o);
    G8(0x3974) = G8(0x514E + o);
    G8(0x3975) = G8(0x514A + o);
    G8(0x3976) = md::rd8(0x1C78 + G8(0x50F8 + o));
    G8(0x3977) = md::rd8(0x1C78 + G8(0x50FC + o));
    G8(0x3978) = md::rd8(0x1C7E + G8(0x5100 + o));
}

static void FetchCar(int p) { // 0x1C48
    G8(0x396A) = G8(0x38FA + p);
    uint8_t c = G8(0x38FE + p);
    G8(0x50C6) = c;
    G8(0x50C9) = c;
    c = G8(0x3900 + p);
    G8(0x50F2) = c;
    G8(0x50F5) = c;
}

void SelectPlayer(int p) { // 0x1B94
    G8(0x3937) = uint8_t(p);
    G8(0x531E) = 0;
    G8(0x5320) = 0;
    G8(0x5321) = 0;
    G8(0x3964) = G8(0x3962 + p);
    int div = G8(0x395E);
    G8(0x3965) = G8(0x4ECE) == 2 ? md::rd8(0x1C72 + div) : md::rd8(0x1C6C + div);
    FetchPlayer(p);
    FetchCar(p);
    LoadMoney(p);      // 0x736C
}

void ScreenSeq(int mode) { // 0x18E8
    TextScreenLayout();
    ResetScreenState();
    if (mode == 0) {
        if (attract) Logos();
        NewGameDefaults();
        TitleScreen();    // 0x8448
        return;
    }
    if (mode == 1) {
        if ((G8(0x39D0) | G8(0x39D1)) == 0) {
            PasswordScreen();
            return;
        }
        G8(0x39D3) = 0x7F;
        G8(0x3937) = 0;
        PickDriver();
        G8(0x38FA) = G8(0x396A);
        G8(0x38F8) = md::rd8(0x1C88 + G8(0x396A));
        if (TwoPlayers()) {
            G8(0x3937) = uint8_t(G8(0x3937) + 1);
            PickDriver();
            G8(0x38FB) = G8(0x396A);
            G8(0x38F9) = md::rd8(0x1C88 + G8(0x396A));
        }
        G8(0x3937) = 0;
        LoadMoney(0);
        CarShop(1);
        if (TwoPlayers()) {
            G8(0x3937) = uint8_t(G8(0x3937) + 1);
            LoadMoney(1);
            CarShop(1);
        }
        MakePasswords();
        return;
    }
    SelectPlayer(0);
    Hub();
    StorePlayer(0);
    if (TwoPlayers()) {
        SelectPlayer(1);
        Hub();
        StorePlayer(1);
    }
    G16(0x50C6) = G16(0x38FE);
    G16(0x50F2) = G16(0x3900);
}

} // namespace game
