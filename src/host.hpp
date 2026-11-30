// Host side: window, input, frame pacing, and the test plan runner.
#pragma once

#include <cstdint>
#include <string>

namespace host {

struct Options {
    std::string plan;      // test plan, same format as tools/mame/harness.lua
    bool headless = false; // no window, no frame pacing
    std::string wav;       // headless: record the sound to this WAV file
    std::string rom;       // the ROM dump to extract data/ from (the first run)
    std::string saves;     // the saved games' folder, ending in / (window: saves/ beside the exe)
    int width = 0, height = 0; // the picture's size (0: 448 lines, as wide as the window's shape)
};

extern Options opt;
extern uint32_t frame_count;

bool init(const Options& o);
// One VBlank: runs the game's VBlank handler (when the interrupt mask allows
// it), shows the frame, reads input and waits for the next 1/60 s.
// Translated code calls this wherever the original waits for the interrupt.
void frame();
void set_vblank_handler(void (*handler)());
// Reports an error (stderr, and a message box with a window), stops the
// sound and exits with status 2.
[[noreturn]] void fatal(const char* msg);
// Pad buttons held, active high: bit 8 X (of the six-button pad), 7 Start,
// 6 A, 5 C, 4 B, 3 Right, 2 Left, 1 Down, 0 Up. Player 1: keyboard (WASD or
// arrows, numpad 1/2/3 = A/B/C, Space or Enter Start; in the race also W =
// B, left Shift = X, the left / right mouse button = A / C), the first
// gamepad, the plan; player 2: the second gamepad.
uint16_t pad(int player);
// Typing (the password screen): on, the keyboard's letters and digits are
// typed instead of being WASD. typed() takes the next key: an upper case
// letter, a digit or '!', '<' (Left, Backspace), '>' (Right), '\r' (Enter);
// 0 when none. The plan types with "type TEXT" (| for Enter).
void text_input(bool on);
char typed();
// Esc pressed since the last call (the plan: "esc").
bool escape();

} // namespace host
