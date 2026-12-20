#ifdef NDEBUG
#undef NDEBUG
#endif
#include "frontend/audio_output.hpp"
#include "frontend/emulation_clock.hpp"
#include "tremu/core.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

using tremu::frontend::AudioOutput;
using tremu::frontend::EmulationClock;

static void test_clock() {
    for (int refresh : {30, 60, 120, 144, 240}) {
        for (float speed : {0.5f, 1.0f, 2.0f, 4.0f}) {
            EmulationClock clock;
            uint64_t cycles = 0;
            for (int i = 0; i < refresh * 10; ++i) {
                const auto budget = clock.budget(1.0 / refresh, speed);
                // les instruccions acaben en múltiples de 4 cicles
                const auto actual = (budget + 3) & ~3u;
                clock.consume(actual);
                cycles += actual;
            }
            const double expected = 10.0 * speed * EmulationClock::cycles_per_second;
            assert(std::abs(static_cast<double>(cycles) - expected) <= 4.0);
        }
    }
    EmulationClock clock;
    assert(clock.budget(60.0, 1.0f) <= 419431);
    clock.reset();
    assert(clock.budget(0.0, 1.0f) == 0);
}

static void test_sound_generation() {
    auto core = tremu::core::create_emulator_core();
    std::vector<uint8_t> rom(0x8000, 0);
    rom[0x100] = 0x18;
    rom[0x101] = 0xFE;
    rom[0x14D] = 0xE7;
    assert(core->load_rom(rom));
    core->write_byte(0xFF26, 0x80);
    core->write_byte(0xFF24, 0x77);
    core->write_byte(0xFF25, 0x11);
    core->write_byte(0xFF11, 0x80);
    core->write_byte(0xFF12, 0xF0);
    core->write_byte(0xFF13, 0x19);
    core->write_byte(0xFF14, 0x87);
    while (core->get_total_cycles() < 4194304) core->step_instruction();
    auto samples = core->get_audio_buffer();
    assert(samples.size() >= 96000 && samples.size() <= 96002);
    float peak = 0;
    for (float sample : samples) peak = std::max(peak, std::abs(sample));
    assert(peak > 0.05f);
    core->clear_audio_buffer();
    assert(core->get_audio_buffer().empty());
    assert(!core->get_recent_audio_samples().empty());
}

static void test_device_queue() {
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    assert(SDL_Init(SDL_INIT_AUDIO));
    AudioOutput output;
    assert(output.open());
    const std::vector<float> chunk(1600, 0.2f);
    // enviem centenars de paquets de cop, molt més ràpid del que el dispositiu pot buidar
    for (float speed : {0.25f, 1.0f, 2.0f, 4.0f}) {
        for (int i = 0; i < 200; ++i) {
            assert(output.submit(chunk, speed, 0.37f));
            assert(output.queued_ms() <= AudioOutput::max_latency_ms);
        }
    }
    output.reset();
    assert(output.queued_ms() == 0);
    assert(output.submit(chunk, 1.0f, 0.5f));
    assert(output.queued_ms() > 0);
    output.close();
    SDL_Quit();
}

int main() {
    test_clock();
    test_sound_generation();
    test_device_queue();
    std::cout << "Audio timing and bounded SDL queue passed\n";
}
