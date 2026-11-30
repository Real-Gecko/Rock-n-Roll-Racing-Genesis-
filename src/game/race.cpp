// The race: set-up, the main loop (one game frame per three VBlanks, each
// VBlank handler doing a part of the display update), the pause menu.
#include "game.hpp"

#include "../display.hpp"
#include "../host.hpp"

namespace game {

// The original leaves the race from deep inside it (0xB586: unlk a6, rts
// from RunRace's frame); here a throw caught in RunRace.
struct RaceExit {};

// Waits for the VBlank handler of the phase: it sets vbl_mode to 2.
void WaitRacePhase() { // 0xB57A
    while (vbl_mode != 2) host::frame();
}

[[noreturn]] void EndRace() { throw RaceExit{}; } // 0xD7F2 -> 0xB586

static void RaceDone() { // 0xB586
    G16(0x3946) = 3;
    while (SfxBusyTick()) host::frame(); // 0x12A9A
    FadeOut();
    vbl_mode = 0;
    display::reg(0x8C00);
}

// The four cars' fire cooldowns; a car whose fire button is held fires.
static void FireWeapons() { // 0xB292
    for (int i = 3; i >= 0; i--)
        if (G8(0x51C0 + i)) G8(0x51C0 + i) = uint8_t(G8(0x51C0 + i) - 1);
    for (int car = 0; car < 4; car++) {
        if (!G8(0x51B0 + car)) continue;
        uint8_t st = G8(0x519E + car);
        if (!st || int8_t(st) >= 4) continue;
        if (G8(0x51C0 + car) || G8(0x4F56 + car)) continue;
        G8(0x4EA1) = uint8_t(car);
        if (int16_t(G16(0x65A8)) >= 0x11) return;
        int slot;
        FreeObjectSlot(slot);
        G16(0x6926) = uint16_t(slot);
        G16(0x6928) = uint16_t(slot * 2);
        CarAim(2, car);   // 0x56CC
        FireShot(car);    // 0xB320
        car = G8(0x4EA1);
    }
}

void FireShot(int car) { // 0xB320
    ShotSound(car);   // 0x13C64
    G8(0x51C0 + car) = 2;
    G8(0x3A58) = uint8_t((vbl_count & 7) - 3 + G8(0x4200 + car));
    G8(0x3A5A) = G8(0x4204 + car);
    PlaceObject(car);
}

// An object (shot) at car's position plus 0x3A54/0x3A56, moving by
// 0x3A58/0x3A5A, into slot 0x6926.
void PlaceObject(int car) { // 0xB352
    int d2 = car * 4;
    uint16_t h = uint16_t(G8(0x4D46 + car) + 1);
    int w2 = G16(0x6928);
    G32(0x663A + w2) = uint32_t(uint16_t(G16(0x4224 + d2) + G16(0x3A54))) << 16;
    G32(0x669A + w2) = uint32_t(uint16_t(G16(0x423C + d2) + G16(0x3A56))) << 16;
    int w = G16(0x6926);
    G16(0x65A8) = uint16_t(G16(0x65A8) + 1);
    G16(0x65AA + w) = 1;
    G32(0x65DA + w * 2) = 0xFFBE;
    G16(0x66FA + w) = h;
    int16_t vx = int16_t(int16_t(G16(0x3A58)) >> 3);
    G16(0x672A + w) = uint16_t((vx >> 1) + vx);
    G16(0x675A + w) = uint16_t(int16_t(G16(0x3A5A)) >> 4);
    G16(0x678A + w) = 3;
    G16(0x687A + w) = 0x6D0;
    G16(0x68AA + w) = 0x8000;
    G16(0x68DA + w) = 5;
}

// --- pause ---------------------------------------------------------------

static void PauseChoiceStep(int& d2) { // 0xB55A
    if (int8_t(d2) < 0x1E) G8(0x4EBD) = uint8_t(G8(0x531F) + 3);
    else G8(0x4EBD) = 2;
    if (--d2 < 0) d2 = 0x3B;
}

// The pause menu: continue / quit (flashing), picked with Left/Right.
static void PauseChoice() { // 0xB500
    ClearMenuKeys();
    G8(0x531F) = 0;
    int d2 = 0x3B;
    for (;;) {
        PauseChoiceStep(d2);
        if (G8(0x3951)) {
            G8(0x3951) = 0;
            d2 = 0xE;
            G8(0x531F) ^= 1;
            PlaySfx1();
        }
        if (G8(0x3952)) {
            G8(0x3952) = 0;
            d2 = 0xE;
            G8(0x531F) ^= 1;
            PlaySfx1();
        }
        host::frame();
        if (G8(0x394E)) break;
    }
    G8(0x394E) = 0;
}

static void CheckPause() { // 0xB40E
    if (demo_mode) return;
    if (attract) {
        if (!(pad_held1 | pad_held2)) return;
        WaitRacePhase();
        attract = 0;
        EndRace();
    }
    G8(0x3937) = 0;
    if (!(G8(0x51B0) && G8(0x394F))) {
        if (G8(0x4ECE) != 2 || !G8(0x51B1) || !G8(0x3950)) return;
        G8(0x3937) = 1;
    }
    WaitRacePhase();
    G8(0x394F) = 0;
    G8(0x3950) = 0;
    uint8_t saved = G8(0x4EBC);
    G8(0x4EBC) = 0;
    PlaySfx2();
    G8(0x4EBD) = 1;
    vbl_mode = 0x20;
    while (G8(0x4EBD) == 1) host::frame();
    PauseChoice();
    if (G8(0x531F)) {
        // Quit: the player is out of the race.
        int p = G8(0x3937);
        G8(0x51B0 + p) = 0;
        G8(0x4F98 + p) = 1;
        uint8_t place = G8(0x50E4);
        G8(0x51BC + p) = place == 1 ? 3 : 2;
        G8(0x50E2 + p) = place;
        G8(0x50E4) = uint8_t(place + 1);
    }
    G8(0x4EBD) = 5;
    PlaySfx2();
    G8(0x4EBC) = saved;
    ClearMenuKeys();
    WaitRacePhase();
}

static uint32_t PauseSprites() { return G8(0x3937) ? GA(0x47B2) : GA(0x42B2); }

static void PauseShow() { // 0xB5C2
    G8(0x4EBD) = 0;
    uint32_t a = PauseSprites();
    uint16_t y = G8(0x3937) ? 0xA0 : 0x30;
    SetMessageSprites(a, 0x270F, 0x80, y);
    SetMessageSprites(a, 0, 0x80, y);
}

static void PauseHide(int which) { // 0xB5F6
    uint32_t a = PauseSprites() + (which ? 0x10 : 0);
    md::wr16(a, 1);
    md::wr16(a + 8, 1);
}

static void PauseContinue() { // 0xB61A
    SetMessageSprites(PauseSprites() + 0x10, 1, 0x88, G8(0x3937) ? 0xB0 : 0x40);
}

static void PauseQuit() { // 0xB640
    SetMessageSprites(PauseSprites() + 0x18, 2, 0xA8, G8(0x3937) ? 0xB0 : 0x40);
}

// --- the VBlank handlers of the race ---------------------------------------

static void HInt();

// The top view: its planes, scroll and sprites; the line interrupt will
// switch to the bottom view.
static void ViewTop() { // 0xB6A2
    // The port's race view: the camera as the planes are scrolled.
    display::race.on = true;
    display::race.views = (vdp_mode1 & 0x10) ? 2 : 1; // the line interrupt on: split screen
    display::race.split = 0x6E + 1;
    display::race.view[0] = {int16_t(-G16(0x3AAC)), int16_t(G16(0x3AAE)), GA(0x42B2)};
    display::race.view[1] = {int16_t(-G16(0x3AB0)), int16_t(G16(0x3AB2) - 0x71), GA(0x47B2)};
    for (int c = 0; c < 4; c++) {
        display::race.view[0].car_x[c] = int16_t(G16(0x4DF8 + c * 2));
        display::race.view[0].car_y[c] = int16_t(G16(0x4E00 + c * 2));
        display::race.view[1].car_x[c] = int16_t(G16(0x4E08 + c * 2));
        display::race.view[1].car_y[c] = int16_t(G16(0x4E10 + c * 2));
        display::race.car_slot[c] = 47 + G8(0x4E24 + c); // CarSprites: from 0x4430 (slot 47)
    }
    display::race.cell = MapCell;
    display::race.hud_first = 4;
    display::race.hud_split = 18;
    display::race.hud_last = 22;
    display::hint = HInt;
    G16(0x38EC) = 2;
    display::reg(0x8A6E);
    display::reg(vdp_mode1);
    display::reg(0x8230);
    display::reg(0x8407);
    display::vram_w16(G16(0x4CB6), G16(0x3AAC));
    display::vram_w16(uint16_t(G16(0x4CB6) + 2), G16(0x3AAC));
    display::vsram_w16(0, G16(0x3AAE));
    display::vsram_w16(1, G16(0x3AAE));
    RunDma(GA(0x778C));
}

// The line interrupt's part (0xB766): the bottom view.
static void ViewBottom() {
    display::reg(0x8220);
    display::reg(0x8405);
    display::vram_w16(G16(0x4CB6), G16(0x3AB0));
    display::vram_w16(uint16_t(G16(0x4CB6) + 2), G16(0x3AB0));
    uint16_t v = uint16_t(G16(0x3AB2) - 0x71);
    display::vsram_w16(0, v);
    display::vsram_w16(1, v);
    RunDma(GA(0x779C));
}

// The line interrupt (0x15C0): the second one switches to the bottom
// view; the line interrupt off for the rest of the frame.
static void HInt() {
    G16(0x38EC) = uint16_t(G16(0x38EC) - 1);
    if (G16(0x38EC)) return;
    ViewBottom();
    vdp_mode2 = 0x8164;
    display::reg(0x8164);
    display::reg(0x8006);
}

void RaceVBlank1() { // 0xB666 (vbl_mode 0x1A)
    vbl_mode = 2;
    ViewTop();
}

void RaceVBlank0() { ViewTop(); } // 0xB66C

void RaceVBlank2() { // 0xB672
    vbl_mode = 2;
    ViewTop();
    MapUpload1();
    MapUpload2();
}

void RaceVBlank3() { // 0xB68A
    vbl_mode = 2;
    ViewTop();
    CarTilesUpload();
    UploadPalette();
    TileWrites();
    display::race_snapshot();
}

void PauseVBlank() { // 0xB6FA
    ViewTop();
    ReadMenuKeys();
    switch (G8(0x4EBD)) {
    case 0: break;
    case 1: PauseShow(); PauseContinue(); PauseQuit(); break;  // 0xB758
    case 2: PauseContinue(); PauseQuit(); break;               // 0xB75C
    case 3: PauseHide(1); PauseContinue(); break;              // 0xB744
    case 4: PauseHide(1); PauseQuit(); break;                  // 0xB74E
    case 5:                                                    // 0xB72C
        PauseHide(0);
        PauseHide(1);
        G8(0x4EBD) = 0;
        vbl_mode = 2;
        break;
    default: untranslated(md::rd32(0xB714 + G8(0x4EBD) * 4));
    }
}

// The cars' tiles redrawn this frame (at most two).
void CarTilesUpload() { // 0xB7B4
    uint16_t v = G16(0x41C0);
    if (!v) return;
    UploadCarTiles(GA(0x6938), v);
    G16(0x41C0) = 0;
    v = G16(0x41C2);
    if (!v) return;
    UploadCarTiles(GA(0x6DB8), v);
    G16(0x41C2) = 0;
}

static uint8_t DamageLevel(int p) { // 0xB8D0
    uint32_t t = md::rd32(0xB8C0 + G8(0x50D2 + p) * 4);
    return md::rd8(t + G8(0x519E + p));
}

static void DamageBar(int p, uint32_t tiles, uint32_t xs) {
    uint16_t d = DamageLevel(p);
    int16_t v = int16_t(d >> 1);
    int16_t a = int16_t(v - 3);
    if (a < 0) a = 0;
    md::wr16(tiles + 0xB0, uint16_t(0x84F4 - a));
    if (v >= 3) v = 3;
    md::wr16(tiles + 0xA8, uint16_t(0x84F4 - v));
    uint16_t x = 1;
    if (d & 1) x = uint16_t(((d & 0xFE) << 2) + 0x160);
    md::wr16(xs + 0xA0, x);
}

// The armour (damage) bars of the panels.
static void DamageBars() { // 0xB7E0
    DamageBar(0, GA(0x42B6), GA(0x42B8));
    if (G8(0x4ECE) == 2) DamageBar(1, GA(0x42B6) + 0x500, GA(0x42B8) + 0x500);
}

// The upgrade level digits of the panels.
static void UpgradeDigits() { // 0xB8F2
    uint32_t a = GA(0x42B2) + 0x78;
    md::wr16(a + 4, uint16_t(G8(0x5104) + 0x84A4));
    md::wr16(a + 0xC, uint16_t(G8(0x5105) + 0x84A4));
    md::wr16(a + 0x14, uint16_t(G8(0x5106) + 0x84A4));
    if (G16(0x394C)) return;
    a += 0x500;
    md::wr16(a + 4, uint16_t(G8(0x5107) + 0x84A4));
    md::wr16(a + 0xC, uint16_t(G8(0x5108) + 0x84A4));
    md::wr16(a + 0x14, uint16_t(G8(0x5109) + 0x84A4));
}

static void AmmoDigits() { // 0xB960
    G16(0x42B6 + 0x98) = G16(0x41FC);
    if (G16(0x394C)) return;
    G16(0x42B6 + 0x500 + 0x98) = G16(0x41FE);
}

// Queued single VRAM word writes (0x5290 addresses, 0x52D0 values).
void TileWrites() { // 0xB97E
    int n = G16(0x528E);
    if (!n) return;
    for (int i = 0; i < n * 2; i += 2) display::vram_w16(G16(0x5290 + i), G16(0x52D0 + i));
    G16(0x528E) = 0;
}

// The four cars' drivers: the players', the others by planet.
static void RaceDrivers() { // 0xB9B6
    if (demo_mode) return;
    G32(0x50EA) = 0x01010101;
    G8(0x38F4) = 0x1E;
    G8(0x38F5) = md::rd8(0xBBC6 + G8(0x395E));
    G8(0x38F6) = 0x1B;
    G8(0x38F7) = 0x1C;
    uint8_t d1 = 0;
    uint8_t n = G8(0x4ECE);
    if (n) {
        d1 = 4;
        if (n != 1) {
            G8(0x38F7) = 0x1B;
            G8(0x38F6) = G8(0x38F5);
            G8(0x38F5) = G8(0x38F9);
            G8(0x50EB) = uint8_t(G8(0x50EB) - 1);
        }
        G8(0x38F4) = G8(0x38F8);
        G8(0x50EA) = uint8_t(G8(0x50EA) - 1);
    }
    G8(0x50F6) = d1;
    G8(0x50F7) = 0;
}

// The planet's track graphics and the background, then the track's cells
// typed for the race.
static void RaceGraphics() { // 0xBA20
    G8(-0x7BBA) = G8(0x5326);
    int p = G8(0x395E);
    G8(-0x7BBC) = md::rd8(0xBB90 + p);
    G32(-0x7BAC) = ResPtr(md::rd16(0xBB96 + p * 2));
    G32(-0x7BB0) = ResPtr(md::rd16(0xBBA2 + p * 2));
    ResLoad(md::rd16(0xBBAE + p * 2), palette);
    G16(0x64A8) = 0;
    ResToVram(md::rd16(0xBBBA + p * 2), G16(0x4CB8));
    ResToVram(0xBD, uint16_t(G16(0x4CB8) + 0x7EC0));
    ResToVram(0xB7, 0x9480);
    MakeBackground(); // 0x1A400
    TrackTiles();
    uint8_t d7 = md::rd8(0xBB8A + p);
    for (int k = 0, d1 = 0; k < 64; k++, d1 += 0x10) {
        uint32_t a = 0xFF0000 + d1;
        uint8_t t = md::rd8(a);
        switch (t) {
        case 2: case 3: t = 0x17; break;
        case 6: md::wr8(a + 0xD, uint8_t(md::rd8(a + 0xD) + 1)); t = 4; break;
        case 7: md::wr8(a + 0xD, uint8_t(md::rd8(a + 0xD) + 1)); t = 5; break;
        default: break;
        }
        md::wr8(a, t);
        if (md::rd8(a + 0xF) == 1) {
            md::wr8(a + 0xF, d7);
            md::wr8(a + 0xD, uint8_t(md::rd8(a + 0xD) + 1));
        }
    }
}

// The race layout: planes 0xC000/0xE000 (top view), 0x8000/0xA000
// (bottom view), 64 x 32 cells.
static void RaceLayout() { // 0xBB1A
    ClearMenuKeys();
    G16(0x4CB4) = 1;
    G16(0x393C) = 0xC000;
    G16(0x4CBC) = 0xC000;
    G16(0x4CC0) = 0xE000;
    G16(0x4CBE) = 0xE000;
    G16(0x4CB8) = 0x20;
    G16(0x4CC2) = 0xF000;
    G16(0x4CBA) = 0x8000;
    SetupVdp();
    display::reg(0x8C81);
    FillPlaneA1();
    FillPlaneB1();
    FillPlane1(0x8000);
    FillPlane1(0xA000);
    SetSpriteDmas();
    LoadFont();
}

static void RaceStartVdp() { // 0xB5AA
    vbl_mode = 2;
    if (!G16(0x394C)) vdp_mode1 = 0x8014;
    G16(0x528E) = 0;
}

void RunRace() { // 0xB088
    try {
        SetViewMode();
        RaceLayout();
        InitSpriteLists();  // 0x8B2
        RaceDrivers();
        LabelSetup();
        PanelInit();
        RaceGraphics();
        LoadPanelGfx();
        RaceSetup1();       // 0xBD20
        PanelSetup();
        RaceSetup2();       // 0xE7A4
        CarsSetup(1);       // 0xF434
        if (attract) {
            G8(0x51B0) = 1;
            G8(0x51B1) = 1;
            G8(0x51B2) = 1;
            G8(0x51B3) = 1;
        }
        if (!demo_mode) StartGrid(0xF);
        else DemoSetup();          // 0x1577E
        CarSpritesSetup();
        CarsUpdate();
        CarTilesUpload();
        CarsUpdate();
        LabelUpdate();
        CarTilesUpload();
        Controls();
        CarsDrive();
        CarsMove();         // 0xC97A
        CarsStep();
        CarFrames();
        CarsUpdate();
        SortCarSprites();
        CarTilesUpload();
        CarsUpdate();
        CarTilesUpload();
        DamageBars();
        UpgradeDigits();
        AmmoDigits();
        TileWrites();
        MapFill1();
        MapFill2();
        PanelUpdate();
        RaceStartVdp();
        RaceVBlank2();
        UpgradeDigits();
        FadeIn();
        PlaceMarker(0);
        PlaceMarker(1);
        G16(0x3946) = 1;
        for (;;) {
            G16(0x4F24) = uint16_t(G16(0x4F24) + 1);
            Announcer();
            Controls();
            AiWeapons();
            CarsDrive();
            CarsMove();
            NitroFlames();
            FireWeapons();
            MessageTimers();
            vbl_mode = 0x1A;
            WaitRacePhase();
            PanelTargets();
            CarsStep();
            CarCollisions();
            Wrecks();
            Respawns();
            CarFrames();
            RaceEndCheck();
            MapStream1();
            MapStream2();
            MessageTimers();
            vbl_mode = 0x1C;
            WaitRacePhase();
            CheckPause();
            CarsUpdate();
            LabelUpdate();
            SortCarSprites();
            CarsSetup(0);
            PanelUpdate();
            TrackPaletteCycle();
            Ranks();
            RunObjects();
            ObjectSprites();
            MessageTimers();
            DamageBars();
            UpgradeDigits();
            AmmoDigits();
            vbl_mode = 0x1E;
            WaitRacePhase();
        }
    } catch (RaceExit&) {
        RaceDone();
    }
}

} // namespace game
