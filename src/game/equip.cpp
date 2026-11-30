// The equipment shop: the car's picture with its upgrade spots (engine,
// tires, armour, shocks, two weapons, the extra), prices, buying.
#include "game.hpp"

#include "../host.hpp"

namespace game {

// The selected spot's index in the item table 0x83A8 (per car layout).
static int ItemIndex() { return md::rd8(0x82BE + G8(0x50C9)) + G8(0x531F); } // 0x8194

static int ItemAt(int idx) { return int8_t(md::rd8(0x83A8 + idx)); }

// The price of the next level of item k; false when it is at the top.
static bool ItemPrice(int k, uint32_t& price) { // 0x7CFC
    int lvl;
    switch (k) {
    case 0: case 1: case 2: case 3: { // 0x7D3C..0x7D8A
        static const int levels[4] = {0x399B, 0x399C, 0x399D, 0x399E};
        static const uint32_t tables[4] = {0x83E2, 0x83EE, 0x83FA, 0x8406};
        lvl = G8(levels[k]);
        if (lvl == 3) return false;
        price = md::rd32(tables[k] + lvl * 4);
        return true;
    }
    case 4: case 5: { // 0x7DA4, 0x7DC8: the weapons' charges
        int w = G8(k == 4 ? 0x3976 : 0x3977);
        if (G8(0x396E + w) == 7) return false;
        price = md::rd32(0x8412 + w * 4);
        return true;
    }
    case 6: // 0x7DEC
        if (G8(0x396E + G8(0x3978) + 6) == 7) return false;
        price = md::rd32(0x842A + G8(0x3978) * 4);
        return true;
    default:
        return false;
    }
}

static void BuyItem(int k) { // 0x7E72
    int p = G8(0x3937);
    switch (k) {
    case 0: G8(0x399B) = uint8_t(G8(0x399B) + 1); G8(0x50CA + p) = G8(0x399B); break; // 0x7EAC
    case 1: G8(0x399C) = uint8_t(G8(0x399C) + 1); G8(0x50D2 + p) = G8(0x399C); break; // 0x7EBC
    case 2: G8(0x399D) = uint8_t(G8(0x399D) + 1); G8(0x50CE + p) = G8(0x399D); break; // 0x7ECC
    case 3: G8(0x399E) = uint8_t(G8(0x399E) + 1); G8(0x50D6 + p) = G8(0x399E); break; // 0x7EDC
    case 4: case 5: { // 0x7EEC, 0x7F1E
        int w = G8(k == 4 ? 0x3976 : 0x3977);
        uint8_t lvl = uint8_t(G8(0x396E + w) + 1);
        G8(0x396E + w) = lvl;
        G8(0x5132 + md::rd8(0x1C80 + w) * 4 + p) = lvl;
        break;
    }
    case 6: { // 0x7F50
        int w = G8(0x3978);
        uint8_t lvl = uint8_t(G8(0x3974 + w) + 1);
        G8(0x3974 + w) = lvl;
        G8(0x514A + md::rd8(0x1C86 + w) * 4 + p) = lvl;
        break;
    }
    default: untranslated(md::rd32(0x7E90 + k * 4));
    }
}

static void EquipPrice() { // 0x7CBE
    uint32_t price;
    if (!ItemPrice(ItemAt(ItemIndex()), price)) {
        PrintString(0x22, 0xD, 8);
        return;
    }
    PrintString(0x1F, 0xD, 2);
    PrintMoneyValue(price, 0xD, 8);
}

// The selected item's name, kind and level.
static void EquipInfo() { // 0x7B60
    int k = ItemAt(ItemIndex());
    if (k < 0) k = 7;
    G8(0x399A) = uint8_t(k);
    uint16_t s;
    if (k < 4) s = uint16_t(G8(0x399B + k) + md::rd16(0x7CB6 + k * 2));
    else if (k < 6) s = uint16_t(G8(0x3972 + k) + 0x34);
    else if (k == 6) s = uint16_t(G8(0x3978) + 0x3A);
    else s = 0x5C;
    PrintString(s, 0xD, 4);
    PrintString(md::rd16(0x7CA6 + G8(0x399A) * 2), 0xD, 6);
    k = G8(0x399A);
    if (k < 4) {
        int lvl = G8(0x399B + k);
        s = lvl == 3 ? 0x5F : uint16_t(md::rd16(0x7CB6 + k * 2) + lvl + 1);
    } else if (k < 6) {
        int w = G8(0x3972 + k);
        s = G8(0x396E + w) == 7 ? 0x5F : uint16_t(w + 0x61);
    } else if (k == 6) {
        s = G8(0x396E + G8(0x3978) + 6) == 7 ? 0x5F : uint16_t(G8(0x3978) + 0x67);
    } else {
        s = 0x22;
    }
    PrintString(s, 0xD, 7);
    EquipPrice();
}

static void EquipBuy() { // 0x7E1A
    int k = ItemAt(ItemIndex());
    uint32_t price;
    if (!ItemPrice(k, price)) {
        PlaySfx3();
        return;
    }
    if (!CanAfford(price)) {
        PrintString(0x9E, 0xD, 4);
        PrintString(0x21, 0xD, 6);
        PlaySfx3();
        return;
    }
    PayMoney(price);
    PrintMoney(0x14, 2);
    PlaySfx2();
    BuyItem(k);
    EquipInfo();
}

// Sprite at entry off/8 placed at spot d2.
static void SpotPos(int off, int d2) { // 0x8080
    G16(0x42B8 + off) = uint16_t(md::rd8(0x82CA + d2) + 0x80);
    G16(0x42B2 + off) = uint16_t(md::rd8(0x82EF + d2) + 0x80);
}

static void LevelSprite(int off, int d2, U8 level, uint16_t base, int tile_off) {
    SpotPos(off, d2);
    int lvl = level;
    G16(tile_off) = uint16_t((md::rd8(0x83CE + lvl) << 8) + lvl * 16 + base);
}

// A weapon's charges: four sprites of pips (two per sprite); sprites =
// the first entry's address.
static void Pips(uint32_t sprites, int lvl_index, int d2) { // 0x812E
    int d3 = G8(0x396E + lvl_index);
    int x = md::rd8(0x82CA + d2) + 0x81, y = md::rd8(0x82EF + d2) + 0x99;
    uint32_t a = sprites;
    for (int i = 0; i < 3; i++, a += 8, x += 6) {
        md::wr16(a + 6, uint16_t(x));
        md::wr16(a, uint16_t(y));
        int d0 = 0;
        if (d3) {
            d0 = 1;
            if (--d3) {
                d0 = 2;
                d3--;
            }
        }
        md::wr16(a + 4, uint16_t(d0 + 0x5E0));
    }
    md::wr16(a + 6, uint16_t(x));
    md::wr16(a, uint16_t(y));
    md::wr16(a + 4, uint16_t(d3 + 0x5E3));
}

static void WeaponSprite(int off, int idx, int d2, int tile_off, uint32_t pips) { // 0x80A6..0x8100
    SpotPos(off, d2);
    G16(tile_off) = uint16_t(((md::rd8(0x83D2 + idx) << 8) | md::rd8(0x83DA + idx)) + 0x500);
    Pips(pips, idx, d2);
}

static void EquipSprites() { // 0x7F82
    int d2 = md::rd8(0x82BE + G8(0x50C9));
    SpotPos(0xA8, d2);
    for (;;) {
        d2++;
        int k = ItemAt(d2);
        if (k < 0) return;
        switch (k) {
        case 0: LevelSprite(0x70, d2, G8(0x399B), 0x400, 0x4326); break; // 0x7FE0
        case 1: LevelSprite(0x80, d2, G8(0x399C), 0x480, 0x4336); break; // 0x8008
        case 2: LevelSprite(0x78, d2, G8(0x399D), 0x440, 0x432E); break; // 0x8030
        case 3: LevelSprite(0x88, d2, G8(0x399E), 0x4C0, 0x433E); break; // 0x8058
        case 4: WeaponSprite(0x90, G8(0x3976), d2, 0x4346, GA(0x42B2)); break; // 0x80A6
        case 5: WeaponSprite(0x98, G8(0x3977), d2, 0x434E, GA(0x42B2 + 0x20)); break; // 0x80D2
        case 6: WeaponSprite(0xA0, G8(0x3978) + 6, d2, 0x4356, GA(0x42B2 + 0x40)); break; // 0x8100
        default: untranslated(md::rd32(0x7FBE + k * 4));
        }
    }
}

static void HideCursors() { // 0x81AA
    G16(0x4320) = 1;
    G16(0x4318) = 1;
}

static void ShowCursor() { // 0x81B8
    HideCursors();
    int idx = ItemIndex();
    int off = G8(0x531F) ? 0x60 : 0x68;
    G16(0x42B8 + off) = uint16_t(md::rd8(0x82CA + idx) + 0x80);
    G16(0x42B2 + off) = uint16_t(md::rd8(0x82EF + idx) + 0x80);
}

static void EquipMove(U8 key, uint32_t table) {
    if (!key) return;
    key = 0;
    int8_t to = int8_t(md::rd8(table + ItemIndex()));
    if (to < 0) return;
    G8(0x531F) = uint8_t(to);
    G8(0x395B) = uint8_t(G8(0x395B) + 1);
    G8(0x531D) = 0;
}

static void EquipInput() { // 0x81F8
    EquipMove(G8(0x3953), 0x8314);
    EquipMove(G8(0x3954), 0x8339);
    EquipMove(G8(0x3951), 0x835E);
    EquipMove(G8(0x3952), 0x8383);
    int b = CursorBlink();
    if (b == 2) HideCursors();
    else if (b == 1) ShowCursor();
}

void EquipVBlank() { // 0x829C
    RunCycles();
    FlushSpriteDma();
    if (G16(0x4220) != G16(0x4222)) {
        TextFlush();
        return;
    }
    ReadMenuKeys();
    CheckSequence(0x8432);
}

static void EquipLoad() { // 0x7AE4
    int p = G8(0x3937);
    G8(0x50C9) = G8(0x38FE + p);
    G8(0x50F5) = G8(0x3900 + p);
    G8(0x399B) = G8(0x50CA + p);
    G8(0x399D) = G8(0x50CE + p);
    G8(0x399C) = G8(0x50D2 + p);
    G8(0x399E) = G8(0x50D6 + p);
    FetchPlayer(p);
}

static void EquipPalette() { // 0x7B2C
    ResLoad(0x23, GA(0x6938));
    uint32_t src = GA(0x6938) + md::rd8(0x7B5A + G8(0x50F5));
    for (int i = 0; i < 8; i++) G32(0x64E8 + i * 4) = md::rd32(src + i * 4);
}

static void EquipCheat() { // 0x7AC0
    if (G16(0x3A22) || !G16(0x3A20)) return;
    G16(0x3A22) = 1;
    PlaySfx(0xFF);
    PlaySfx(2);
}

// The unpacked size of a resource (its first word, little endian).
static uint16_t ResUnpackedSize(uint16_t id) { // 0xE66
    uint32_t a = ResPtr(id);
    return uint16_t(md::rd8(a + 1) << 8 | md::rd8(a));
}

void EquipShop() { // 0x79C8
    CancelSpriteDma();
    ResetScreenState();
    EquipLoad();
    uint16_t car = G8(0x50C9);
    LoadPicture(uint16_t(car + 0x29), 0x1F, 0x20);
    ResToVram(uint16_t(car + 0x24), uint16_t(G16(0x4CB8) + ResUnpackedSize(0x1F)));
    RunLoadList(4);
    LoadSpriteSet(4);
    if (!G8(0x39D1)) {
        PrintString(0x1F, 0xD, 2);
        PrintMoney(0x14, 2);
    }
    PrintString(0x5C, 0xD, 4);
    TextFlushAll();
    EquipPalette();
    StartCycle(0);
    EquipSprites();
    RequestSpriteDma();
    FlushSpriteDma();
    vbl_mode = 4;
    FadeIn();
    ClearMenuKeys();
    for (;;) {
        EquipCheat();
        EquipInput();
        EquipSprites();
        if (G8(0x395B)) {
            MenuMoveSound();
            EquipInfo();
        }
        RequestSpriteDma();
        while (G8(0x3915)) host::frame();
        if (host::escape()) G8(0x531F) = 0, G8(0x394E) = 1; // port: Esc = EXIT
        if (!G8(0x394E)) continue;
        G8(0x394E) = 0;
        if (G8(0x531F)) {
            EquipBuy();
            continue;
        }
        PlaySfx2();
        FadeOut();
        vbl_mode = 0;
        TextScreenLayout();
        return;
    }
}

} // namespace game
