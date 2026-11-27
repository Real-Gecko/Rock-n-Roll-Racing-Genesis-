// Sound: the Sound Images driver on emulated YM2612s (ymfm) and PSGs, mixed
// into an SDL audio stream (or, headless, into a WAV file one frame at a
// time). The music and the sound effects each have their own chips; the
// speech samples are mixed in apart from both.
#pragma once

#include <cstdint>
#include <string>

namespace audio {

// Sets up the chips; opens the audio device when `device`, records to
// `wav_path` (headless runs) when it is not empty.
void init(bool device, const std::string& wav_path);
void shutdown();
// The device stopped (on) or playing again.
void pause(bool on);
// Without an audio device: the drivers' 1/60 s frame (recorded when
// headless with a WAV file).
void frame();
// The 68000's side: the Z80 bus taken (the drivers held) or given back,
// and the driver's RAM it reads and writes (commands at 0x80..0xA6).
void bus(bool take);
uint8_t z80_read(uint16_t a);
void z80_write(uint16_t a, uint8_t v);

} // namespace audio
