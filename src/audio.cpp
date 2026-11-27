#include "audio.hpp"

#include "md/mem.hpp"
#include "snd.hpp"
#include "ymfm/ymfm_opn.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstring>
#include <cstdio>
#include <deque>
#include <memory>
#include <vector>

namespace audio {
namespace {

constexpr uint32_t kFmClock = 7670453;  // NTSC 68000 clock
constexpr uint32_t kZ80Clock = 3579545; // NTSC Z80 clock

// A YM2612 and a copy of the driver playing on it.
struct Core {
    ymfm::ymfm_interface intf;
    ymfm::ym2612 fm{intf};
    snd::Driver drv;
    uint32_t rate = 0;     // the YM2612's sample rate, clock / 144
    uint32_t timer_b = 0;  // samples to the next Timer B tick
    uint8_t tb = 0xC8;     // Timer B's value (register 0x26)
    // The driver's writes, one every 3 samples (the Z80 took ~200 cycles
    // each): a key off and the key on after it must not land on the same
    // sample, or the chip never restarts the note.
    std::deque<uint32_t> pending;
    int write_wait = 0;

    Core() {
        fm.reset();
        rate = fm.sample_rate(kFmClock);
        drv.out = [this](int part, uint8_t reg, uint8_t v) {
            if (part == 0 && reg == 0x26) tb = v;
            pending.push_back(uint32_t(part << 16 | reg << 8 | v));
        };
        drv.reset(md::rom);
    }

    void write(int part, uint8_t reg, uint8_t v) {
        fm.write(uint32_t(part * 2), reg);
        fm.write(uint32_t(part * 2 + 1), v);
    }

    // One sample: the driver's loop at Timer B.
    void render(float out[2]) {
        if (timer_b == 0) {
            timer_b = (256u - tb) * 16u;
            drv.tick();
        }
        if (timer_b) timer_b--;
        if (write_wait) write_wait--;
        if (!write_wait && !pending.empty()) {
            uint32_t w = pending.front();
            pending.pop_front();
            write(int(w >> 16), uint8_t(w >> 8), uint8_t(w));
            write_wait = 3;
        }
        ymfm::ym2612::output_data o;
        fm.generate(&o);
        out[0] = float(o.data[0]) / 16384.0f;
        out[1] = float(o.data[1]) / 16384.0f;
    }
};

// Larry's samples, played here instead of on a chip's DAC (where the
// driver's speech loop held the music and effects meanwhile). The 68000's
// queue as the driver kept it: Z80 RAM 0x95 the rate, 0x96.. (sample,
// delay in loop passes) pairs, 0-ended, 0xA6 the sample playing. Samples
// from the table at the data bank's start: 12 bytes each, a 3-byte offset
// from the bank and the length.
struct Voice {
    uint8_t mem[0x12] = {}; // Z80 RAM 0x95..0xA6
    uint32_t pos = 0, left = 0;
    uint32_t wait = 0;      // samples to the next loop pass
    uint64_t phase = 0;
    float level = 0;

    uint8_t& at(uint16_t a) { return mem[a - 0x95]; }

    // A loop pass (0x0A40): the next sample once its delay is over.
    void pass() {
        if (left || (!at(0x96) && !at(0x97))) return;
        if (at(0x97)) {
            at(0x97)--;
            return;
        }
        uint8_t n = at(0x96);
        std::memmove(&at(0x96), &at(0x98), 0xA6 - 0x98);
        at(0xA4) = at(0xA5) = 0;
        at(0xA6) = n;
        const std::vector<uint8_t>& rom = md::rom;
        uint32_t t = 0x20000 + ((rom[0x20000] << 8 | rom[0x20001]) & 0x7FFF) + 3 + uint8_t(n - 1) * 12;
        pos = 0x20000 + uint32_t(rom[t] << 16 | rom[t + 1] << 8 | rom[t + 2]);
        left = uint32_t(rom[t + 3] << 8 | rom[t + 4]);
        if (!left) left = 0x10000;
        phase = 0;
    }

    // One sample at `rate`, passes timed as the effects' driver's.
    float render(uint32_t rate, uint8_t tb) {
        if (wait == 0) {
            wait = (256u - tb) * 16u;
            pass();
        }
        wait--;
        if (!left) return 0;
        phase += kZ80Clock;
        uint64_t step = uint64_t(16 * (at(0x95) ? at(0x95) : 256) + 94) * rate; // the driver's byte loop
        while (phase >= step && left) {
            phase -= step;
            level = float(int(md::rom[pos++]) - 128) / 390.0f; // as loud as the chip's DAC
            if (--left == 0) {
                at(0xA6) = 0;
                level = 0;
            }
        }
        return level;
    }
};

// The music and the effects each on their own chip, so effects never take
// a voice from the music; the speech on neither.
std::unique_ptr<Core> music, sfx;
Voice voice;
SDL_Mutex* mutex = nullptr;
SDL_AudioStream* stream = nullptr;
std::FILE* wav = nullptr;
uint32_t wav_frames = 0, frame_phase = 0;
std::vector<float> buf;

void render(float* out, int frames) {
    for (int i = 0; i < frames; i++) {
        float m[2], s[2];
        music->render(m);
        sfx->render(s);
        float v = voice.render(sfx->rate, sfx->tb);
        out[2 * i] = std::clamp(m[0] + s[0] + v, -1.0f, 1.0f);
        out[2 * i + 1] = std::clamp(m[1] + s[1] + v, -1.0f, 1.0f);
    }
}

void SDLCALL callback(void*, SDL_AudioStream* s, int additional, int) {
    int frames = additional / int(sizeof(float) * 2);
    if (frames <= 0) return;
    buf.resize(size_t(frames) * 2);
    SDL_LockMutex(mutex);
    render(buf.data(), frames);
    SDL_UnlockMutex(mutex);
    SDL_PutAudioStreamData(s, buf.data(), int(buf.size() * sizeof(float)));
}

void put32(uint32_t v) { std::fwrite(&v, 4, 1, wav); }
void put16(uint16_t v) { std::fwrite(&v, 2, 1, wav); }

void wav_header() {
    std::fseek(wav, 0, SEEK_SET);
    std::fwrite("RIFF", 1, 4, wav);
    put32(36 + wav_frames * 4);
    std::fwrite("WAVEfmt ", 1, 8, wav);
    put32(16);
    put16(1);
    put16(2);
    put32(music->rate);
    put32(music->rate * 4);
    put16(4);
    put16(16);
    std::fwrite("data", 1, 4, wav);
    put32(wav_frames * 4);
}

// The Z80 RAM the 68000 reaches: the speech's to the voice, the music's
// commands to the music's driver, the rest (effects) to the effects' one.
bool is_voice(uint16_t a) { return a >= 0x95 && a <= 0xA6; }
snd::Driver& driver_of(uint16_t a) {
    return (a == 0x80 || a == 0x81 || a == 0x8E) ? music->drv : sfx->drv;
}

} // namespace

void init(bool device, const std::string& wav_path) {
    music = std::make_unique<Core>();
    sfx = std::make_unique<Core>();
    for (uint16_t a = 0x95; a <= 0xA6; a++) voice.at(a) = md::rom[0x19000 + a];
    mutex = SDL_CreateMutex();
    if (!wav_path.empty()) {
        wav = std::fopen(wav_path.c_str(), "wb");
        if (wav) wav_header();
        else std::fprintf(stderr, "cannot write %s\n", wav_path.c_str());
    }
    if (!device) return;
    SDL_AudioSpec spec{SDL_AUDIO_F32, 2, int(music->rate)};
    stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, callback, nullptr);
    if (!stream) {
        std::fprintf(stderr, "audio: %s\n", SDL_GetError());
        return;
    }
    SDL_ResumeAudioStreamDevice(stream);
}

void pause(bool on) {
    if (!stream) return;
    if (on) SDL_PauseAudioStreamDevice(stream);
    else SDL_ResumeAudioStreamDevice(stream);
}

void shutdown() {
    if (stream) SDL_DestroyAudioStream(stream);
    stream = nullptr;
    if (wav) {
        wav_header();
        std::fclose(wav);
        wav = nullptr;
    }
}

// Without a device the drivers run a frame's worth here (the game waits on
// them), into the WAV file when recording.
void frame() {
    if (stream || !music) return;
    frame_phase += music->rate;
    int n = int(frame_phase / 60);
    frame_phase %= 60;
    buf.resize(size_t(n) * 2);
    render(buf.data(), n);
    if (!wav) return;
    std::vector<int16_t> pcm(buf.size());
    for (size_t i = 0; i < buf.size(); i++) pcm[i] = int16_t(buf[i] * 32767.0f);
    std::fwrite(pcm.data(), 2, pcm.size(), wav);
    wav_frames += uint32_t(n);
}

void bus(bool take) {
    if (!mutex) return;
    if (take) SDL_LockMutex(mutex);
    else SDL_UnlockMutex(mutex);
}

uint8_t z80_read(uint16_t a) {
    if (!music) return 0;
    return is_voice(a) ? voice.at(a) : driver_of(a).ram[a & 0x1FFF];
}

void z80_write(uint16_t a, uint8_t v) {
    if (!music) return;
    if (is_voice(a)) {
        voice.at(a) = v;
        return;
    }
    if (a == 0x84) music->drv.ram[a] = v; // the pause: both
    driver_of(a).ram[a & 0x1FFF] = v;
}

} // namespace audio
