#include "display.hpp"

#include "md/mem.hpp"

#include <algorithm>
#include <vector>
#include <cstring>

namespace display {

uint8_t vram[0x10000];
uint16_t cram[64];
uint16_t vsram[40];
Config cfg;
Race race;
void (*hint)() = nullptr;

void reset() {
    std::memset(vram, 0, sizeof vram);
    std::memset(cram, 0, sizeof cram);
    std::memset(vsram, 0, sizeof vsram);
    cfg = Config{};
}

void reg(uint16_t w) {
    int v = w & 0xFF;
    switch ((w >> 8) & 0x1F) {
    case 0: cfg.hint = v & 0x10; break;
    case 1: cfg.enabled = v & 0x40; break;
    case 2: cfg.plane_a = uint16_t((v & 0x38) << 10); break;
    case 3: cfg.window = uint16_t((v & 0x3E) << 10); break;
    case 4: cfg.plane_b = uint16_t((v & 7) << 13); break;
    case 5: cfg.sprites = uint16_t((v & 0x7F) << 9); break;
    case 7: cfg.backdrop = v & 0x3F; break;
    case 0xA: cfg.hint_line = v; break;
    case 0xB:
        cfg.hmode = v & 3;
        cfg.vcolumns = v & 4;
        break;
    case 0xC:
        cfg.width = v & 0x81 ? 320 : 256;
        cfg.shadow = v & 8;
        break;
    case 0xD: cfg.hscroll = uint16_t((v & 0x3F) << 10); break;
    case 0xF: cfg.autoinc = v; break;
    case 0x10: {
        static const int size[4] = {32, 64, 32, 128};
        cfg.plane_w = size[v & 3];
        cfg.plane_h = size[(v >> 4) & 3];
        break;
    }
    case 0x11: cfg.win_h = uint8_t(v); break;
    case 0x12: cfg.win_v = uint8_t(v); break;
    default: break;
    }
}

void vram_w16(uint16_t a, uint16_t v) {
    a &= 0xFFFE;
    vram[a] = uint8_t(v >> 8);
    vram[a + 1] = uint8_t(v);
}

uint16_t vram_r16(uint16_t a) {
    a &= 0xFFFE;
    return uint16_t(vram[a] << 8 | vram[a + 1]);
}

void vram_copy(uint16_t dest, const uint8_t* src, uint32_t bytes, int step) {
    for (uint32_t i = 0; i + 1 < bytes; i += 2) {
        vram_w16(dest, uint16_t(src[i] << 8 | src[i + 1]));
        dest = uint16_t(dest + step);
    }
}

// The fill writes the word once, then its high byte at each following step.
void vram_fill(uint16_t dest, uint16_t v, uint32_t bytes, int step) {
    vram_w16(dest, v);
    for (uint32_t i = 0; i < bytes; i++) {
        vram[dest ^ 1] = uint8_t(v >> 8);
        dest = uint16_t(dest + step);
    }
}

void vram_move(uint16_t dest, uint16_t src, uint32_t bytes, int step) {
    for (uint32_t i = 0; i < bytes; i++) {
        vram[dest ^ 1] = vram[src ^ 1];
        src = uint16_t(src + 1);
        dest = uint16_t(dest + step);
    }
}

void cram_w16(int i, uint16_t v) { cram[i & 63] = v & 0xEEE; }
void vsram_w16(int i, uint16_t v) {
    if (i >= 0 && i < 40) vsram[i] = v & 0x7FF;
}

uint32_t color(uint16_t c) {
    static const uint8_t lv[8] = {0, 0x34, 0x57, 0x74, 0x90, 0xAC, 0xCE, 0xFF};
    return 0xFF000000u | uint32_t(lv[(c >> 1) & 7]) << 16 | uint32_t(lv[(c >> 5) & 7]) << 8 | lv[(c >> 9) & 7];
}

namespace {

constexpr int H = 224;

// Pixel of a tile entry at (x, y) inside its 8x8 cell: 0 transparent, else
// palette line * 16 + colour.
inline int tile_pixel(uint16_t e, int x, int y) {
    if (e & 0x0800) x = 7 - x;
    if (e & 0x1000) y = 7 - y;
    uint8_t b = vram[((e & 0x7FF) * 32 + y * 4 + (x >> 1)) & 0xFFFF];
    int c = x & 1 ? b & 15 : b >> 4;
    return c ? ((e >> 13) & 3) * 16 + c : 0;
}

// One scanline of a scrolled plane: colour (bits 0-5) | priority (bit 6).
void plane_line(uint8_t* out, uint16_t nt, int line, bool is_a, int w) {
    int pw = cfg.plane_w, ph = cfg.plane_h;
    uint16_t hs_addr = cfg.hscroll;
    if (cfg.hmode == 2) hs_addr = uint16_t(hs_addr + (line & ~7) * 4);
    else if (cfg.hmode == 3) hs_addr = uint16_t(hs_addr + line * 4);
    int hs = vram_r16(uint16_t(hs_addr + (is_a ? 0 : 2))) & 0x3FF;
    for (int x = 0; x < w; x++) {
        int vs;
        if (cfg.vcolumns) vs = vsram[((x >> 4) * 2 + (is_a ? 0 : 1)) % 40];
        else vs = vsram[is_a ? 0 : 1];
        int px = (x - hs) & (pw * 8 - 1);
        int py = (line + vs) & (ph * 8 - 1);
        uint16_t e = vram_r16(uint16_t(nt + ((py >> 3) * pw + (px >> 3)) * 2));
        int c = tile_pixel(e, px & 7, py & 7);
        out[x] = uint8_t(c | (e & 0x8000 ? 0x40 : 0));
    }
}

bool in_window(int line, int x) {
    int wx = (cfg.win_h & 0x1F) * 16, wy = (cfg.win_v & 0x1F) * 8;
    bool in_x = (cfg.win_h & 0x80) ? x >= wx : x < wx;
    bool in_y = (cfg.win_v & 0x80) ? line >= wy : line < wy;
    return in_x || in_y;
}

} // namespace

void compose(uint32_t* out, int pitch) {
    int w = cfg.width;
    uint32_t cmap[64];
    for (int i = 0; i < 64; i++) cmap[i] = color(cram[i]);
    if (!cfg.enabled) {
        for (int y = 0; y < H; y++) std::fill(out + y * pitch, out + y * pitch + w, cmap[cfg.backdrop & 63]);
        return;
    }
    static uint8_t a[320], b[320], s[320];
    int max_sprites = w == 320 ? 80 : 64, line_sprites = w == 320 ? 20 : 16, line_px = w;
    if (cfg.hint && hint) hint();
    for (int line = 0; line < H; line++) {
        if (cfg.hint && hint && line == cfg.hint_line + 1) hint();
        plane_line(b, cfg.plane_b, line, false, w);
        plane_line(a, cfg.plane_a, line, true, w);
        int wn = w == 320 ? 64 : 32;
        uint16_t wbase = w == 320 ? cfg.window & 0xF000 : cfg.window & 0xF800;
        for (int x = 0; x < w; x++) {
            if (!in_window(line, x)) continue;
            uint16_t e = vram_r16(uint16_t(wbase + ((line >> 3) * wn + (x >> 3)) * 2));
            a[x] = uint8_t(tile_pixel(e, x & 7, line & 7) | (e & 0x8000 ? 0x40 : 0));
        }
        // Sprites in link order; the first opaque pixel wins.
        std::memset(s, 0, sizeof s);
        int link = 0, count = 0, n_on_line = 0, px_on_line = 0;
        bool seen_nonzero_x = false, masked = false;
        do {
            uint16_t base = uint16_t(cfg.sprites + link * 8);
            int y = (vram_r16(base) & 0x3FF) - 128;
            int size = vram[base + 2], next = vram[base + 3] & 0x7F;
            uint16_t e = vram_r16(uint16_t(base + 4));
            int rx = vram_r16(uint16_t(base + 6)) & 0x1FF, x0 = rx - 128;
            int sw = ((size >> 2) & 3) + 1, sh = (size & 3) + 1;
            if (line >= y && line < y + sh * 8) {
                if (++n_on_line > line_sprites) break;
                if (rx == 0) {
                    if (seen_nonzero_x) masked = true;
                } else {
                    seen_nonzero_x = true;
                }
                int ty = line - y;
                if (e & 0x1000) ty = sh * 8 - 1 - ty;
                for (int cx = 0; cx < sw * 8; cx++) {
                    if (px_on_line++ >= line_px) break;
                    if (masked) continue;
                    int x = x0 + cx;
                    if (x < 0 || x >= w || (s[x] & 63)) continue;
                    int tx = e & 0x0800 ? sw * 8 - 1 - cx : cx;
                    uint16_t te = uint16_t((e & 0xE000) | ((e + (tx >> 3) * sh + (ty >> 3)) & 0x7FF));
                    int c = tile_pixel(te, tx & 7, ty & 7);
                    if (c) s[x] = uint8_t(c | (e & 0x8000 ? 0x40 : 0));
                }
            }
            link = next;
        } while (link && ++count < max_sprites);
        uint32_t* o = out + line * pitch;
        for (int x = 0; x < w; x++) {
            int c = cfg.backdrop & 63;
            int layers[3] = {b[x], a[x], s[x]};
            for (int pri = 0; pri < 2; pri++)
                for (int l : layers)
                    if ((l & 63) && ((l >> 6) & 1) == pri) c = l & 63;
            o[x] = cmap[c];
        }
    }
}

namespace {

void scaled(uint32_t* out, int w, int h) {
    static uint32_t frame[320 * H];
    compose(frame, 320);
    int cw = cfg.width, k = std::max(1, std::min(w / cw, h / H));
    int ox = (w - cw * k) / 2, oy = (h - H * k) / 2;
    std::fill(out, out + w * h, 0xFF000000u);
    for (int y = 0; y < H * k; y++) {
        if (oy + y < 0 || oy + y >= h) continue;
        const uint32_t* src = frame + (y / k) * 320;
        uint32_t* dst = out + (oy + y) * w;
        for (int x = 0; x < cw * k; x++)
            if (ox + x >= 0 && ox + x < w) dst[ox + x] = src[x / k];
    }
}

// One race view: the original screen's lines [top, bottom) at 1x into the
// canvas (rows pitch apart) rectangle at (ox, oy) of w x vh, centred; both
// planes from the maps, then the view's sprites (no line limits), the HUD at
// the view's corners.
void race_view(uint32_t* out, int pitch, const uint32_t* cmap, const Race::View& v, const uint8_t* sat, int top,
               int bottom, int ox, int oy, int w, int vh) {
    auto rd16 = [sat](int a) { return uint16_t(sat[a] << 8 | sat[a + 1]); };
    int ex = (w - 320) / 2, ey = (vh - (bottom - top)) / 2;
    std::vector<uint8_t> a(size_t(w) * vh), b(size_t(w) * vh), s(size_t(w) * vh, 0);
    for (int layer = 0; layer < 2; layer++) {
        uint8_t* p = layer ? b.data() : a.data();
        for (int y = 0; y < vh; y++) {
            int my = v.cam_y + top - ey + y;
            for (int x = 0; x < w;) {
                int mx = v.cam_x - ex + x;
                uint16_t e = race.cell(layer, mx >> 3, my >> 3);
                int n = 8 - (mx & 7);
                for (int i = 0; i < n && x < w; i++, x++, mx++) {
                    int c = tile_pixel(e, mx & 7, my & 7);
                    p[y * w + x] = uint8_t(c | (e & 0x8000 ? 0x40 : 0));
                }
            }
        }
    }
    // Sprites in link order; the first opaque pixel wins. y or x 1: parked.
    int link = 0, count = 0;
    do {
        int base = link * 8;
        uint16_t ry = rd16(base), rx = rd16(base + 6);
        int size = sat[base + 2], next = sat[base + 3] & 0x7F;
        uint16_t e = rd16(base + 4);
        int sw = ((size >> 2) & 3) + 1, sh = (size & 3) + 1;
        if (ry > 1 && rx > 1) {
            int y0 = int16_t(ry) - 128 - top + ey, x0 = int16_t(rx) - 128 + ex;
            if (link >= race.hud_first && link <= race.hud_last) {
                y0 = (ry & 0x3FF) - 128 - top, x0 = (rx & 0x1FF) - 128;
                if (link >= race.hud_split) y0 += 2 * ey, x0 += 2 * ex;
            }
            for (int ty = 0; ty < sh * 8; ty++) {
                int y = y0 + ty;
                if (y < 0 || y >= vh) continue;
                int fy = e & 0x1000 ? sh * 8 - 1 - ty : ty;
                for (int cx = 0; cx < sw * 8; cx++) {
                    int x = x0 + cx;
                    if (x < 0 || x >= w || (s[y * w + x] & 63)) continue;
                    int tx = e & 0x0800 ? sw * 8 - 1 - cx : cx;
                    uint16_t te = uint16_t((e & 0xE000) | ((e + (tx >> 3) * sh + (fy >> 3)) & 0x7FF));
                    int c = tile_pixel(te, tx & 7, fy & 7);
                    if (c) s[y * w + x] = uint8_t(c | (e & 0x8000 ? 0x40 : 0));
                }
            }
        }
        link = next;
    } while (link && ++count < 80);
    for (int i = 0; i < w * vh; i++) {
        int c = cfg.backdrop & 63;
        int layers[3] = {b[i], a[i], s[i]};
        for (int pri = 0; pri < 2; pri++)
            for (int l : layers)
                if ((l & 63) && ((l >> 6) & 1) == pri) c = l & 63;
        out[size_t(oy + i / w) * pitch + ox + i % w] = cmap[c];
    }
}

// The last two race game frames; renders since the newest, renders between them.
struct Snap {
    Race r;
    uint8_t sat[2][80 * 8];
};
Snap snap[2];
int snaps = 0, since = 0, period = 3;

// Larger steps (a respawn, a reused slot, the camera jumping) are not
// interpolated.
constexpr int kMaxStep = 48;

int lerp(int a, int b, float t) { return a + int(float(b - a) * t + (b > a ? 0.5f : -0.5f)); }

bool near(int dx, int dy) { return std::abs(dx) <= kMaxStep && std::abs(dy) <= kMaxStep; }

uint16_t word(const uint8_t* p) { return uint16_t(p[0] << 8 | p[1]); }

void set_word(uint8_t* p, int v) {
    p[0] = uint8_t(v >> 8);
    p[1] = uint8_t(v);
}

// View vi between the snapshots at t (0 the previous, 1 the newest): the
// camera, the cars' sprites by their cars' moves, the other sprites by
// their slots' (the HUD stays).
void tween(int vi, float t, Race::View& v, uint8_t* sat) {
    const Snap &a = snap[0], &b = snap[1];
    const Race::View &va = a.r.view[vi], &vb = b.r.view[vi];
    v = vb;
    std::memcpy(sat, b.sat[vi], sizeof b.sat[vi]);
    if (near(vb.cam_x - va.cam_x, vb.cam_y - va.cam_y)) {
        v.cam_x = lerp(va.cam_x, vb.cam_x, t);
        v.cam_y = lerp(va.cam_y, vb.cam_y, t);
    }
    for (int i = 0; i < 80; i++) {
        if (i >= b.r.hud_first && i <= b.r.hud_last) continue;
        uint8_t* s = sat + i * 8;
        int y = int16_t(word(s)), x = int16_t(word(s + 6));
        if (y <= 1 || x <= 1) continue;
        int from = i, dx = 0, dy = 0;
        bool car = false;
        for (int c = 0; c < 4; c++)
            if (i >= b.r.car_slot[c] && i < b.r.car_slot[c] + 4) {
                from = a.r.car_slot[c] + i - b.r.car_slot[c];
                dx = vb.car_x[c] - va.car_x[c];
                dy = vb.car_y[c] - va.car_y[c];
                car = true;
            }
        if (from < 0 || from >= 80) continue;
        const uint8_t* p = a.sat[vi] + from * 8;
        int py = int16_t(word(p)), px = int16_t(word(p + 6));
        if (py <= 1 || px <= 1) continue;
        if (!car) {
            dx = x - px;
            dy = y - py;
        }
        if (!near(dx, dy)) continue;
        set_word(s, lerp(y - dy, y, t));
        set_word(s + 6, lerp(x - dx, x, t));
    }
}

} // namespace

void race_snapshot() {
    snap[0] = snap[1];
    snap[1].r = race;
    for (int v = 0; v < 2; v++)
        for (int i = 0; i < 80 * 8; i++) snap[1].sat[v][i] = md::rd8(race.view[v].sat + uint32_t(i));
    period = since;
    since = 0;
    snaps = period >= 1 && period <= 4 ? std::min(snaps + 1, 2) : 1;
}

void render(uint32_t* out, int w, int h) {
    int step = since++;
    bool side = race.views == 2 && race.side && !(w == 320 && h == H);
    race.ex = ((side ? w / 2 : w) - 320) / 2;
    race.ey = race.views == 2 ? ((side ? h : h / 2) - race.split) / 2 : (h - H) / 2;
    if (!race.on || !cfg.enabled || !race.cell || (w == 320 && h == H)) return scaled(out, w, h);
    uint32_t cmap[64];
    for (int i = 0; i < 64; i++) cmap[i] = color(cram[i]);
    // Between the last two game frames while they come in step; else as is.
    Race::View v[2];
    uint8_t sat[2][80 * 8];
    for (int i = 0; i < race.views; i++) {
        if (snaps == 2 && step < period) {
            tween(i, float(step + 1) / float(period), v[i], sat[i]);
        } else {
            v[i] = race.view[i];
            for (int k = 0; k < 80 * 8; k++) sat[i][k] = md::rd8(race.view[i].sat + uint32_t(k));
        }
    }
    if (side) {
        race_view(out, w, cmap, v[0], sat[0], 0, race.split, 0, 0, w / 2, h);
        race_view(out, w, cmap, v[1], sat[1], race.split, H, w / 2, 0, w - w / 2, h);
    } else if (race.views == 2) {
        race_view(out, w, cmap, v[0], sat[0], 0, race.split, 0, 0, w, h / 2);
        race_view(out, w, cmap, v[1], sat[1], race.split, H, 0, h / 2, w, h - h / 2);
    } else {
        race_view(out, w, cmap, v[0], sat[0], 0, H, 0, 0, w, h);
    }
}

} // namespace display
