// Routines not translated yet: reaching one stops the game.
#include "game.hpp"

#include "../host.hpp"

#include <cstdio>

namespace game {

void untranslated(uint32_t addr) {
    char msg[64];
    std::snprintf(msg, sizeof msg, "untranslated 68000 routine at %06X", addr);
    host::fatal(msg);
}


} // namespace game
