// Port addition, not in the ROM: saved games. A save is the work RAM at
// the hub (between races), in host::opt.saves: auto.sav (written at each
// race's end) and slot1.sav..slot3.sav (saved from the hub's options).
// Loading restores it and the game goes on at the hub (Reset).
#include "game.hpp"

#include "../host.hpp"

#include <rl_achievements.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

namespace game {

static const char kMagic[8] = {'R', 'R', 'R', 'S', 'A', 'V', 'E', '1'};

static std::string SlotPath(int slot) {
    return host::opt.saves + (slot ? "slot" + std::to_string(slot) : std::string("auto")) + ".sav";
}

static bool ReadSlot(int slot, uint8_t* ram) {
    if (host::opt.saves.empty()) return false;
    std::ifstream f(SlotPath(slot), std::ios::binary);
    char magic[8];
    if (!f.read(magic, 8) || std::memcmp(magic, kMagic, 8)) return false;
    return bool(f.read(reinterpret_cast<char*>(ram), sizeof md::ram));
}

// Olaf in the driver selection: a byte after the RAM in every save, read
// from auto.sav at the first use (before a new game overwrites it), set by
// completing the game on Warrior (auto.sav updated at once) or by loading
// a save that has it.
static int olaf = -1;

int division_b_won = -1;
int dominated = 0;

static bool ReadOlaf(int slot) {
    if (host::opt.saves.empty()) return false;
    std::ifstream f(SlotPath(slot), std::ios::binary);
    char c = 0;
    return f.seekg(8 + sizeof md::ram) && f.get(c) && c == 1;
}

void SaveGame(int slot) {
    if (host::opt.saves.empty()) return;
    char unlocked = OlafUnlocked();
    std::error_code ec;
    std::filesystem::create_directories(host::opt.saves, ec);
    std::ofstream f(SlotPath(slot), std::ios::binary);
    f.write(kMagic, 8);
    f.write(reinterpret_cast<const char*>(md::ram), sizeof md::ram);
    f.put(unlocked);
    f.put(char(division_b_won));
    f.put(char(dominated));
}

bool SaveInfo(int slot, SaveSummary& s) {
    static uint8_t ram[sizeof md::ram];
    if (!ReadSlot(slot, ram)) return false;
    auto g8 = [](int off) { return ram[(0x8000 + off) & 0xFFFF]; };
    s.battle = g8(0x39D1);
    s.players = g8(0x4ECE);
    s.planet = g8(0x395E);
    s.division = g8(0x395F);
    s.race = g8(0x3960);
    s.money = uint32_t(g8(0x50DA) << 24 | g8(0x50DB) << 16 | g8(0x50DC) << 8 | g8(0x50DD));
    return true;
}

void LoadGame(int slot) {
    if (!ReadSlot(slot, md::ram)) return;
    if (ReadOlaf(slot)) olaf = 1;
    std::ifstream f(SlotPath(slot), std::ios::binary);
    char c = -1, d = 0;
    f.seekg(8 + sizeof md::ram + 1) && f.get(c) && f.get(d);
    division_b_won = int8_t(c);
    dominated = uint8_t(d);
    rl_ach_save_loaded();
    throw GameLoaded{};
}

bool OlafUnlocked() {
    if (olaf < 0) olaf = ReadOlaf(0);
    return olaf;
}

void UnlockOlaf() {
    rl_ach_event("olaf_unlocked");
    olaf = 1;
    if (host::opt.saves.empty()) return;
    std::fstream f(SlotPath(0), std::ios::binary | std::ios::in | std::ios::out);
    if (f.seekp(8 + sizeof md::ram)) f.put(1);
}

// --- the saves screen: the options' picture; the slots (AUTO, SLOT 1-3,
// EXIT) in the top box, the highlighted one's game and the SAVE / LOAD
// choice in the bottom one.

static bool choosing = false; // the SAVE / LOAD choice: the cursor stays

static void SavesCursor() { G16(0x42B2) = uint16_t(0xB0 + G8(0x531F) * 0x10); }

void SavesVBlank() {
    TextFlushAll();
    FlushSpriteDma();
    ReadMenuKeys();
    if (choosing) return;
    MenuDown(5);
    MenuUp(4);
    int b = CursorBlink();
    if (b == 1) SavesCursor();
    else if (b == 2) G16(0x42B2) = 1;
}

// BCD money as the game prints it: "$20,000".
static std::string Money(uint32_t bcd) {
    std::string d;
    for (int i = 28; i >= 0; i -= 4) d += char('0' + ((bcd >> i) & 0xF));
    d.erase(0, std::min(d.find_first_not_of('0'), d.size() - 1));
    for (int i = int(d.size()) - 3; i > 0; i -= 3) d.insert(size_t(i), ",");
    return "$" + d;
}

static void SlotInfo(int slot) {
    for (int row : {0x13, 0x15, 0x17}) PrintText("                        ", 4, row);
    SaveSummary s;
    if (slot >= kSaveSlots || !SaveInfo(slot, s)) {
        if (slot < kSaveSlots) PrintText("EMPTY", 4, 0x13);
        return;
    }
    if (s.battle) {
        PrintText("VS. MODE", 4, 0x13);
    } else {
        PrintString(uint16_t(s.planet + 0x49), 4, 0x13);
        std::string div = "DIVISION ";
        div += char('A' + s.division);
        PrintText(div.c_str(), 0x12, 0x13);
        std::string races = "RACES " + std::to_string(s.race) + " OF " + std::to_string(md::rd8(0x17F8 + s.planet));
        PrintText(races.c_str(), 4, 0x15);
        std::string m = Money(s.money);
        PrintText(m.c_str(), 0x1C - int(m.size()), 0x15);
    }
    PrintText(s.players == 2 ? "2 PLAYERS" : "1 PLAYER", 4, 0x17);
}

// SAVE or LOAD (Left / Right, the picked one blinking): 0 save, 1 load,
// -1 cancelled (Esc).
static int SaveOrLoad() {
    choosing = true;
    int c = 0;
    for (int n = 0;; n = (n + 1) % 30) {
        if (n == 0 || n == 20) {
            PrintText("                        ", 4, 0x17);
            if (n == 0 || c) PrintText("SAVE", 7, 0x17);
            if (n == 0 || !c) PrintText("LOAD", 0x12, 0x17);
        }
        host::frame();
        if (G8(0x3951) || G8(0x3952)) {
            G8(0x3951) = 0;
            G8(0x3952) = 0;
            c ^= 1;
            n = -1;
            PlaySfx1();
        }
        if (host::escape()) {
            c = -1;
            break;
        }
        if (G8(0x394E)) break;
    }
    ClearMenuKeys();
    choosing = false;
    return c;
}

void SavesScreen(bool load_only) {
    CancelSpriteDma();
    ResetScreenState();
    G8(0x531F) = load_only ? 0 : 1;
    OptionsPicture();
    PrintText("SAVED GAMES", 0xC, 3);
    PrintText("AUTO", 0xC, 6);
    PrintText("SLOT 1", 0xC, 8);
    PrintText("SLOT 2", 0xC, 0xA);
    PrintText("SLOT 3", 0xC, 0xC);
    PrintText("EXIT", 0xC, 0xE);
    SlotInfo(G8(0x531F));
    TextFlushAll();
    SavesCursor();
    RequestSpriteDma();
    FlushSpriteDma();
    vbl_mode = 0x24;
    FadeIn();
    ClearMenuKeys();
    for (;;) {
        if (G8(0x395B)) {
            MenuMoveSound();
            SlotInfo(G8(0x531F));
        }
        RequestSpriteDma();
        while (G8(0x3915)) host::frame();
        if (host::escape()) G8(0x531F) = 4, G8(0x394E) = 1;
        if (!G8(0x394E)) continue;
        G8(0x394E) = 0;
        int slot = G8(0x531F);
        if (slot == 4) {
            PlaySfx2();
            break;
        }
        SaveSummary s;
        bool used = SaveInfo(slot, s);
        int act = load_only || slot == 0 ? 1 : SaveOrLoad();
        if (act == 0) {
            StorePlayer(G8(0x3937)); // the hub's purchases so far
            SaveGame(slot);
            PlaySfx2();
        } else if (act == 1 && used) {
            PlaySfx2();
            vbl_mode = 0;
            FadeOut();
            LoadGame(slot);
            FadeIn();
            vbl_mode = 0x24;
        } else if (act == 1) {
            PlaySfx3();
        }
        SlotInfo(slot);
    }
    vbl_mode = 0;
    FadeOut();
}

} // namespace game
