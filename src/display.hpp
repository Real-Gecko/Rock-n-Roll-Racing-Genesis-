// Native 2D display: the tile and map memory the game draws into, palette,
// scroll tables and the screen settings, composed into a frame by the host.
//
// This stands in for the Mega Drive VDP without emulating it: there are no
// ports, registers or command words. The game's DMA queue and its direct
// writes become calls to the copy/fill functions below, and its register
// writes become the setters. Memory keeps the console's layout (tiles,
// nametables and the sprite table at the same VRAM addresses) so the
// translated code's addresses stay valid.
#pragma once

#include <cstdint>

namespace display {

extern uint8_t vram[0x10000];
extern uint16_t cram[64];
extern uint16_t vsram[40];

struct Config {
    bool enabled = false;      // display on (blanked when off)
    uint16_t plane_a = 0xE000; // nametable addresses
    uint16_t plane_b = 0xC000;
    uint16_t window = 0x6000;
    uint16_t sprites = 0xF000; // sprite attribute table
    uint16_t hscroll = 0xF400; // horizontal scroll table
    int plane_w = 64, plane_h = 32; // plane size in cells
    int hmode = 0;             // 0 whole screen, 2 per 8 lines, 3 per line
    bool vcolumns = false;     // vertical scroll per 2-cell column
    int width = 320;           // 320 or 256
    uint8_t win_h = 0, win_v = 0; // window position (VDP register values)
    int backdrop = 0;          // palette index of the backdrop
    int autoinc = 2;           // address step of the copy/fill functions
    bool hint = false;         // line interrupt enabled
    int hint_line = 0xFF;      // its counter
    bool shadow = false;       // shadow/highlight mode
};
extern Config cfg;

void reset();

// The line interrupt's handler (set by the game): run by compose at the
// frame's start (the one left pending from VBlank) and on line
// hint_line + 1, while cfg.hint is on.
extern void (*hint)();
// A VDP register write as the game issues it (0x8000 | reg << 8 | value):
// sets the matching cfg field.
void reg(uint16_t w);

// Video memory writes (what the game's DMA and data port writes did).
void vram_w16(uint16_t a, uint16_t v);
uint16_t vram_r16(uint16_t a);
void vram_copy(uint16_t dest, const uint8_t* src, uint32_t bytes, int step = 2);
void vram_fill(uint16_t dest, uint16_t v, uint32_t bytes, int step = 1);
void vram_move(uint16_t dest, uint16_t src, uint32_t bytes, int step = 1);
void cram_w16(int i, uint16_t v); // i = colour index 0-63
void vsram_w16(int i, uint16_t v); // i = word index 0-39

// Composes the frame: width cfg.width x 224, ARGB8888, rows pitch apart.
void compose(uint32_t* out, int pitch);

// The race view, kept by the game each race frame: drawn at its own pixel
// size around the original 320 x 224 view (ex / ey pixels more on each
// side), straight from the track maps instead of the planes.
struct Race {
    bool on = false;
    int views = 1;                     // 2: split screen, the bottom view from line `split`
    int split = 224;
    bool side = true;                  // split screen: views side by side (else one above the other)
    struct View {
        int cam_x = 0, cam_y = 0;      // map pixel at the original screen's line 0, column 0
        uint32_t sat = 0;              // the view's sprite table in RAM
        int car_x[4] = {}, car_y[4] = {}; // the cars' screen positions
    } view[2];
    int car_slot[4] = {};              // each car's first of its 4 sprite slots
    uint16_t (*cell)(int layer, int cx, int cy) = nullptr; // plane entry at map cell (layer 0 A, 1 B)
    int hud_first = 0, hud_last = -1;  // the HUD's sprite slots: kept at the view's corners
    int hud_split = 0;                 // HUD slots from here: the bottom right
    int ex = 0, ey = 0;                // set by render: the extra pixels around a view
};
extern Race race;

// A new race game frame is complete (race and its sprite tables): the
// race view is drawn between the last two, a step per VBlank.
void race_snapshot();

// The picture for a w x h canvas (ARGB8888, pitch w): the screens at the
// largest whole scale that fits, centred; the race view filling it.
void render(uint32_t* out, int w, int h);
uint32_t color(uint16_t c);

} // namespace display
