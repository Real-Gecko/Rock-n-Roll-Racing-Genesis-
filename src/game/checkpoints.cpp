// The track's checkpoints (0x5084, 0xFF-terminated cell list) and laps;
// the respawn points; the computer's wanted direction per cell.
#include "game.hpp"

namespace game {

void TrackCell(int car) { // 0x12238
    if (G8(0x4D5C + car)) {
        G8(0x4D5C + car) = uint8_t(G8(0x4D5C + car) - 1);
        return;
    }
    if (G8(0x4F02 + car) == 0x14) return;
    uint8_t cell = G8(0x4EFE + car);
    uint8_t d2 = uint8_t(uint8_t(cell - G8(0x4D9C + cell) + 8) >> 1);
    G8(0x4E9D) = md::rd8(0x12274 + d2);
}

static void AddMoneyTo(int car, uint32_t v) {
    uint32_t m = G32(0x50DA + car * 4), r = 0;
    int c = 0;
    for (int i = 0; i < 4; i++) {
        int da = (m >> (i * 8)) & 0xFF, db = (v >> (i * 8)) & 0xFF;
        int lo = (da & 0xF) + (db & 0xF) + c, hi = (da >> 4) + (db >> 4);
        if (lo > 9) lo -= 10, hi++;
        c = hi > 9;
        if (c) hi -= 10;
        r |= uint32_t((hi << 4 | lo) << (i * 8));
    }
    G32(0x50DA + car * 4) = r;
}

// A player 16 checkpoints ahead of another: the lapping bonus (once).
static void LapBonus(int car) { // 0x123AA
    if (G8(0x50EA + car) || G8(0x51B4 + car)) return;
    bool lapped = false;
    for (int o = 0; o < 4 && !lapped; o++) {
        int8_t d = int8_t(G8(0x4F0E + car) - G8(0x4F0E + o));
        lapped = d >= 0x10;
    }
    if (!lapped) return;
    G8(0x51B4 + car) = uint8_t(G8(0x51B4 + car) + 1);
    if (car < 2) ShowMessage(6, car);
    G32(0x3A4A) = 0x5000;
    AddMoneyTo(car, 0x5000);
}

static void RespawnPoint(int car) { // 0x12450
    if (!G8(0x4F52 + car)) {
        uint8_t t = G8(0x4E72);
        if (int8_t(t) < 0xC || t == 0x15 || t == 0x16) {
            uint8_t cell = G8(0x4E73);
            if (!md::rd8(0xFF000D + cell * 16)) {
                int k = uint8_t(cell << 1);
                G16(0x4F26 + car * 4) = md::rd16(0x1255C + k);
                G16(0x4F36 + car * 4) = md::rd16(0x125DC + k);
                G16(0x4F26 + car * 4 + 2) = 0;
                G16(0x4F36 + car * 4 + 2) = 0;
            }
        }
    }
    int8_t n = int8_t(G8(0x4F12 + car));
    if (n >= 0) G8(0x4F12 + car) = uint8_t(n + 1);
}

static void Checkpoint(int car) { // 0x124D8
    int d2 = G8(0x4F22);
    if (d2 == 0xF) return;
    uint8_t c = G8(0x5084 + d2);
    if (c == 0xFF) {
        G8(0x4F22) = 0xF;
        return;
    }
    if (c != G8(0x4E73)) {
        c = G8(0x5084 + d2 + 1);
        if (c == 0xFF) {
            G8(0x4F22) = 0xF;
            return;
        }
        if (c != G8(0x4E73)) return;
        G8(0x4F0E + car) = uint8_t(G8(0x4F0E + car) + 1);
        d2++;
    }
    G8(0x4F0E + car) = uint8_t(G8(0x4F0E + car) + 1);
    d2++;
    G8(0x4F12 + car) = 0;
    G8(0x4F22) = uint8_t(d2);
    if (int8_t(G8(0x4F22)) >= 2) G8(0x4F0A + car) = uint8_t(G8(0x4F22) - 2); // 0x12540
}

void Checkpoints(int car) { // 0x12280
    if (!G8(0x519E + car) || G8(0x4F56 + car) || !G8(0x4EB1)) return;
    G8(0x4EA1) = uint8_t(car);
    LapBonus(car);
    RespawnPoint(car);
    Checkpoint(car);
    car = G8(0x4EA1);
    if (G8(0x4F22) == 0xF) {
        uint8_t t = G8(0x4F02 + car);
        bool line = false;
        if (t == 0x15) line = G8(0x4FB0 + car) >= 0x4F && G8(0x4FB0 + car) < 0x87;
        else if (t == 0x16) line = G8(0x4FB4 + car) >= 0x29 && G8(0x4FB4 + car) < 0x61;
        if (line) {
            // A lap.
            G8(0x4F22) = 0;
            int i = 0;
            while (int8_t(G8(0x5084 + i)) >= 0) i++;
            G8(0x4F0A + car) = uint8_t(i - 1); // 0xBC26
            G8(0x4EB1) = uint8_t(G8(0x4EB1) - 1);
            if (G8(0x4EB1) == 1) {
                SpeechAt(0x13, car); // 0x129F0
                ShowMessage(7, car);
            }
            G8(0x4ED2 + car) = 0;
            G8(0x4F0E + car) = uint8_t(G8(0x4F0E + car) + 1);
            G8(0x4F12 + car) = 0;
        }
    }
    if (!G8(0x50EA + car)) return;
    // The computer's next cells.
    if (G8(0x4EB4) != G8(0x4E73)) G8(0x4EB5) = G8(0x4EB4);
    G8(0x4EB4) = G8(0x4E73);
    if (G8(0x4E72) != 0x14) G8(0x4EB2) = G8(0x4D9C + G8(0x4E73));
    else G8(0x4EB2) = uint8_t((G8(0x4E73) << 1) - G8(0x4EB5));
    G8(0x4EB3) = 0x80;
}

} // namespace game
