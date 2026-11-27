// The cars in the race view: their sprites (4 per car, 2 x 2 of 24 px)
// in both views' sprite lists, positions from the world, turning frames
// drawn into the car buffers, the wheel colour cycles.
#include "game.hpp"

#include "../display.hpp"

namespace game {

void CarSpritesSetup() { // 0x5E36
    G16(0x4DDE) = 0x88;
    G16(0x4DE0) = 0x88;
    G16(0x4DE6) = 0x88;
    G16(0x4DE8) = 0x88;
    G16(0x4DE4) = 0x9E;
    G16(0x4DEC) = 0x9E;
    uint16_t y = G16(0x394C) ? 0x64 : 0x2C;
    G16(0x4DE2) = y;
    G16(0x4DEA) = y;
    G16(0x4DDC) = y;
    G16(0x41C0) = 0;
    G16(0x41C2) = 0;
    G16(0x4CB2) = 0;
    for (int i = 0; i < 4; i++) SetCarPalette(0, i);
    for (int car = 3; car >= 0; car--) {
        uint8_t k = G8(0x4F4E + car);
        G8(0x4E18 + car) = md::rd8(0x69D5 + k);
        G8(0x4E20 + car) = md::rd8(0x69F5 + k);
        G8(0x4E1C + car) = 0xFF;
    }
    for (int i = 0; i < 16; i++)
        for (int list = 0; list < 4; list++) G8(0x442C + list * 0x280 + i * 8) = 0xA;
}

// Car sprite x of car `car` (0-3) at sprite slot k (its 4 sprites from
// 0x4430 + d4 + k * 8) in both lists; mirrored cars swap the columns.
static void CarSpriteX(int car, int d2, uint16_t d4) { // 0x5FC4
    bool flip = G8(0x4E20 + car);
    uint16_t off = G8(0x4E34 + car);
    for (int view = 0; view < 2; view++) {
        uint16_t x = uint16_t(off + G16((view ? 0x4E08 : 0x4DF8) + car * 2) + 0x80);
        uint32_t a = GA(view ? 0x4930 : 0x4430) + d4 + d2;
        md::wr16(a + (flip ? 8 : 0), x);
        md::wr16(a + (flip ? 0x18 : 0x10), x);
        x = uint16_t(x + 0x18);
        md::wr16(a + (flip ? 0 : 8), x);
        md::wr16(a + (flip ? 0x10 : 0x18), x);
    }
}

static void CarSpriteY(int car, int d2, uint16_t d4) { // 0x6094
    for (int view = 0; view < 2; view++) {
        uint16_t y = uint16_t(G16((view ? 0x4E10 : 0x4E00) + car * 2) + 0x80);
        uint32_t a = GA(view ? 0x492A : 0x442A) + d4 + d2;
        md::wr16(a, y);
        md::wr16(a + 8, y);
        md::wr16(a + 0x10, uint16_t(y + 0x18));
        md::wr16(a + 0x18, uint16_t(y + 0x18));
    }
}

static void CarSpriteTiles(int car, int d2, uint16_t d4) { // 0x60E6
    uint16_t t = uint16_t(md::rd16(0x6A86 + car * 2) | md::rd16(0x6A92 + car * 2));
    if (G8(0x4E20 + car)) t |= 0x800;
    uint32_t a1 = GA(0x442E) + d4 + d2, a2 = GA(0x492E) + d4 + d2;
    for (int k = 0; k < 4; k++, t = uint16_t(t + 9)) {
        md::wr16(a1 + k * 8, t);
        md::wr16(a2 + k * 8, t);
    }
}

static void CarSprites(int car, int& d2) { // 0x5F92
    G8(0x4E24 + car) = uint8_t(d2);
    int off = d2 * 8;
    uint16_t d4 = md::rd16(0x6AB6 + G16(0x4CB2));
    CarSpriteX(car, off, d4);
    CarSpriteY(car, off, d4);
    CarSpriteTiles(car, off, d4);
    d2 += 4;
}

// The cars' sprites in depth order (lower on screen first).
void SortCarSprites() { // 0x5EF4
    G16(0x4214) = 0;
    G16(0x4216) = 1;
    G16(0x4218) = 2;
    G16(0x421A) = 3;
    G16(0x3A54) = G16(0x423C);
    G16(0x3A56) = G16(0x4240);
    G16(0x3A58) = G16(0x4244);
    G16(0x3A5A) = G16(0x4248);
    do {
        G16(0x41F6) = 0;
        for (int i = 0; i < 6; i += 2) {
            int16_t a = int16_t(G16(0x3A54 + i)), b = int16_t(G16(0x3A56 + i));
            if (a >= b) continue;
            G16(0x3A56 + i) = uint16_t(a);
            G16(0x3A54 + i) = uint16_t(b);
            uint16_t t = G16(0x4216 + i);
            G16(0x4216 + i) = G16(0x4214 + i);
            G16(0x4214 + i) = t;
            G16(0x41F6) = 1;
        }
    } while (G16(0x41F6));
    int d2 = 0;
    for (int i = 0; i < 4; i++) CarSprites(G16(0x4214 + i * 2), d2);
}

// A free slot of the 24 objects (0x65AA words): carry clear when full.
bool FreeObjectSlot(int& slot) { // 0x6146
    if (G16(0x65A8) == 0x18) return false;
    int i = 0;
    while (G16(0x65AA + i)) i += 2;
    slot = i;
    return true;
}

// The offset from the car's position where an object of kind 0-3 starts
// (0x3A54 x, 0x3A56 y: sign-extended bytes halved).
void CarAim(int kind, int car) { // 0x56CC
    G16(0x3A54) = 0;
    G16(0x3A56) = 0;
    int f = G8(0x4E18 + car);
    if (kind == 3) {
        G8(0x3A55) = md::rd8(0x696A + f);
        G8(0x3A57) = md::rd8(0x6997 + f);
    } else if (kind == 1) {
        G8(0x3A55) = md::rd8(0x6910 + f);
        G8(0x3A57) = md::rd8(0x693D + f);
    } else if (kind == 0) {
        G8(0x3A55) = md::rd8(0x68B6 + f);
        G8(0x3A57) = md::rd8(0x68E3 + f);
    } else {
        G8(0x3A55) = 0x10;
        G8(0x3A57) = 0x1A;
    }
    if (G8(0x4E20 + car)) G8(0x3A55) = uint8_t(0x17 - G8(0x3A55) + 8);
    if (int8_t(G8(0x3A55)) < 0) G8(0x3A54) = 0xFF;
    if (int8_t(G8(0x3A57)) < 0) G8(0x3A56) = 0xFF;
    G16(0x3A54) = uint16_t(int16_t(G16(0x3A54)) >> 1);
    G16(0x3A56) = uint16_t(int16_t(G16(0x3A56)) >> 1);
}

// A skid mark (or dust) object behind the car.
void SkidMark(int kind, int car) { // 0x568A
    G8(0x4EA1) = uint8_t(car);
    if (G16(0x65A8) >= 0x13) return;
    int slot;
    FreeObjectSlot(slot);
    G16(0x6926) = uint16_t(slot);
    G16(0x6928) = uint16_t(slot * 2);
    CarAim(kind, car);
    G16(0x3A58) = 0;
    G16(0x3A5A) = 0;
    PlaceObject(car);
}

// The view's limits (screen x, y), wider by the port's race view margins.
static bool OutX(uint16_t x) { return int16_t(x) < -0x40 - display::race.ex || int16_t(x) >= 0x140 + display::race.ex; }
static bool OutY(uint16_t y, int top) { return int16_t(y) < top - display::race.ey || int16_t(y) >= 0xE0 + display::race.ey; }

// A car out of view: below the screen (and below the port's wider view).
uint16_t HiddenY() { return uint16_t(0xE0 + (display::race.ey ? display::race.ey + 0x40 : 0)); }

// The objects' screen position in view 1 (d3 x, d4 y; y 1 = hidden; x
// as far as computed); i = object * 2.
static void ObjectPos1(int i, uint16_t& x, uint16_t& y) { // 0x61F6
    int w = i * 2;
    uint16_t d4 = uint16_t((G32(0x669A + w) - G32(0x423C)) >> 16);
    d4 = uint16_t(d4 - G16(0x66FA + i) + G16(0x4DE2));
    if (OutY(d4, -0xF)) {
        y = 1;
        return;
    }
    d4 = uint16_t(d4 + 0x80);
    uint16_t d3 = uint16_t((G32(0x663A + w) - G32(0x4224)) >> 16);
    d3 = int16_t(d3) < 0 ? uint16_t((d3 << 1) | 0x8000) : uint16_t((d3 << 1) & 0x7FFF);
    d3 = uint16_t(d3 + G16(0x4DDE));
    if (OutX(d3)) {
        x = d3;
        y = 1;
        return;
    }
    x = uint16_t(d3 + 0x80);
    y = d4;
}

static void ObjectPos2(int i, uint16_t& x, uint16_t& y) { // 0x6264
    int w = i * 2;
    uint16_t d4 = uint16_t((G32(0x669A + w) - G32(0x4240)) >> 16);
    d4 = uint16_t(d4 - G16(0x66FA + i) + G16(0x4DE4));
    if (OutY(d4, 0x40)) {
        y = 1;
        return;
    }
    d4 = uint16_t(d4 + 0x80);
    uint16_t d3 = uint16_t((G32(0x663A + w) - G32(0x4228)) >> 16);
    d3 = int16_t(d3) < 0 ? uint16_t((d3 << 1) | 0x8000) : uint16_t((d3 << 1) & 0x7FFF);
    d3 = uint16_t(d3 + G16(0x4DE0));
    if (OutX(d3)) {
        x = d3;
        y = 1;
        return;
    }
    x = uint16_t(d3 + 0x80);
    y = d4;
}

// Note: on a hidden object the original leaves x (d3) as it was; callers
// keep the previous value, as here.
static void ObjectSprite(int i, int d2, uint16_t d3) { // 0x6184
    uint32_t a2 = GA(0x42B2), a3 = a2 + 0x500;
    if (!G16(0x65AA + i)) {
        md::wr16(a2 + d2, 1);
        md::wr16(a3 + d2, 1);
        return;
    }
    uint16_t sz = G16(0x68DA + i);
    md::wr8(a2 + d2 + 2, uint8_t(sz));
    md::wr8(a3 + d2 + 2, uint8_t(sz));
    uint16_t t = uint16_t(G16(0x687A + i) | G16(0x68AA + i));
    md::wr16(a2 + d2 + 4, t);
    md::wr16(a3 + d2 + 4, t);
    uint16_t x = d3, y = 0;
    ObjectPos1(i, x, y);
    md::wr16(a2 + d2 + 6, x);
    md::wr16(a2 + d2, y);
    ObjectPos2(i, x, y);
    md::wr16(a3 + d2 + 6, x);
    md::wr16(a3 + d2, y);
}

void ObjectSprites() { // 0x616A
    for (int k = 0, d2 = 0xB8; k < 24; k++, d2 += 8) ObjectSprite(k * 2, d2, uint16_t(23 - k));
}

// A car's turning frame d0 (0x480 bytes from 0xBF500) into buffer slot
// (0x6938 / 0x6DB8); remap: through the colour swap table 0x6ABE.
void DrawCarFrame(uint16_t frame, int remap, int slot) { // 0x6394
    uint32_t src = 0xBF500 + uint32_t(frame) * 0x480;
    uint32_t dst = GA(int16_t(md::rd16(0x6390 + slot * 2)));
    for (int i = 0; i < 0x480; i++) {
        uint8_t b = md::rd8(src + i);
        md::wr8(dst + i, remap ? md::rd8(0x6ABE + b) : b);
    }
}

void UploadCarTiles(uint32_t buf, uint16_t vram) { // 0x63E2
    SetDmaDesc(GA(0x77AC), vram, buf, 0x240);
    RunDma(GA(0x77AC));
}

// A car's new frame (direction changed): at most two redraws per frame.
static void CarFrame(int car) { // 0x631C
    int d2 = 0;
    if (G16(0x41C0)) {
        d2 = 2;
        if (G16(0x41C2)) return;
    }
    G16(0x41C0 + d2) = md::rd16(0x6A7A + car * 2);
    uint16_t f = G8(0x4E18 + car);
    G8(0x4E1C + car) = uint8_t(f);
    if (int8_t(f) >= 0x2D) f = uint16_t(uint8_t(f + 0xB4));
    else f = uint16_t(f + md::rd16(0x6A9E + G8(0x50C6 + car) * 2));
    DrawCarFrame(f, car & 1, d2 >> 1);
}

static void HideObject1(int w) { G16(0x4E00 + w) = HiddenY(); } // 0x63F8
static void HideObject2(int w) { G16(0x4E10 + w) = HiddenY(); } // 0x6404

// Screen positions of car/object d0 (0-5) in both views.
static void CarScreenPos(int d1) { // 0x6410
    int d3 = d1 * 2, d2 = d1 * 4;
    if (d1 < 4) {
        if (G8(0x4F5A + d1)) {
            G16(0x4E10 + d3) = 5;
            HideObject1(d3);
            return;
        }
        if (!G8(0x519E + d1) && !G8(0x4F94 + d1)) return;
    } else if (!G8(0x519E + d1)) {
        return;
    }
    int8_t lift = int8_t(G8(0x4D46 + d1));
    uint16_t y = uint16_t(((G32(0x423C + d2) - G32(0x423C)) >> 16) - lift + G16(0x4DE2));
    if (OutY(y, -0x2F)) {
        HideObject1(d3);
    } else {
        G16(0x4E00 + d3) = y;
        uint16_t x = uint16_t((((G32(0x4224 + d2) - G32(0x4224)) >> 16) << 1) + G16(0x4DDE));
        if (OutX(x)) HideObject1(d3);
        else G16(0x4DF8 + d3) = x;
    }
    y = uint16_t(((G32(0x423C + d2) - G32(0x4240)) >> 16) - lift + G16(0x4DE4));
    if (OutY(y, 0x40)) y = 1;
    G16(0x4E10 + d3) = y;
    uint16_t x = uint16_t((((G32(0x4224 + d2) - G32(0x4228)) >> 16) << 1) + G16(0x4DE0));
    if (OutX(x)) {
        HideObject2(d3);
        return;
    }
    G16(0x4E08 + d3) = x;
}

static void CarUpdate(int car) { // 0x62FE
    G8(0x4EA1) = uint8_t(car);
    if (G8(0x4E1C + car) != G8(0x4E18 + car)) CarFrame(car);
    CarScreenPos(car);
}

void CarsUpdate() { // 0x62D2
    for (int car = 0; car < 4; car++) CarUpdate(car);
    G8(0x4EA1) = 4;
    CarScreenPos(4);
    G8(0x4EA1) = 5;
    CarScreenPos(5);
}

// The wheels' turning: two colours swapped as the car rolls.
static void WheelStep(int car) { // 0x6552
    if (!G8(0x519E + car)) return;
    int w = car * 2;
    int16_t v = int8_t(G8(0x41DE + car));
    if (v < 0) v = int16_t(-v);
    int16_t acc = int16_t(v + G16(0x50BE + w));
    G16(0x50BE + w) = uint16_t(acc);
    if (acc < 0x10) return;
    G16(0x50BE + w) = 0;
    uint16_t t = G16(0x50AE + w);
    G16(0x50AE + w) = G16(0x50A6 + w);
    G16(0x50A6 + w) = t;
    uint16_t p = md::rd16(0x65BE + w);
    G16(0x64A8 + p) = G16(0x50A6 + w);
    G16(0x64A8 + p + 2) = G16(0x50A6 + w + 8);
}

void WheelCycle() { // 0x653E
    for (int car = 0; car < 4; car++) WheelStep(car);
}

void WheelCycleSetup() { // 0x65C6
    for (int k = 0; k < 2; k++) {
        uint16_t v = md::rd16(0x6AAA + k * 2);
        for (int i = 0; i < 4; i++) G16(0x50A6 + k * 8 + i * 2) = v;
    }
    for (int i = 0; i < 4; i++) G16(0x50BE + i * 2) = 0xF;
}

} // namespace game
