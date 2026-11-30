// Rock n' Roll Racing native port: the 68000 game code translated to C++.
#include "game/game.hpp"
#include "host.hpp"

#include <SDL3/SDL_main.h>

#include <cstdlib>
#include <string>

int main(int argc, char** argv) {
    host::Options o;
    for (int i = 1; i < argc; i++) {
        std::string k = argv[i];
        auto next = [&]() { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (k == "--plan") o.plan = next();
        else if (k == "--headless") o.headless = true;
        else if (k == "--wav") o.wav = next();
        else if (k == "--rom") o.rom = next();
        else if (k == "--saves") o.saves = next() + "/";
        else if (k == "--size") {
            o.width = std::atoi(next().c_str());
            o.height = std::atoi(next().c_str());
        }
    }
    if (!host::init(o)) return 1;
    for (;;) {
        try {
            game::Reset();
        } catch (const game::ConsoleReset&) {
        }
    }
}
