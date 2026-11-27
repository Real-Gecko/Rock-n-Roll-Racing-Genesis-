// The hub between races: the menu of shops, the player's car and stats.
#include "game.hpp"

#include "../host.hpp"

namespace game {

static bool TwoPlayerSeason() { return G8(0x39D1) && TwoPlayers(); }

// Sprite list entries: 8 bytes from 0x42B2 (y, size/link, tile, x).
constexpr uint32_t kSprites = GA(0x42B2);
static U16 SprTile(int i) { return U16{kSprites + i * 8 + 4}; }
static U16 SprX(int i) { return U16{kSprites + i * 8 + 6}; }

static void HubCarColours() { // 0x2AB4
    int p = G8(0x39D1) ? 0 : G8(0x3937);
    G8(0x50C6) = G8(0x38FE + p);
    G8(0x50F2) = G8(0x3900 + p);
    uint8_t c1 = md::rd8(0x333A + G8(0x395E)), c0 = 8;
    if (TwoPlayerSeason()) {
        c0 = G8(0x3901);
        c1 = G8(0x38FF);
    }
    G8(0x50F3) = c0;
    G8(0x50C7) = c1;
}

static void CheatReward() { // 0x2B06
    if (G8(0x39D1)) return;
    PlaySfx(2);
    G16(0x3A20) = 0;
    AddMoney(0x250000);
    PrintMoney(0xB, 4);
}

static void DrawHubMenuText() { // 0x2B32
    static const uint16_t base[2] = {0x56, 0x8E};
    PrintString(uint16_t(G8(0x531F) + base[G8(0x39D1) ? 1 : 0]), 3, 0x19);
}

static void DrawHubInfo() { // 0x2B54
    if (G8(0x39D1)) {
        PrintString(0x47, 0xB, 3);
        PrintString(uint16_t(G8(0x395E) + 0x49), 0xB, 4);
        PrintString(0x9B, 0xA, 0xE);
        PrintBcd(G16(0x3966), 0xF, 0xF);
        if (TwoPlayers()) {
            PrintString(0x5B, 0xA, 0x10);
            PrintBcd(G16(0x3968), 0xF, 0x10);
        }
        return;
    }
    PrintString(0, 0xC, 1);
    PutChar(uint16_t(G8(0x3937) + 0x31), 0x13, 1);
    PrintString(uint16_t(G8(0x395E) + 0x49), 0xB, 7);
    PrintString(0x9D, 0xB, 8);
    PutChar(uint16_t(G8(0x395F) + 0x41), 0x14, 8);
    PrintString(0x1F, 0xB, 3);
    PrintMoney(0xB, 4);
    PrintString(0x3F, 0xB, 0xA);
    PrintDecimal2(G8(0x3960), 0xC, 0xB);
    PrintString(0x48, 0xF, 0xB);
    PrintDecimal(md::rd8(0x17F8 + G8(0x395E)), 0x12, 0xB);
    PrintString(0x85, 0x10, 0xE);
    PrintString(0x4F, 0xB, 0xF);
    PrintDecimal2(G8(0x3965), 0x10, 0xF);
    PutChar(0x30, 0x12, 0xF);
    PutChar(0x30, 0x13, 0xF);
    PrintString(0x50, 0xB, 0x10);
    uint16_t v = G8(0x3964);
    if (v) {
        PrintDecimal2(v, 0x10, 0x10);
        PutChar(0x30, 0x12, 0x10);
    }
    PutChar(0x30, 0x13, 0x10);
}

static void HubDriverSprite() { // 0x2D2E
    if (!G8(0x3937)) return;
    G16(0x43A6) = uint16_t((G16(0x43A6) & 0xF800) + 0x5BC);
}

// The three upgrade icons and their level bars.
static void HubUpgradeSprites() { // 0x2D42
    uint32_t t = GA(0x42B6);
    auto icon = [&](int off, uint16_t v) { md::wr16(t + off, uint16_t((md::rd16(t + off) & 0xF800) | v)); };
    icon(0x70, uint16_t(G8(0x3976) * 4 + 0x57C));
    icon(0x78, uint16_t(G8(0x3977) * 4 + 0x57C));
    icon(0x80, uint16_t(G8(0x3978) * 4 + 0x594));
    uint32_t x = GA(0x42B8);
    uint16_t d = uint16_t(G8(0x396E + G8(0x3976)) * 4 + 0x135);
    md::wr16(x + 0xA8, d);
    md::wr16(x + 0xB0, uint16_t(d + 0x10));
    d = uint16_t(G8(0x396E + G8(0x3977)) * 4 + 0x135);
    md::wr16(x + 0xB8, d);
    md::wr16(x + 0xC0, uint16_t(d + 0x10));
    d = uint16_t(G8(0x3974 + G8(0x3978)) * 4 + 0x135);
    md::wr16(x + 0xC8, d);
    md::wr16(x + 0xD0, uint16_t(d + 0x10));
}

void ClearCarBuffers() { // 0x2DF0
    for (int i = 0; i < 0x120 * 4; i += 4) {
        G32(0x6938 + i) = 0;
        G32(0x6DB8 + i) = 0;
    }
}

static void HubDriver() { // 0x2E9E
    uint32_t x = GA(0x42B8);
    if (TwoPlayerSeason()) {
        uint32_t t = GA(0x42B6);
        for (int off : {0x10, 0x18, 0x20, 0x28}) md::wr8(t + off, uint8_t(md::rd8(t + off) | 8));
        uint16_t d = uint16_t(0x13C - md::rd16(0x734A + G8(0x38FB) * 2));
        md::wr16(x + 0x18, d);
        md::wr16(x + 0x28, d);
        md::wr16(x + 0x10, uint16_t(d + 0x20));
        md::wr16(x + 0x20, uint16_t(d + 0x20));
        return;
    }
    uint16_t d = uint16_t(0x13C - md::rd16(0x3316 + G8(0x395E) * 2));
    md::wr16(x + 0x10, d);
    md::wr16(x + 0x20, d);
    md::wr16(x + 0x18, uint16_t(d + 0x20));
    md::wr16(x + 0x28, uint16_t(d + 0x20));
}

static void HubDriverPicture() { // 0x2F26
    uint16_t tiles, pal;
    if (TwoPlayerSeason()) {
        tiles = uint16_t(G8(0x38FB) + 0x4E);
        pal = uint16_t(G8(0x38FB) + 0x55);
    } else {
        tiles = uint16_t(G8(0x395E) + 0x5C);
        pal = uint16_t(G8(0x395E) + 0x63);
    }
    ResToVram(tiles, uint16_t(G16(0x4CBA) + 0x1680));
    ResLoad(pal, GA(0x64C8));
}

static void HubCar() { // 0x2E06
    uint16_t d = uint16_t(0x90 - md::rd16(0x734A + G8(0x396A) * 2));
    uint32_t x = GA(0x42B8);
    md::wr16(x + 0x30, d);
    md::wr16(x + 0x40, d);
    md::wr16(x + 0x38, uint16_t(d + 0x20));
    md::wr16(x + 0x48, uint16_t(d + 0x20));
    HubDriver();
    HubDriverPicture();
    uint16_t car = G8(0x396A);
    ResToVram(uint16_t(car + 0x4E), uint16_t(G16(0x4CBA) + 0x1E80));
    ResLoad(uint16_t(car + 0x55), GA(0x64E8));
    ClearCarBuffers();
    UploadCarTiles(GA(0x6938), uint16_t(G16(0x4CBA) + 0x2680));
    UploadCarTiles(GA(0x6DB8), uint16_t(G16(0x4CBA) + 0x2B00));
    G8(0x4E18) = 0;
    SetCarPalette(0, 0);
    SetCarPalette(0, 1);
}

static void HideCursor() { // 0x2F70
    G16(0x42B8) = 1;
    if (TwoPlayerSeason()) G16(0x42C0) = 1;
}

static void PlaceCursor() { // 0x2F94
    auto set = [](int entry, uint32_t tiles, int sel) {
        SprTile(entry) = md::rd16(tiles + sel * 2);
        SprX(entry) = md::rd16(0x30B2 + sel * 2);
    };
    if (!TwoPlayerSeason()) {
        set(0, 0x3044, G8(0x531F));
        return;
    }
    if (!G8(0x3A1C) && !G8(0x3A1D) && G8(0x5320) == G8(0x5321)) {
        set(0, 0x303A, G8(0x5320));
        return;
    }
    if (!G8(0x3A1D)) set(1, 0x304E, G8(0x5321));
    if (!G8(0x3A1C)) set(0, 0x3044, G8(0x5320));
}

static void SaveCursor() { // 0x3122
    if (!TwoPlayerSeason()) return;
    if (G8(0x3937)) G8(0x5321) = G8(0x531F);
    else G8(0x5320) = G8(0x531F);
}

static void HubInput() { // 0x3058
    if (G8(0x3A1C + G8(0x3937))) {
        G8(0x3952) = 0;
        G8(0x3951) = 0;
        G8(0x394E) = 0;
        return;
    }
    HideCursor();
    MenuRight(5);
    MenuLeft(4);
    SaveCursor();
    CursorBlink();
    uint8_t t = G8(0x531D);
    if (t == 0) {
        t = G8(0x3988) ^ 1;
        G8(0x3988) = t;
    }
    if (int8_t(t) < 0xB) PlaceCursor();
}

static void HubBlink() { // 0x30BC
    int r = BlinkStep();
    if (r < 0) return;
    for (int off : {0x438A, 0x4392, 0x439A, 0x43A2}) {
        if (r) G16(off) |= 0x100;
        else G16(off) &= 0xFEFF;
    }
}

static void HubSwapPlayer() { // 0x30FC
    if (!TwoPlayerSeason()) return;
    G8(0x3937) ^= 1;
    G8(0x531F) = G8(0x3937) ? G8(0x5321) : G8(0x5320);
}

void HubVBlank() { // 0x3146
    ReadMenuKeys();
    CheckSequence(0x3340);
    TextFlush();
    HubInput();
    FlushSpriteDma();
    HubCarUpload();
}

// The rotating cars: their sprite frames (4E18 = 0..23).
static void HubCarFlip() { // 0x3190
    uint32_t t = GA(0x42B6), x = GA(0x42B8);
    static const int ents[8] = {0x50, 0x58, 0x60, 0x68, 0x88, 0x90, 0x98, 0xA0};
    bool first = int8_t(G8(0x4E18)) < 0xD;
    for (int off : ents) md::wr8(t + off, first ? uint8_t(md::rd8(t + off) | 8) : uint8_t(md::rd8(t + off) & 0xF7));
    uint16_t a = first ? 0xAE : 0x96, b = first ? 0x155 : 0x13D;
    int k = first ? -0x18 : 0x18;
    md::wr16(x + 0x50, a);
    md::wr16(x + 0x60, a);
    md::wr16(x + 0x58, uint16_t(a + k));
    md::wr16(x + 0x68, uint16_t(a + k));
    md::wr16(x + 0x88, b);
    md::wr16(x + 0x98, b);
    md::wr16(x + 0x90, uint16_t(b + k));
    md::wr16(x + 0xA0, uint16_t(b + k));
}

static void HubCarFrames() { // 0x324E
    uint8_t f = md::rd8(0x3322 + G8(0x4E18));
    DrawCarFrame(uint16_t(md::rd16(0x54FC + G8(0x50C6) * 2) + f), 0, 0);
    DrawCarFrame(uint16_t(md::rd16(0x54FC + G8(0x50C7) * 2) + f), 1, 1);
    G8(0x531C) = 1;
}

void HubCarUpload() { // 0x32A8
    if (!G8(0x531C)) return;
    G8(0x531C) = 0;
    UploadCarTiles(GA(0x6938), uint16_t(G16(0x4CBA) + 0x2680));
    UploadCarTiles(GA(0x6DB8), uint16_t(G16(0x4CBA) + 0x2B00));
}

static void HubAnimTick() { // 0x3164
    if ((vbl_count & 3) | G8(0x531C)) return;
    uint8_t f = uint8_t(G8(0x4E18) + 1);
    if (f == 0x18) f = 0;
    G8(0x4E18) = f;
    HubCarFrames();
    HubCarFlip();
}

static void HubCursorSprites() { // 0x32D4
    ResToVram(0x1C, G16(0x4CBA));
    G16(0x42B2) = 0x121;
    G16(0x42B4) = 0xE01;
    G16(0x42B6) = 0x6400;
    G16(0x42B8) = 1;
    G16(0x42BA) = 0x121;
    G16(0x42BC) = 0xE02;
    G16(0x42BE) = 0x6400;
    G16(0x42C0) = 1;
}

// The hub's menu choices (tables 0x2A90 / 0x2AA0).
void HubAction(uint32_t fn) {
    switch (fn) {
    case 0x79C8: EquipShop(); return;
    case 0x12FE0: AdvanceLevel(); return;
    case 0x4CC0: CarShop(0); return;
    case 0x7654: Options(); return;
    case 0x6D06: PickPlanet(); return;
    default: untranslated(fn);
    }
}

void Hub() { // 0x290C
    StopMusic(); // the race's music, kept on after it (NextRace)
    G16(0x3A1C) = 0;
    if (G8(0x39D1) && G8(0x3937)) return;
    for (;;) {
        SfxCommand(0xFF);
        TextScreenLayout();
        CancelSpriteDma();
        ResetScreenState();
        G8(0x3988) = 0;
        G8(0x531F) = G8(0x531E);
        if (!G8(0x531F) && !G8(0x39D1) && TwoPlayers()) G8(0x398B) = 1;
        DrawHubInfo();
        ResToVram(5, G16(0x4CC0));
        ResToVram(3, G16(0x4CB8));
        ResLoad(4, palette);
        RunLoadList(2);
        LoadSpriteSet(2);
        HubCursorSprites();
        DrawHubMenuText();
        HubCar();
        TextFlushAll();
        HubCarColours();
        HubCarFrames();
        HubCarFlip();
        HubCarUpload();
        SetCarPalette(0, 0);
        SetCarPalette(0, 1);
        HubDriverSprite();
        HubUpgradeSprites();
        RequestSpriteDma();
        FlushSpriteDma();
        vbl_mode = 0xA;
        FadeIn();
        ClearMenuKeys();
        for (;;) {
            if (G16(0x3A20)) CheatReward();
            HubAnimTick();
            HubBlink();
            if (G8(0x395B)) {
                MenuMoveSound();
                DrawHubMenuText();
            }
            HubSwapPlayer();
            RequestSpriteDma();
            while (G8(0x3915)) host::frame();
            if (!G8(0x394E)) continue;
            G8(0x394E) = 0;
            PlaySfx2();
            uint8_t sel = G8(0x531F);
            if (sel) {
                G8(0x531E) = sel;
                vbl_mode = 0;
                FadeOut();
                uint32_t fn = md::rd32((G8(0x39D1) ? 0x2AA0 : 0x2A90) + sel * 4);
                HubAction(fn);
                break;
            }
            if (TwoPlayerSeason()) {
                G8(0x3A1C + G8(0x3937)) = 1;
                if (!G8(0x3A1C) || !G8(0x3A1D)) continue;
            }
            vbl_mode = 0;
            FadeOut();
            return;
        }
    }
}

} // namespace game
