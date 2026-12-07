// The game code, translated from the 68000 by hand. Each function carries
// the ROM address of its original in a `// 0xADDR` comment.
//
// The original keeps a4 = 0xFF8000 and reaches its variables a4-relative;
// G8/G16/G32(off) are those variables (off is the signed a4 offset), named
// ones are below. Pointers into the 68000 address space stay uint32_t.
#pragma once

#include "../md/mem.hpp"

#include <cstdint>

namespace game {

using md::S16;
using md::S32;
using md::S8;
using md::U16;
using md::U32;
using md::U8;

constexpr uint32_t A4 = 0xFF8000;
constexpr uint32_t GA(int off) { return uint32_t(A4 + off) | 0xFF0000; }
constexpr U8 G8(int off) { return U8{GA(off)}; }
constexpr U16 G16(int off) { return U16{GA(off)}; }
constexpr U32 G32(int off) { return U32{GA(off)}; }

// --- variables -------------------------------------------------------------
inline constexpr U16 vbl_enabled = G16(0x38D8);   // VBlank handler runs
inline constexpr U16 vdp_mode2 = G16(0x38E4);     // last VDP register 1 value (0x81xx)
inline constexpr U16 vdp_mode1 = G16(0x38EA);     // last VDP register 0 value (0x80xx)
inline constexpr U16 demo_mode = G16(0x3908);     // fixed random numbers, no pad
inline constexpr U8 fade_level = G8(0x4254);      // 0 black .. 0x10 full
inline constexpr U8 fade_lines = G8(0x4255);      // palette lines (bit 3 = line 0) the fade applies to
inline constexpr U16 vbl_mode = G16(0x4256);      // VBlank handler (table 0x1576, index / 2)
inline constexpr U16 vbl_count = G16(0x425E);     // VBlanks since start
inline constexpr U16 pad_held1 = G16(0x4282);     // pad buttons held (player 1)
inline constexpr U16 pad_held2 = G16(0x4284);
inline constexpr U16 pad_new1 = G16(0x428C);      // fresh presses since cleared
inline constexpr U16 pad_new2 = G16(0x428E);
inline constexpr U8 attract = G8(0x51CD);         // the attract loop runs (bit 1: demo kind)
inline constexpr U32 rng_state = G32(0x51E6);
inline constexpr uint32_t palette = GA(0x64A8);   // 64 colours: the game's palette
inline constexpr uint32_t palette_out = GA(0x6528); // 64 colours: as shown (faded)

[[noreturn]] void untranslated(uint32_t addr);

// A point tools/difftest.py can stop at (the original's routine at addr
// entered); nothing outside the test library.
#ifdef RNRR_PROBES
void Probe(uint32_t addr);
#else
inline void Probe(uint32_t) {}
#endif

// The console reset (the original jumps to the reset vector): main starts
// the game over.
struct ConsoleReset {};

// --- lib.cpp ---------------------------------------------------------------
void WaitVBlank();
void SetVdpMode2(uint16_t w);
void ReadPads();
void ClearInput();
void LatchPresses();
void WaitPress();
void Delay(int n);
void SeedRandom(uint16_t seed);
uint16_t Random();
void InitDmaDescs();
void SetDmaDesc(uint32_t desc, uint16_t vram, uint32_t src, uint16_t words);
void SetCramDmaDesc(uint32_t desc, uint16_t addr, uint32_t src, uint16_t words);
void RunDma(uint32_t desc);
void UploadPaletteAll();
void UploadPalette();
void ApplyFade();
void ApplyTint();
void FadeIn();
void FadeOut();
void FadeOutLines(uint8_t lines);
void SetupVdp();
bool ResPacked(uint16_t id);
uint32_t ResSize(uint16_t id);
uint32_t ResPtr(uint16_t id);
uint32_t Unpack(uint32_t src, uint32_t n, uint32_t dest);
uint32_t ResLoad(uint16_t id, uint32_t dest);
void ResToVram(uint16_t id, uint16_t vram);
void ResCopyToVram(uint16_t id, uint16_t vram);
void ClearVram();
void ClearHScroll(int longs);
void ClearSprites();
void SetSpriteDma();
void SetSpriteDmas();
void ClearPlaneA();
void ClearScroll();
void FillPlaneA1();
void FillPlaneB1();
void SegaShine();
void VBlankMode(uint16_t mode);

// --- boot.cpp --------------------------------------------------------------
void Reset();
void VBlank();
void NextTitleMusic();
void NextRace();
void AttractDemo();
void TextScreenLayout();
void LoadFont();
void LoadPicture(uint16_t map, uint16_t tiles, uint16_t pal);
bool TwoPlayers();
void ResetScreenState();
void LoadSpriteSet(int n);
void RunLoadList(int n);
void ReadMenuKeys();
void ClearMenuKeys();
void MenuMoveSound();
void MenuRight(int count);
void MenuDown(int count);
void MenuLeft(int last);
void MenuUp(int last);
int CursorBlink();
void StartCycle(uint8_t n);
void StopCycle(uint16_t n);
void ClearCycles();
void RunCycles();
void CheckSequence(uint32_t seq);
void RequestSpriteDma();
void CancelSpriteDma();
void FlushSpriteDma();
int BlinkStep();
void WaitLogo();
void StorePlayer(int p);
void FetchPlayer(int p);
void SelectPlayer(int p);
void ScreenSeq(int mode);
// Port: thrown by Esc on the password screen and the driver selection;
// Reset goes back to the title menu.
struct BackToTitle {};

// --- saves.cpp (port addition) ---------------------------------------------
// Slot 0 the autosave, 1-3 saved from the options.
constexpr int kSaveSlots = 4;
struct SaveSummary {
    uint8_t battle, players, planet, division, race;
    uint32_t money; // BCD
};
void SaveGame(int slot);
bool SaveInfo(int slot, SaveSummary& s);
// Restores the slot and throws GameLoaded (caught by Reset: on at the hub);
// returns when the slot cannot be read.
void LoadGame(int slot);
struct GameLoaded {};
// Olaf in the driver selection, unlocked by completing the game on Warrior.
bool OlafUnlocked();
void UnlockOlaf();
// The planet whose division B was won throughout (-1 none), for the
// planet achievements; kept in the saves.
extern int division_b_won;
// The planets dominated this game (bit per planet), for Highway Star; kept in
// the saves.
extern int dominated;
// The saves screen (from the hub's options; load_only from the title).
void SavesScreen(bool load_only);

// --- hub.cpp, shop.cpp, picker.cpp, options.cpp ---------------------------
void Hub();
void HubVBlank();
void HubCarUpload();
void ClearCarBuffers();
void HubAction(uint32_t fn);
void CarShop(int new_season);
void ShopVBlank();
void DrawCarAt(uint16_t vram, uint16_t frame, int pal);
void DriveSprites();
void ShopDriveAnim();
void PickDriver();
void PickPlanet();
void PickerVBlank();
void DriverBonus(int p);
void LoadMoney(int p);
void StoreMoney(int p);
void PayMoney(uint32_t v);
void AddMoney(uint32_t v);
bool CanAfford(uint32_t v);
void Options();
void OptionsPicture();
void TitleVBlank();
void EquipShop();
void EquipVBlank();
void PasswordScreen();
void MakePasswords();
void PasswordVBlank();
void RaceResults();
void ResultsVBlank();
void OptionsVBlank();
void SavesVBlank();

// --- text.cpp --------------------------------------------------------------
void PutChar(uint16_t c, int col, int row);
void PrintString(uint16_t id, int col, int row);
void PrintText(const char* s, int col, int row);
void PrintHexDigit(uint16_t v, int col, int row);
void PrintDecimal2(uint16_t v, int col, int row);
void PrintDecimal(uint16_t v, int col, int row);
void PrintBcd(uint32_t v, int col, int row);
void PrintMoney(int col, int row);
void PrintMoneyValue(uint32_t v, int col, int row);
bool TextFlushOne();
void TextFlush();
void TextFlushAll();
void SetMessageSprites(uint32_t a0, uint16_t n, uint16_t x, uint16_t y);
void MessageTimers();
void ShowMessage(uint16_t n, int player);

// --- racehud.cpp, raceobj.cpp ----------------------------------------------
void PanelTargets();
void SetViewMode();
void RequestSpriteDma2();
void UpgradeStats();
void PanelUpdate();
void PanelSetup();
void AmmoSetup();
void AmmoUpdate();
void LabelSetup();
void LabelUpdate();
void PanelMapSetup();
void LoadPanelFont();
void LoadPanelGfx();
void PanelInit();
void SetCarPalette(int mode, int slot);
void CarSpritesSetup();
void SortCarSprites();
bool FreeObjectSlot(int& slot);
void ObjectSprites();
void DrawCarFrame(uint16_t frame, int remap, int slot);
void UploadCarTiles(uint32_t buf, uint16_t vram);
void CarsUpdate();
void WheelCycle();
void WheelCycleSetup();

void CarAim(int kind, int car);
void SkidMark(int kind, int car);

// --- race.cpp, track.cpp, drive.cpp, weapons.cpp, terrain.cpp --------------
void WaitRacePhase();
[[noreturn]] void EndRace();
void FireShot(int car);
void PlaceObject(int car);
void RaceVBlank0();
void RaceVBlank1();
void RaceVBlank2();
void RaceVBlank3();
void PauseVBlank();
void CarTilesUpload();
void TileWrites();
void LoadTrack(int track);
void TrackPaletteCycle();
void RaceSetup1();
void CarsDrive();
void CarFrames();
void Weapons(int car);
void ObjectAtCar(int kind, int car);
void Respawns();
void Wrecks();
void RaceEndCheck();
uint8_t SignApply(uint8_t d0, uint8_t d2);
void CarHeight(int car);
void FallOff(int k, int car);
void Explode(int car);
void CarStatsLoad(int car);
void InitSpriteList();
void InitSpriteLists();
void FillPlane1(uint16_t a);

// --- map.cpp
void CarsStep();
void TrackTiles();
uint16_t MapCell(int layer, int cx, int cy);
uint16_t HiddenY();
void MapStream1();
void MapStream2();
void MapUpload1();
void MapUpload2();
void MapFill1();
void MapFill2();

// --- hazards.cpp
void StartGrid(uint8_t mask);
void MineBlast(int car);
void RunObjects();
int CarRank(int car);
void Ranks();
void NitroFlames();
void PlaceMarker(int p);
void GroundAtPublic();
void KillSpeech(int car, int attacker);

// --- sound.cpp -------------------------------------------------------------
void SoundInit();
void PlayMusic(uint8_t n);
void StopMusic();
void PlaySfx(uint8_t n);
void PlaySfx1();
void PlaySfx2();
void PlaySfx3();
void SfxCommand(uint8_t v);
void Speech(uint8_t n);
bool SoundBusy();
bool SfxBusyTick();
void Sfx(uint8_t n, int car);
void SpeechFor(uint8_t n, int car, int prio);
void SpeechAt(uint8_t n, int car);
void SoundParams(uint8_t a, uint16_t b, uint8_t c);
void Announce(uint8_t n, int prio);
void SpeechQueue(uint32_t list);

// --- not translated yet ----------------------------------------------------
void TitleScreen();
void RunRace();       // 0xB088
void DivisionEnd();   // 0x13286
void AdvanceLevel();
void DivisionEndVBlank();
void SeasonVBlank();
void Flight();
void FlightScene();
void FlightVBlank();
void Ending();
// Port: during the ending (on from the champion's flight, or Ending() on the
// easiest level), EndingSkip (each VBlank) takes
// a fresh A or Start to the title.
extern bool ending_skippable;
void EndingSkip();
void DemoRace(uint8_t track, uint8_t planet);
void EndingVBlank();  // 0x12FE0
void Announcer();
void CarsSetup(int force);
void ChargesShown(int car);
void AiWeapons();
void Trigger(int item, int car, uint8_t how);
void DemoSetup();
void MakeBackground();
void CarCollisions();
void FixDamage();
void CarTrackFeatures(int car);
void Controls();
void ClearControls(int car);
void AiControls(int car);
void RaceSetup2();
void ShotSound(int car);
void CarsMove();
void TrackCell(int car);
void Scenery(int car);
void Checkpoints(int car);
void CarsAfterMove();
void PlayerCarStats(int car);
void AiCarStats(int car);

} // namespace game
