#include <lv2/core/lv2.h>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <string>
#include <cstdio>

#include "audio/sample_player.hpp"
#include "audio/embedded_samples.hpp"
#include "audio/bass_engine.hpp"
#include "sequencer/musical_clock.hpp"
#include "sequencer/bass_event_sequencer.hpp"
#include "sequencer/bass_event_builder.hpp"
#include "sequencer/midi_file_loader.hpp"
#include <vector>
#include "audio/bass_sample_bank.hpp"
#include "audio/bass_freepats_loader.hpp"
#include "audio/bass_meatbass_loader.hpp"

#define PLUGIN_URI "urn:ochin:backing-track"

enum PortIndex {
    INPUT_L = 0,
    INPUT_R,
    OUTPUT_L,
    OUTPUT_R,
    DRY_GAIN,
    TEST_ENABLE,
    TEST_FREQ,
    TEST_GAIN,
    DRUM_ENABLE,
    DRUM_BPM,
    DRUM_VOLUME,
    DRUM_STYLE,
    KICK_VOLUME,
    SNARE_VOLUME,
    HIHAT_VOLUME,
    RIDE_VOLUME,
    BASS_ENABLE,
    BASS_VOLUME
};

enum DrumStyle {
    ROCK = 0,
    POP,
    BLUES,
    HALF_TIME,
    JAZZ,
    BOSSA_NOVA
};

struct Plugin {
    const float* input_l = nullptr;
    const float* input_r = nullptr;

    float* output_l = nullptr;
    float* output_r = nullptr;

    const float* dry_gain = nullptr;
    const float* test_enable = nullptr;
    const float* test_freq = nullptr;
    const float* test_gain = nullptr;

    const float* drum_enable = nullptr;
    const float* drum_bpm = nullptr;
    const float* drum_volume = nullptr;
    const float* drum_style = nullptr;
    const float* kick_volume = nullptr;
    const float* snare_volume = nullptr;
    const float* hihat_volume = nullptr;
    const float* ride_volume = nullptr;

    const float* bass_enable = nullptr;
    const float* bass_volume = nullptr;

    double sample_rate = 48000.0;
    double phase = 0.0;

    Audio::BassSampleBank bass_bank;
    Audio::BassEngine bass_engine;
    std::vector<Sequencer::BassEvent> bass_events;
    Sequencer::BassEventSequencer bass_sequencer;

    Audio::Sample kick;
    Audio::Sample snare;
    Audio::Sample hihat;
    Audio::Sample ride;
    Audio::Sample open_hihat;
    Audio::Sample rimclick;

    Audio::Voice kick_voice;
    Audio::Voice snare_voice;
    Audio::Voice hihat_voice;

    static constexpr unsigned int RIDE_VOICES = 16;
    static constexpr unsigned int OPEN_HIHAT_VOICES = 4;
    static constexpr unsigned int RIMCLICK_VOICES = 2;

    Audio::Voice ride_voices[RIDE_VOICES];
    Audio::Voice open_hihat_voices[OPEN_HIHAT_VOICES];
    Audio::Voice rimclick_voices[RIMCLICK_VOICES];

    unsigned int ride_voice_index = 0;
    unsigned int open_hihat_voice_index = 0;
    unsigned int rimclick_voice_index = 0;

    bool drums_were_enabled = false;
    bool bass_was_enabled = false;
    int previous_style = -1;
    Sequencer::MusicalClock musical_clock;
    uint64_t next_drum_tick = 0;
    unsigned int step = 0;
};

static void trigger_ride(Plugin* p)
{
    auto& voice = p->ride_voices[p->ride_voice_index];
    voice.trigger(&p->ride);
    p->ride_voice_index =
        (p->ride_voice_index + 1) % Plugin::RIDE_VOICES;
}

static void trigger_open_hihat(Plugin* p)
{
    auto& voice = p->open_hihat_voices[p->open_hihat_voice_index];
    voice.trigger(&p->open_hihat);
    p->open_hihat_voice_index =
        (p->open_hihat_voice_index + 1) % Plugin::OPEN_HIHAT_VOICES;
}

static void trigger_rimclick(Plugin* p)
{
    auto& voice = p->rimclick_voices[p->rimclick_voice_index];
    voice.trigger(&p->rimclick);
    p->rimclick_voice_index =
        (p->rimclick_voice_index + 1) % Plugin::RIMCLICK_VOICES;
}

static LV2_Handle instantiate(
    const LV2_Descriptor*,
    double rate,
    const char* bundle_path,
    const LV2_Feature* const*)
{
    auto* p = new Plugin();

    p->sample_rate = rate > 0.0 ? rate : 48000.0;

    p->bass_engine.setSampleRate(p->sample_rate);

    const bool samples_ok =
        p->kick.loadWav(
            EmbeddedSamples::KICK_WAV,
            EmbeddedSamples::KICK_WAV_SIZE
        ) &&
        p->snare.loadWav(
            EmbeddedSamples::SNARE_WAV,
            EmbeddedSamples::SNARE_WAV_SIZE
        ) &&
        p->hihat.loadWav(
            EmbeddedSamples::HIHAT_WAV,
            EmbeddedSamples::HIHAT_WAV_SIZE
        ) &&
        p->ride.loadWav(
            EmbeddedSamples::RIDE_WAV,
            EmbeddedSamples::RIDE_WAV_SIZE
        ) &&
        p->open_hihat.loadWav(
            EmbeddedSamples::OPEN_HIHAT_WAV,
            EmbeddedSamples::OPEN_HIHAT_WAV_SIZE
        ) &&
        p->rimclick.loadWav(
            EmbeddedSamples::RIMCLICK_WAV,
            EmbeddedSamples::RIMCLICK_WAV_SIZE
        );

    if (!samples_ok) {
        delete p;
        return nullptr;
    }

    const std::string bass_path =
        std::string(bundle_path ? bundle_path : "") +
        "/samples/bass/";

    std::string error;

    const bool bass_ok =
        Audio::BassFreePatsLoader::load(
            p->bass_bank, bass_path + "finger", false, &error
        ) &&
        Audio::BassFreePatsLoader::load(
            p->bass_bank, bass_path + "pick", true, &error
        ) &&
        Audio::BassMeatbassLoader::load(
            p->bass_bank, bass_path + "upright", &error
        );

    if (!bass_ok) {
        std::fprintf(stderr,
            "Ochin Backing Track: bass loading failed: %s\n",
            error.c_str());
        delete p;
        return nullptr;
    }

    const std::string midi_path =
        std::string(bundle_path ? bundle_path : "") +
        "/patterns/bass/rock/01.mid";

    Sequencer::MidiPattern midi;
    Sequencer::BassPattern pattern;

    if (!Sequencer::MidiFileLoader::load(midi_path, midi) ||
        midi.ticksPerQuarter != 480 ||
        !pattern.load(midi) ||
        !Sequencer::BassEventBuilder::build(
            pattern,
            p->bass_bank,
            Audio::BassInstrument::Fingerstyle,
            0,
            p->bass_events
        ) ||
        p->bass_events.size() != midi.notes.size() ||
        !p->bass_sequencer.configure(
            p->bass_events.data(),
            p->bass_events.size(),
            pattern.durationTicks
        )) {
        std::fprintf(stderr,
            "Ochin Backing Track: bass pattern loading failed\n");
        delete p;
        return nullptr;
    }

    return p;
}

static void connect_port(
    LV2_Handle instance,
    uint32_t port,
    void* data)
{
    auto* p = static_cast<Plugin*>(instance);

    switch (port) {
    case BASS_ENABLE: p->bass_enable = static_cast<const float*>(data); break;
    case BASS_VOLUME: p->bass_volume = static_cast<const float*>(data); break;
    case INPUT_L:     p->input_l = static_cast<const float*>(data); break;
    case INPUT_R:     p->input_r = static_cast<const float*>(data); break;
    case OUTPUT_L:    p->output_l = static_cast<float*>(data); break;
    case OUTPUT_R:    p->output_r = static_cast<float*>(data); break;
    case DRY_GAIN:    p->dry_gain = static_cast<const float*>(data); break;
    case TEST_ENABLE: p->test_enable = static_cast<const float*>(data); break;
    case TEST_FREQ:   p->test_freq = static_cast<const float*>(data); break;
    case TEST_GAIN:   p->test_gain = static_cast<const float*>(data); break;
    case DRUM_ENABLE: p->drum_enable = static_cast<const float*>(data); break;
    case DRUM_BPM:    p->drum_bpm = static_cast<const float*>(data); break;
    case DRUM_VOLUME: p->drum_volume = static_cast<const float*>(data); break;
    case DRUM_STYLE:  p->drum_style = static_cast<const float*>(data); break;
    case KICK_VOLUME:  p->kick_volume = static_cast<const float*>(data); break;
    case SNARE_VOLUME: p->snare_volume = static_cast<const float*>(data); break;
    case HIHAT_VOLUME: p->hihat_volume = static_cast<const float*>(data); break;
    case RIDE_VOLUME:  p->ride_volume = static_cast<const float*>(data); break;
    }
}

static void run(LV2_Handle instance, uint32_t n_samples)
{
    auto* p = static_cast<Plugin*>(instance);

    if (!p->output_l || !p->output_r)
        return;

    const float dry = p->dry_gain
        ? std::clamp(*p->dry_gain, 0.0f, 1.0f) : 1.0f;

    const bool test_enabled = p->test_enable &&
                              *p->test_enable >= 0.5f;

    const float freq = p->test_freq
        ? std::clamp(*p->test_freq, 100.0f, 1000.0f) : 440.0f;

    const float test_level = p->test_gain
        ? std::clamp(*p->test_gain, 0.0f, 0.5f) : 0.05f;

    const double phase_inc = freq / p->sample_rate;

    const bool drums_enabled = p->drum_enable &&
                               *p->drum_enable >= 0.5f;

    const bool bass_enabled = p->bass_enable &&
                              *p->bass_enable >= 0.5f;

    const float bass_level = p->bass_volume
        ? std::clamp(*p->bass_volume, 0.0f, 1.0f) : 0.35f;

    const bool transport_running = drums_enabled || bass_enabled;

    const float bpm = p->drum_bpm
        ? std::clamp(*p->drum_bpm, 40.0f, 240.0f) : 100.0f;

    const float drum_level = p->drum_volume
        ? std::clamp(*p->drum_volume, 0.0f, 1.0f) : 0.5f;

    const int style = p->drum_style
        ? std::clamp(static_cast<int>(std::round(*p->drum_style)),
                     0, 5)
        : ROCK;

    const bool shuffle = style == BLUES || style == JAZZ;
    const unsigned int steps_per_bar = shuffle ? 12 : 8;

    const uint64_t ticks_per_step = shuffle ? 160 : 240;

    p->musical_clock.configure(p->sample_rate, bpm, 480);

    if (!transport_running ||
        (!p->drums_were_enabled && !p->bass_was_enabled)) {
        p->musical_clock.reset();
    }

    if (drums_enabled &&
        (!p->drums_were_enabled || p->previous_style != style)) {

        const uint64_t step_index = static_cast<uint64_t>(
            std::ceil(std::max(
                0.0, p->musical_clock.preciseTick() - 1e-6
            ) / ticks_per_step)
        );

        p->next_drum_tick = step_index * ticks_per_step;
        p->step = step_index % steps_per_bar;
    }

    if (!bass_enabled) {
        p->bass_engine.stopAll();
        p->bass_sequencer.reset();
    }
    else if (!p->bass_was_enabled) {
        p->bass_sequencer.seek(
            static_cast<uint64_t>(std::ceil(std::max(
                0.0, p->musical_clock.preciseTick() - 1e-6
            )))
        );
    }

    p->previous_style = style;

    if (!drums_enabled) {
        p->kick_voice.sample = nullptr;
        p->snare_voice.sample = nullptr;
        p->hihat_voice.sample = nullptr;

        for (auto& voice : p->ride_voices)
            voice.sample = nullptr;

        for (auto& voice : p->open_hihat_voices)
            voice.sample = nullptr;

        for (auto& voice : p->rimclick_voices)
            voice.sample = nullptr;

        p->step = 0;
        p->next_drum_tick = 0;
    }

    p->drums_were_enabled = drums_enabled;
    p->bass_was_enabled = bass_enabled;

    const double drumIncrement = 48000.0 / p->sample_rate;
    const float kick_level = p->kick_volume
        ? std::clamp(*p->kick_volume, 0.0f, 1.0f) : 1.0f;

    const float snare_level = p->snare_volume
        ? std::clamp(*p->snare_volume, 0.0f, 1.0f) : 1.0f;

    const float hihat_level = p->hihat_volume
        ? std::clamp(*p->hihat_volume, 0.0f, 1.0f) : 1.0f;

    const float ride_level = p->ride_volume
        ? std::clamp(*p->ride_volume, 0.0f, 1.0f) : 1.0f;

    for (uint32_t i = 0; i < n_samples; ++i) {
        float l = p->input_l ? p->input_l[i] : 0.0f;
        float r = p->input_r ? p->input_r[i] : 0.0f;

        float tone = 0.0f;

        if (test_enabled) {
            tone = static_cast<float>(
                std::sin(2.0 * M_PI * p->phase)
            ) * test_level;
        }

        p->phase += phase_inc;

        if (p->phase >= 1.0)
            p->phase -= 1.0;

        float drums = 0.0f;
        float bass = 0.0f;

        if (drums_enabled) {
            if (p->musical_clock.reached(p->next_drum_tick)) {

                if (style == ROCK) {
                    p->hihat_voice.trigger(&p->hihat);

                    if (p->step == 0 || p->step == 4)
                        p->kick_voice.trigger(&p->kick);

                    if (p->step == 2 || p->step == 6)
                        p->snare_voice.trigger(&p->snare);
                }

                else if (style == POP) {
                    if (p->step == 0 || p->step == 4)
                        p->kick_voice.trigger(&p->kick);

                    if (p->step == 2 || p->step == 6) {
                        p->snare_voice.trigger(&p->snare);
                        p->hihat_voice.trigger(&p->hihat);
                    }
                }

                else if (style == BLUES) {
                    // Shuffle in triplets.
                    if (p->step == 0 || p->step == 6)
                        p->kick_voice.trigger(&p->kick);

                    if (p->step == 3 || p->step == 9)
                        p->snare_voice.trigger(&p->snare);

                    if (p->step == 0 || p->step == 2 ||
                        p->step == 3 || p->step == 5 ||
                        p->step == 6 || p->step == 8 ||
                        p->step == 9 || p->step == 11)
                        p->hihat_voice.trigger(&p->hihat);
                }

                else if (style == HALF_TIME) {
                    p->hihat_voice.trigger(&p->hihat);

                    if (p->step == 0)
                        p->kick_voice.trigger(&p->kick);

                    if (p->step == 4)
                        p->snare_voice.trigger(&p->snare);
                }

		else if (style == JAZZ) {
		    // Swing ride pattern.
		    if (p->step == 0 || p->step == 3 ||
		        p->step == 4 || p->step == 6 ||
		        p->step == 9 || p->step == 10)
		        trigger_ride(p);

		    if (p->step == 0 || p->step == 6)
		        p->kick_voice.trigger(&p->kick);

		    if (p->step == 3 || p->step == 9)
		        p->snare_voice.trigger(&p->snare);

		    // Occasional open hi-hat accents.
		    if (p->step == 10)
		        trigger_open_hihat(p);
		}

		else if (style == BOSSA_NOVA) {
		    // Bossa Nova with cross-stick.
		    if (p->step == 0 || p->step == 4)
		        p->kick_voice.trigger(&p->kick);

		    if (p->step == 2 || p->step == 6)
		        trigger_rimclick(p);

		    if (p->step == 0 || p->step == 2 ||
		        p->step == 4 || p->step == 6)
		        p->hihat_voice.trigger(&p->hihat);

		    // Open hi-hat accent at the end of the bar.
		    if (p->step == 7)
		        trigger_open_hihat(p);
		}

                p->step = (p->step + 1) % steps_per_bar;
                p->next_drum_tick += ticks_per_step;
            }

            float drum_sample =
                p->kick_voice.next(drumIncrement) * kick_level +
                p->snare_voice.next(drumIncrement) * snare_level +
                p->hihat_voice.next(drumIncrement) * hihat_level;

            for (auto& voice : p->rimclick_voices)
                drum_sample += voice.next(drumIncrement) * snare_level;

            for (auto& voice : p->open_hihat_voices)
                drum_sample += voice.next(drumIncrement) * hihat_level;

            for (auto& voice : p->ride_voices)
                drum_sample += voice.next(drumIncrement) * ride_level;

            drums = drum_sample * drum_level;
        }

        if (bass_enabled) {
            p->bass_sequencer.process(
                p->musical_clock.elapsedTick(),
                p->bass_engine,
                1.0f
            );

            bass = p->bass_engine.process(
                p->musical_clock.elapsedTick()
            ) * bass_level;
        }

        if (transport_running)
            p->musical_clock.advance();

        p->output_l[i] = l * dry + tone + drums + bass;
        p->output_r[i] = r * dry + tone + drums + bass;
    }
}

static void cleanup(LV2_Handle instance)
{
    delete static_cast<Plugin*>(instance);
}

static const LV2_Descriptor descriptor = {
    PLUGIN_URI,
    instantiate,
    connect_port,
    nullptr,
    run,
    nullptr,
    cleanup,
    nullptr
};

LV2_SYMBOL_EXPORT
const LV2_Descriptor* lv2_descriptor(uint32_t index)
{
    return index == 0 ? &descriptor : nullptr;
}
