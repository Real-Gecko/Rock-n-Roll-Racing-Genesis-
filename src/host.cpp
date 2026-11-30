#include "host.hpp"

#include "assets.hpp"
#include "audio.hpp"
#include "display.hpp"
#include "md/mem.hpp"

#include <SDL3/SDL.h>
#include <rl_achievements.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <vector>

namespace host {

Options opt;
uint32_t frame_count = 0;

static const char* kTitle = "Rock n' Roll Racing";
static void (*vblank_handler)() = nullptr;
static SDL_Window* window = nullptr;
static SDL_Renderer* renderer = nullptr;
static SDL_Texture* texture = nullptr;
static SDL_Gamepad* gamepads[2] = {};
static int cw = 0, ch = 0; // the picture (canvas) size
static std::vector<uint32_t> pixels;
static uint64_t next_tick = 0;
static uint16_t plan_held[2] = {};
static bool typing = false;
static bool enter_used = false; // Enter typed: not Start until released
static std::string typed_keys;
static bool esc_pressed = false;

enum : uint16_t { UP = 1, DOWN = 2, LEFT = 4, RIGHT = 8, B = 16, C = 32, A = 64, START = 128, X = 256 };

struct PlanStep {
    std::string cmd, arg;
};
static std::multimap<uint32_t, PlanStep> plan;

// "P1 Up" etc.: player index and button bit.
static bool plan_button(const std::string& name, int* player, uint16_t* bit) {
    static const std::map<std::string, uint16_t> names = {
        {"Up", UP}, {"Down", DOWN}, {"Left", LEFT}, {"Right", RIGHT},
        {"A", A},   {"B", B},       {"C", C},       {"Start", START}, {"X", X},
    };
    if (name.size() < 4 || name[0] != 'P' || (name[1] != '1' && name[1] != '2')) return false;
    auto it = names.find(name.substr(3));
    if (it == names.end()) return false;
    *player = name[1] - '1';
    *bit = it->second;
    return true;
}

static void quit() {
    audio::shutdown();
    SDL_Quit();
    std::exit(0);
}

void fatal(const char* msg) {
    std::fprintf(stderr, "%s\n", msg);
    if (!opt.headless) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, kTitle, msg, window);
    audio::shutdown();
    SDL_Quit();
    std::exit(2);
}

static void save_snap(const std::string& path) {
    if (SDL_Surface* s = SDL_CreateSurfaceFrom(cw, ch, SDL_PIXELFORMAT_XRGB8888, pixels.data(), cw * 4)) {
        SDL_SavePNG(s, path.c_str());
        SDL_DestroySurface(s);
    }
}

// The frame's plan steps: the snaps after the picture is drawn (snaps), the
// rest before, so dumps hold the state right after the VBlank handler (the
// line interrupt runs while drawing), as m68k's md_compare.py expects.
static void run_plan(bool snaps) {
    auto range = plan.equal_range(frame_count);
    for (auto it = range.first; it != range.second; ++it) {
        const PlanStep& s = it->second;
        int p;
        uint16_t bit;
        if ((s.cmd == "snap") != snaps) continue;
        if (s.cmd == "press" && plan_button(s.arg, &p, &bit)) plan_held[p] |= bit;
        else if (s.cmd == "release" && plan_button(s.arg, &p, &bit)) plan_held[p] &= uint16_t(~bit);
        else if (s.cmd == "snap") save_snap(s.arg);
        else if (s.cmd == "ram") {
            std::ofstream f(s.arg, std::ios::binary);
            f.write(reinterpret_cast<const char*>(md::ram), sizeof md::ram);
        } else if (s.cmd == "vram") {
            std::ofstream f(s.arg, std::ios::binary);
            f.write(reinterpret_cast<const char*>(display::vram), sizeof display::vram);
        } else if (s.cmd == "cram") { // CRAM then VSRAM, big-endian words (as m68k's md_run.py)
            std::ofstream f(s.arg, std::ios::binary);
            for (uint16_t v : display::cram) f.put(char(v >> 8)).put(char(v));
            for (uint16_t v : display::vsram) f.put(char(v >> 8)).put(char(v));
        } else if (s.cmd == "w16") {
            unsigned a, v;
            if (std::sscanf(s.arg.c_str(), "%x %x", &a, &v) == 2) md::wr16(a, uint16_t(v));
        } else if (s.cmd == "type") { // | = Enter
            for (char c : s.arg) typed_keys += c == '|' ? '\r' : c;
        } else if (s.cmd == "esc") esc_pressed = true;
        else if (s.cmd == "split") display::race.side = !display::race.side;
        else if (s.cmd == "exit") quit();
    }
}

// Ask for the ROM dump with the file dialog (blocks until it is answered).
static std::string ask_rom_path() {
    struct State {
        bool done = false;
        std::string path;
    } st;
    static const SDL_DialogFileFilter filters[] = {{"Mega Drive ROM", "gen;md;bin"}, {"All files", "*"}};
    SDL_ShowOpenFileDialog(
        [](void* ud, const char* const* files, int) {
            auto* s = static_cast<State*>(ud);
            if (files && files[0]) s->path = files[0];
            s->done = true;
        },
        &st, window, filters, 2, nullptr, false);
    while (!st.done) {
        SDL_Event e;
        if (SDL_WaitEventTimeout(&e, 50) && e.type == SDL_EVENT_QUIT) quit();
    }
    return st.path;
}

// The game data from data/ beside the executable; on the first run it is
// extracted from the ROM dump (--rom, or asked for).
static bool load_data() {
    std::string dir = std::string(SDL_GetBasePath()) + "data/";
    std::string err;
    if (assets::load(dir, &err)) return true;
    std::string rom = !opt.rom.empty() ? opt.rom : opt.headless ? std::string() : ask_rom_path();
    if (rom.empty()) {
        std::fprintf(stderr, "%s\nNo ROM dump given (--rom PATH).\n", err.c_str());
        return false;
    }
    if (assets::extract(rom, dir, &err) && assets::load(dir, &err)) return true;
    std::fprintf(stderr, "%s\n", err.c_str());
    if (!opt.headless) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, kTitle, err.c_str(), window);
    return false;
}

bool init(const Options& o) {
    opt = o;
    if (!opt.headless && opt.saves.empty()) opt.saves = std::string(SDL_GetBasePath()) + "saves/";
    if (!opt.plan.empty()) {
        std::ifstream pf(opt.plan);
        std::string line;
        while (std::getline(pf, line)) {
            std::istringstream ss(line);
            uint32_t fr;
            PlanStep s;
            if (!(ss >> fr >> s.cmd)) continue;
            std::getline(ss >> std::ws, s.arg);
            plan.emplace(fr, s);
        }
    }
    if (!SDL_Init(opt.headless ? 0 : SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_AUDIO)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return false;
    }
    if (!opt.headless) {
        if (!SDL_CreateWindowAndRenderer(kTitle, 1280, 720, SDL_WINDOW_RESIZABLE | SDL_WINDOW_FULLSCREEN, &window, &renderer)) {
            std::fprintf(stderr, "window: %s\n", SDL_GetError());
            return false;
        }
        SDL_SetRenderVSync(renderer, 1);
        SDL_HideCursor();
    }
    if (!load_data()) return false;
    md::unpacked = assets::unpacked;
    audio::init(!opt.headless, opt.headless ? opt.wav : std::string());
    display::reset();
    rl_ach_init("", nullptr, nullptr); // RecompLauncher's achievements: code events only
    next_tick = SDL_GetTicksNS();
    return true;
}

void set_vblank_handler(void (*handler)()) { vblank_handler = handler; }

static uint16_t key_buttons() {
    const bool* k = SDL_GetKeyboardState(nullptr);
    uint16_t b = 0;
    if (!typing) {
        if (k[SDL_SCANCODE_W] || k[SDL_SCANCODE_UP]) b |= UP;
        if (k[SDL_SCANCODE_S] || k[SDL_SCANCODE_DOWN]) b |= DOWN;
        if (k[SDL_SCANCODE_A] || k[SDL_SCANCODE_LEFT]) b |= LEFT;
        if (k[SDL_SCANCODE_D] || k[SDL_SCANCODE_RIGHT]) b |= RIGHT;
        bool enter = k[SDL_SCANCODE_RETURN] || k[SDL_SCANCODE_KP_ENTER];
        if (!enter) enter_used = false;
        if (enter && !enter_used && !(SDL_GetModState() & SDL_KMOD_ALT)) b |= START;
    }
    if (k[SDL_SCANCODE_KP_1]) b |= A;
    if (k[SDL_SCANCODE_KP_2]) b |= B;
    if (k[SDL_SCANCODE_KP_3]) b |= C;
    if (k[SDL_SCANCODE_SPACE]) b |= START;
    // The race: W also accelerates, left Shift fires the third item (as a
    // quick second tap of B), the mouse buttons fire (A) and drop (C).
    if (display::race.on) {
        if (k[SDL_SCANCODE_W]) b |= B;
        if (k[SDL_SCANCODE_LSHIFT]) b |= X;
        SDL_MouseButtonFlags m = SDL_GetMouseState(nullptr, nullptr);
        if (m & SDL_BUTTON_LMASK) b |= A;
        if (m & SDL_BUTTON_RMASK) b |= C;
    }
    return b;
}

static uint8_t pad_buttons(SDL_Gamepad* g) {
    if (!g) return 0;
    auto btn = [g](SDL_GamepadButton x) { return SDL_GetGamepadButton(g, x); };
    int lx = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTX);
    int ly = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTY);
    uint8_t b = 0;
    if (btn(SDL_GAMEPAD_BUTTON_DPAD_UP) || ly < -16000) b |= UP;
    if (btn(SDL_GAMEPAD_BUTTON_DPAD_DOWN) || ly > 16000) b |= DOWN;
    if (btn(SDL_GAMEPAD_BUTTON_DPAD_LEFT) || lx < -16000) b |= LEFT;
    if (btn(SDL_GAMEPAD_BUTTON_DPAD_RIGHT) || lx > 16000) b |= RIGHT;
    if (btn(SDL_GAMEPAD_BUTTON_START)) b |= START;
    if (btn(SDL_GAMEPAD_BUTTON_WEST)) b |= A;
    if (btn(SDL_GAMEPAD_BUTTON_SOUTH)) b |= B;
    if (btn(SDL_GAMEPAD_BUTTON_EAST)) b |= C;
    if (btn(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)) b |= X;
    return b;
}

uint16_t pad(int player) {
    uint16_t b = plan_held[player & 1];
    if (opt.headless) return b;
    if (player == 0) b |= key_buttons();
    return uint16_t(b | pad_buttons(gamepads[player & 1]));
}

void text_input(bool on) {
    typing = on;
    enter_used = true;
    typed_keys.clear();
    if (!window) return;
    if (on) SDL_StartTextInput(window);
    else SDL_StopTextInput(window);
}

bool escape() {
    bool e = esc_pressed;
    esc_pressed = false;
    return e;
}

char typed() {
    if (typed_keys.empty()) return 0;
    char c = typed_keys[0];
    typed_keys.erase(0, 1);
    return c;
}

// The canvas: --size, or 448 lines as wide as the window's shape (at
// least 640, the screens at twice their size).
static void canvas_size() {
    int w = opt.width, h = opt.height;
    if (w <= 0 || h <= 0) {
        h = 448;
        w = 796;
        int ww = 0, wh = 0;
        if (window && SDL_GetWindowSizeInPixels(window, &ww, &wh) && ww > 0 && wh > 0) w = h * ww / wh;
        w = std::max(640, w) & ~1;
    }
    if (w == cw && h == ch) return;
    cw = w;
    ch = h;
    pixels.assign(size_t(cw) * ch, 0);
    if (!renderer) return;
    if (texture) SDL_DestroyTexture(texture);
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, cw, ch);
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
    SDL_SetRenderLogicalPresentation(renderer, cw, ch, SDL_LOGICAL_PRESENTATION_LETTERBOX);
}

static void present() {
    SDL_UpdateTexture(texture, nullptr, pixels.data(), cw * 4);
    SDL_RenderClear(renderer);
    SDL_RenderTexture(renderer, texture, nullptr, nullptr);
    SDL_RenderPresent(renderer);
}

// The game and its sound stand still while the window is not focused.
static void wait_for_focus() {
    audio::pause(true);
    SDL_Event e;
    while (SDL_WaitEvent(&e) && e.type != SDL_EVENT_WINDOW_FOCUS_GAINED) {
        if (e.type == SDL_EVENT_QUIT) quit();
        if (e.type == SDL_EVENT_WINDOW_EXPOSED) present();
    }
    audio::pause(false);
    next_tick = SDL_GetTicksNS();
}

void frame() {
    if (vblank_handler && md::int_mask < 6) vblank_handler();
    run_plan(false);
    canvas_size();
    display::render(pixels.data(), cw, ch);
    run_plan(true);
    frame_count++;
    audio::frame();
    rl_ach_frame();
    if (opt.headless) return;
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_EVENT_QUIT) quit();
        if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST) wait_for_focus();
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_RETURN && (e.key.mod & SDL_KMOD_ALT) && !e.key.repeat)
            SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
        else if (typing && e.type == SDL_EVENT_KEY_DOWN) {
            if (e.key.key == SDLK_LEFT || e.key.key == SDLK_BACKSPACE) typed_keys += '<';
            if (e.key.key == SDLK_RIGHT) typed_keys += '>';
            if ((e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER) && !e.key.repeat) typed_keys += '\r';
        }
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE && !e.key.repeat) esc_pressed = true;
        // Tab / Select: the split screen's views side by side or one above the other.
        if (display::race.on && ((e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_TAB && !e.key.repeat) ||
                                 (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && e.gbutton.button == SDL_GAMEPAD_BUTTON_BACK)))
            display::race.side = !display::race.side;
        if (typing && e.type == SDL_EVENT_TEXT_INPUT)
            for (const char* t = e.text.text; *t; t++)
                if (std::isalnum(uint8_t(*t)) || *t == '!') typed_keys += char(std::toupper(uint8_t(*t)));
        if (e.type == SDL_EVENT_GAMEPAD_ADDED) {
            for (auto& g : gamepads)
                if (!g) {
                    g = SDL_OpenGamepad(e.gdevice.which);
                    break;
                }
        }
        if (e.type == SDL_EVENT_GAMEPAD_REMOVED) {
            for (auto& g : gamepads)
                if (g && SDL_GetGamepadID(g) == e.gdevice.which) {
                    SDL_CloseGamepad(g);
                    g = nullptr;
                }
        }
    }
    present();
    const uint64_t period = 1000000000ull / 60;
    next_tick += period;
    uint64_t now = SDL_GetTicksNS();
    if (next_tick > now) SDL_DelayNS(next_tick - now);
    else if (now - next_tick > period * 4) next_tick = now;
}

} // namespace host
