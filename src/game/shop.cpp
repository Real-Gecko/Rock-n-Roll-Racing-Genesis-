// The car shop: three cars of the division turning, their colours, buy.
#include "game.hpp"

#include "../host.hpp"

namespace game {

// Price of the car at 0x3980 (0, 2, 4) in this division.
static uint32_t CarPrice() {
    int off = G8(0x395E) * 4 + md::rd16(0x5144 + G8(0x3980));
    return md::rd32(0x5520 + off);
}

static void ShopShowCursor() { // 0x528C
    md::wr16(GA(0x42B8) + 0x80, 0x94);
    md::wr16(GA(0x42B2) + 0x80, uint16_t(md::rd8(0x52AE + G8(0x531F)) + 0x80));
}

static void ShopHideCursor() { md::wr16(GA(0x42B2) + 0x80, 1); } // 0x52B6

static void ShopMoney() { // 0x5172
    if (G8(0x39D1)) {
        PrintString(0x22, 0xD, 4);
        return;
    }
    PrintString(0x1F, 0xD, 4);
    PrintMoney(0x14, 4);
}

static void ShopCarName() { // 0x519C
    PrintString(0x46, 0xD, 6);
    PrintString(uint16_t(G8(0x50C6 + (G8(0x3980) >> 1)) + 0x19), 0x13, 6);
}

static void ShopPrice() { // 0x51CE
    if (G8(0x39D1)) {
        PrintString(0x22, 0xD, 7);
        return;
    }
    PrintString(0x20, 0xD, 7);
    PrintMoneyValue(CarPrice(), 0x13, 7);
}

static void ShopRedraw() { // 0x514A
    if (!G8(0x394B)) return;
    G8(0x394B) = 0;
    ShopMoney();
    ShopCarName();
    ShopPrice();
    PrintString(0x22, 0xD, 8);
}

// Draws a car's frame into the first buffer, sends it to VRAM (tile area
// offset), and sets the colours of palette slot pal.
void DrawCarAt(uint16_t vram, uint16_t frame, int pal) { // 0x5218
    ClearCarBuffers();
    DrawCarFrame(frame, pal & 1, 0);
    SetCarPalette(0, pal);
    UploadCarTiles(GA(0x6938), uint16_t(vram + G16(0x4CBA)));
}

static void ShopCarFrame() { // 0x524A
    if (!G8(0x531C)) return;
    uint16_t car = G8(0x50C6 + (G8(0x3986) >> 1));
    uint16_t f = uint16_t(md::rd8(0x3322 + G8(0x4E18)) + md::rd16(0x54FC + car * 2));
    DrawCarFrame(f, 0, 0);
    G8(0x531C) = 0;
}

static void ShopMessages() { // 0x4F50
    if (G8(0x398E)) {
        G8(0x398E) = 0;
        PrintString(0x8A, 0xC, 0xD);
        PrintString(uint16_t(0x8B + G8(0x3937)), 0x18, 0xD);
        return;
    }
    if (G8(0x3992)) {
        G8(0x3992) = 0;
        PrintString(0x8D, 0xC, 0xD);
    }
}

// A colour: refused when the other player has it.
static void ShopColour() { // 0x4F9C
    int i = G8(0x531F) - 2;
    uint8_t col = md::rd8(0x5508 + i);
    if (G8(0x4ECE) != 1) {
        uint8_t other = G8(0x3900 + (G8(0x3937) ^ 1));
        if (other == col && (!G8(0x395D) || G8(0x3937))) {
            PlaySfx3();
            return;
        }
    }
    G8(0x50F2) = col;
    PlaySfx(4);
    SetCarPalette(0, 0);
}

static void ShopStoreUpgrades(int p, int car) { // 0x4FF6
    int o = p;
    G8(0x50F8 + o) = md::rd8(0x1C80 + G8(0x3976));
    G8(0x50FC + o) = md::rd8(0x1C80 + G8(0x3977));
    G8(0x5100 + o) = md::rd8(0x1C86 + G8(0x3978));
    (void)car;
    if (G8(0x39D1)) return;
    G8(0x50CA + o) = 0;
    G8(0x50D2 + o) = 0;
    G8(0x50CE + o) = 0;
    G8(0x50D6 + o) = 0;
    for (int off : {0x5132, 0x5136, 0x513A, 0x513E, 0x5142, 0x5146, 0x514A, 0x514E}) G8(off + o) = 1;
    for (int off = 0x396E; off <= 0x3975; off++) G8(off) = 1;
}

static void ShopBuy() { // 0x507E
    if (!G8(0x39D1)) {
        int p = G8(0x3937);
        uint8_t car = G8(0x50C6 + (G8(0x3980) >> 1));
        if (G8(0x38FE + p) == car && G8(0x3900 + p) == G8(0x50F2)) {
            PlaySfx3();
            PrintString(0xA0, 0xD, 4);
            PrintString(0x3E, 0xD, 6);
            return;
        }
        if (!CanAfford(CarPrice())) {
            PlaySfx3();
            PrintString(0xA0, 0xD, 4);
            PrintString(0x21, 0xD, 6);
            return;
        }
        PayMoney(CarPrice());
    }
    G8(0x395C) = 1;
    PlaySfx(7);
}

static void ShopInput() { // 0x52C2
    if (G8(0x395C)) {
        ShopHideCursor();
        for (int off : {0x3953, 0x3954, 0x3952, 0x3951, 0x3955, 0x394E}) G8(off) = 0;
        return;
    }
    MenuDown(7);
    MenuUp(6);
    if (G8(0x3952)) {
        uint8_t c = G8(0x3980);
        if (c != 4) {
            G8(0x3980) = uint8_t(c + 2);
            G8(0x394B) = uint8_t(G8(0x394B) + 1);
        }
        G8(0x3952) = 0;
    }
    if (G8(0x3951)) {
        uint8_t c = G8(0x3980);
        if (c) {
            G8(0x3980) = uint8_t(c - 2);
            G8(0x394B) = 1;
        }
        G8(0x3951) = 0;
    }
    int b = CursorBlink();
    if (b == 2) ShopHideCursor();
    else if (b == 1) ShopShowCursor();
}

static void ShopBlink() { // 0x5344
    int r = BlinkStep();
    if (r < 0) return;
    if (r) G8(0x398E) = uint8_t(G8(0x398E) + 1);
    else G8(0x3992) = uint8_t(G8(0x3992) + 1);
}

// The selected car turns to face the player, the others turn away.
static void ShopTurn() { // 0x537C
    if (G8(0x531C) || (vbl_count & 3)) return;
    if (G8(0x4E18) == 0x17 && G8(0x395C)) return;
    int s = G8(0x3986);
    UploadCarTiles(GA(0x6938), uint16_t(md::rd16(0x54C6 + s) + G16(0x4CBA)));
    uint16_t ent = md::rd16(0x54CC + s);
    uint32_t t = GA(0x42B6) + ent, x = GA(0x42B8) + ent;
    uint16_t px = md::rd16(0x54DE + s);
    if (int8_t(G8(0x4E18)) >= 0xD) {
        for (int k = 0; k < 4; k++) md::wr8(t + k * 8, uint8_t(md::rd8(t + k * 8) | 8));
        md::wr16(x + 8, px);
        md::wr16(x + 0x18, px);
        md::wr16(x, uint16_t(px + 0x18));
        md::wr16(x + 0x10, uint16_t(px + 0x18));
    } else {
        for (int k = 0; k < 4; k++) md::wr8(t + k * 8, uint8_t(md::rd8(t + k * 8) & 0xF7));
        md::wr16(x, px);
        md::wr16(x + 0x10, px);
        md::wr16(x + 8, uint16_t(px + 0x18));
        md::wr16(x + 0x18, uint16_t(px + 0x18));
    }
    int f = G8(0x4E18) + 1;
    if (f == 0x18) f = 0;
    G8(0x4E18) = uint8_t(f);
    G8(0x531C) = 1;
    if (f == 0x17) G8(0x3986) = G8(0x3980);
}

void ShopVBlank() { // 0x535A
    ShopBlink();
    ReadMenuKeys();
    ShopDriveAnim();  // 0x75C2
    ShopInput();
    ShopTurn();
    UploadPalette();
    FlushSpriteDma();
    TextFlush();
}

static void ShopSecondPlayerColour() { // 0x547E
    if (!G8(0x395D) || !G8(0x3937)) return;
    if (G8(0x3900) == 0) G8(0x3901) = 4;
}

void CarShop(int new_season) { // 0x4CC0
    CancelSpriteDma();
    ResetScreenState();
    ResToVram(7, G16(0x4CC0));
    ResLoad(4, palette);
    ResToVram(3, G16(0x4CB8));
    RunLoadList(3);
    LoadSpriteSet(3);
    ResToVram(1, 0xF280);
    G8(0x395D) = uint8_t(new_season);
    G8(0x531F) = uint8_t(new_season);
    if (new_season && G8(0x4ECE) == 2) G8(0x398B) = uint8_t(G8(0x398B) + 1);
    ShopShowCursor();
    G8(0x398E) = 0;
    ShopSecondPlayerColour();
    int p = G8(0x3937);
    G8(0x50F2) = G8(0x3900 + p);
    int div = G8(0x395E);
    G8(0x50C6) = md::rd8(0x550D + div);
    G8(0x50C7) = md::rd8(0x5513 + div);
    G8(0x50C8) = md::rd8(0x5519 + div);
    uint8_t s = G8(0x395D) ? uint8_t((p + 1) * 2) : 0;
    G8(0x3980) = s;
    G8(0x3986) = s;
    G16(0x3982) = md::rd16(0x54D2 + s);
    G8(0x3987) = 0;
    G8(0x394B) = 1;
    ShopRedraw();
    uint16_t f2 = uint16_t(md::rd16(0x54FC + G8(0x50C8) * 2) + 2);
    uint16_t f1 = uint16_t(md::rd16(0x54FC + G8(0x50C7) * 2) + 2);
    uint16_t f0 = uint16_t(md::rd16(0x54FC + G8(0x50C6) * 2) + 2);
    DrawCarAt(0x1C00, f0, 0);
    DrawCarAt(0x2080, f1, 0);
    DrawCarAt(0x2500, f2, 0);
    PrintString(0, 0xD, 2);
    PutChar(uint16_t(G8(0x3937) + 0x31), 0x14, 2);
    TextFlushAll();
    G16(0x3984) = 0xE8;
    DriveSprites();   // 0x73E8
    G8(0x4E18) = 0x17;
    G8(0x531C) = 1;
    ShopCarFrame();
    RequestSpriteDma();
    FlushSpriteDma();
    FadeIn();
    vbl_mode = 6;
    ClearMenuKeys();
    for (;;) {
        ShopMessages();
        ShopCarFrame();
        MenuMoveSound();
        ShopRedraw();
        RequestSpriteDma();
        while (G8(0x3915)) host::frame();
        if (int16_t(G16(0x3982)) >= 0x17E) {
            // The bought car drove off the screen: it is the player's.
            int pl = G8(0x3937);
            int car = G8(0x3980) >> 1;
            uint8_t c = G8(0x50C6 + car);
            G8(0x38FE + pl) = c;
            G8(0x50C9) = c;
            G8(0x3900 + pl) = G8(0x50F2);
            G8(0x50F5) = G8(0x50F2);
            G8(0x3976) = md::rd8(0x54A0 + c);
            G8(0x3977) = md::rd8(0x54A5 + c);
            G8(0x3978) = md::rd8(0x54AA + c);
            ShopStoreUpgrades(pl, c);
            StoreMoney(pl);
            break;
        }
        if (host::escape()) G8(0x531F) = 0, G8(0x394E) = 1; // port: Esc = EXIT
        if (!G8(0x394E)) continue;
        G8(0x394E) = 0;
        uint8_t sel = G8(0x531F);
        if (sel == 0) {
            if (G8(0x395D)) {
                PlaySfx3();
                PrintString(0xA0, 0xD, 4);
                PrintString(0x3D, 0xD, 6);
                PrintString(0x22, 0xD, 8);
                continue;
            }
            PlaySfx2();
            break;
        }
        if (sel == 1) ShopBuy();
        else ShopColour();
    }
    SfxCommand(0xFF);
    FadeOut();
    vbl_mode = 0;
    TextScreenLayout();
}


// --- the bought car drives off --------------------------------------------
// 0x3982 the car's x, 0x3984 its y; the mechanic (entries 0, 1, 15, 17, 18)
// follows. 0x395C: the stage.

void DriveSprites() { // 0x73E8
    uint32_t x = GA(0x42B8), y = GA(0x42B2);
    uint16_t cx = G16(0x3982), cy = G16(0x3984);
    md::wr16(x, uint16_t(cx - 0xC));
    md::wr16(y, uint16_t(cy + 0xB));
    md::wr16(x + 8, cx);
    md::wr16(y + 8, 0xD8);
    md::wr16(x + 0x78, uint16_t(cx + 0xC));
    md::wr16(y + 0x78, uint16_t(cy + 0xB));
    md::wr16(x + 0x10, cx);
    md::wr16(y + 0x10, cy);
    md::wr16(x + 0x88, cx);
    md::wr16(y + 0x88, uint16_t(cy - 0x20));
    md::wr16(x + 0x90, cx);
    md::wr16(y + 0x90, uint16_t(cy - 0x40));
}

// The car at 0x3980 follows: its four sprites.
static void DriveCar() { // 0x7456
    int s = G8(0x3980);
    uint16_t ent = md::rd16(0x7628 + s);
    uint32_t x = GA(0x42B8) + ent, y = GA(0x42B2) + ent;
    uint16_t cx = uint16_t(G16(0x3982) + md::rd16(0x7634 + s));
    md::wr16(x + 8, cx);
    md::wr16(x + 0x18, cx);
    md::wr16(x, uint16_t(cx + 0x18));
    md::wr16(x + 0x10, uint16_t(cx + 0x18));
    uint16_t cy = uint16_t(G16(0x3984) + 0x115 - 0x10A);
    md::wr16(y, cy);
    md::wr16(y + 8, cy);
    md::wr16(y + 0x10, uint16_t(cy + 0x18));
    md::wr16(y + 0x18, uint16_t(cy + 0x18));
}

static void DriveOff() { // 0x7452
    G16(0x3982) = uint16_t(G16(0x3982) + 2);
    DriveCar();
}

// The mechanic walks to the chosen car, with his footsteps sound.
static void WalkToCar() { // 0x74B2
    int16_t d = int16_t(G16(0x3982) - md::rd16(0x762E + G8(0x3980)));
    if (d == 0) {
        if (G8(0x3987)) {
            G8(0x3987) = 0;
            SfxCommand(0xFF);
        }
        return;
    }
    G16(0x3982) = uint16_t(G16(0x3982) + (d > 0 ? -2 : 2));
    if (!G8(0x3987)) {
        G8(0x3987) = 1;
        PlaySfx(0x13);
    }
}

// At the car: he climbs in (frames by height), then the next stage.
static void ClimbIn() { // 0x7502
    if (G16(0x3982) != md::rd16(0x762E + G8(0x3980))) {
        WalkToCar();
        return;
    }
    if (G8(0x3987)) {
        G8(0x3987) = 0;
        SfxCommand(0xFF);
    }
    uint16_t cy = G16(0x3984);
    uint32_t e = 0x763A;
    for (int i = 0; i < 8; i++, e += 6) {
        if (md::rd16(e) != cy) continue;
        uint32_t t = GA(0x42B6);
        md::wr16(t, uint16_t((md::rd16(t) & 0xF800) | md::rd16(e + 2)));
        md::wr16(t + 0x78, uint16_t((md::rd16(t + 0x78) & 0xF800) | md::rd16(e + 4)));
        break;
    }
    int8_t f = int8_t(G8(0x4E18));
    if (f < 0xF || f >= 0x18) return;
    if (cy == 0x10A) G8(0x395C) = uint8_t(G8(0x395C) + 1);
    else G16(0x3984) = uint16_t(cy + 1);
}

static void DoorClose() { // 0x7586
    PlaySfx(6);
    uint32_t t = GA(0x42B6);
    md::wr16(t, uint16_t((md::rd16(t) & 0xF800) | 0x420));
    md::wr16(t + 0x78, uint16_t((md::rd16(t + 0x78) & 0xF800) | 0x470));
    G8(0x395C) = uint8_t(G8(0x395C) + 1);
}

static void Settle() { // 0x75AC
    if (G16(0x3984) == 0xE8) {
        G8(0x395C) = uint8_t(G8(0x395C) + 1);
        return;
    }
    G16(0x3984) = uint16_t(G16(0x3984) - 1);
    DriveCar();
}

void ShopDriveAnim() { // 0x75C2
    switch (G8(0x395C) & 7) {
    case 0: WalkToCar(); DriveSprites(); break;  // 0x75F0
    case 1: ClimbIn(); DriveSprites(); break;    // 0x75F8
    case 2: DoorClose(); DriveSprites(); break;  // 0x7600
    case 3: Settle(); DriveSprites(); break;     // 0x7606
    case 4:                                      // 0x760C
        G8(0x3987) = 1;
        PlaySfx(0x13);
        G8(0x395C) = uint8_t(G8(0x395C) + 1);
        break;
    case 5: DriveOff(); DriveSprites(); break;   // 0x7620
    default: untranslated(md::rd32(0x75D8 + (G8(0x395C) & 7) * 4));
    }
}

} // namespace game
