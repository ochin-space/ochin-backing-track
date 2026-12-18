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
#include "midi_files.hpp"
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
    DRUM_PATTERN,
    DRUM_ENABLE,
    DRUM_BPM,
    DRUM_VOLUME,
    DRUM_STYLE,
    KICK_VOLUME,
    SNARE_VOLUME,
    HIHAT_VOLUME,
    RIDE_VOLUME,
    BASS_ENABLE,
    BASS_VOLUME,
    TEST_GAIN, BASS_STYLE, BASS_PATTERN, BASS_INSTRUMENT, BASS_KEY,
    CONTROL_IN, CONTROL_OUT, FACTORY_METER
};

struct Plugin {
    const float* input_l = nullptr;
    const float* input_r = nullptr;

    float* output_l = nullptr;
    float* output_r = nullptr;

    const float* dry_gain = nullptr;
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
    const float *drumPattern{}, *bassStyle{}, *bassPattern{}, *instrument{}, *key{};
    const float* factoryMeter = nullptr;
    MidiFiles files;
    Audio::BassSampleBank bass_bank;
    Audio::BassEngine bass_engine;
    Audio::BassSelection samples[3][66][4][4]{};
    unsigned take[66][4]{};
    int sound = 0, transpose = 0;

    void prepareBass()
    {
        for (int inst = 0; inst < 3; ++inst)
            for (int note = 12; note <= 65; ++note)
                for (int layer = 0; layer < 4; ++layer)
                    for (auto& sample : samples[inst][note][layer])
                        sample = bass_bank.selectWithRoot(
                            static_cast<Audio::BassInstrument>(inst), note, layer * 32 + 1);
    }

    void playBass(const Sequencer::MidiNote& n, uint64_t end)
    {
        constexpr int low[] = {26, 26, 12}, high[] = {45, 46, 65};
        int pitch = n.note + transpose;
        while (pitch < low[sound]) pitch += 12;
        while (pitch > high[sound]) pitch -= 12;
        const int layer = (n.velocity - 1) / 32;
        const auto& sample = samples[sound][pitch][layer][take[pitch][layer]++ % 4];
        bass_engine.trigger(sample.sample, pitch, sample.rootNote, n.velocity, 1, end);
    }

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
    Sequencer::MusicalClock musical_clock;
    uint64_t nextBar = 0;

    void playDrum(const Sequencer::MidiNote& n)
    {
        const float gain = n.velocity / 127.0f;
        switch (n.note) {
        case 35: case 36: kick_voice.trigger(&kick, gain); break;
        case 38: case 40: snare_voice.trigger(&snare, gain); break;
        case 42: case 44: hihat_voice.trigger(&hihat, gain); break;
        case 37: rimclick_voices[rimclick_voice_index++ % RIMCLICK_VOICES].trigger(&rimclick, gain); break;
        case 46: open_hihat_voices[open_hihat_voice_index++ % OPEN_HIHAT_VOICES].trigger(&open_hihat, gain); break;
        case 51: case 53: case 59: ride_voices[ride_voice_index++ % RIDE_VOICES].trigger(&ride, gain); break;
        }
    }
};

static LV2_Handle instantiate(
    const LV2_Descriptor*,
    double rate,
    const char* bundle_path,
    const LV2_Feature* const* features)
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

    p->prepareBass();
    p->files.init(features);
    const auto dir = std::string(bundle_path ? bundle_path : "") + "/patterns/";
    if (!p->files.parts[0].track.loadBank(dir + "drums/", true) ||
        !p->files.parts[1].track.loadBank(dir + "bass/", false)) {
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

    case FACTORY_METER: p->factoryMeter = static_cast<const float*>(data); break;
    case DRUM_PATTERN: p->drumPattern = static_cast<const float*>(data); break;
    case BASS_STYLE: p->bassStyle = static_cast<const float*>(data); break;
    case BASS_PATTERN: p->bassPattern = static_cast<const float*>(data); break;
    case BASS_INSTRUMENT: p->instrument = static_cast<const float*>(data); break;
    case BASS_KEY: p->key = static_cast<const float*>(data); break;
    case CONTROL_IN: p->files.input = static_cast<const LV2_Atom_Sequence*>(data); break;
    case CONTROL_OUT: p->files.output = static_cast<LV2_Atom_Sequence*>(data); break;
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

    p->files.run();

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

    auto choice = [](const float* port, int maximum, int fallback = 0) {
        return port && std::isfinite(*port)
            ? int(std::round(std::clamp(*port, 0.f, float(maximum)))) : fallback;
    };
    auto select = [&](const float* style, const float* pattern) {
        const int number = choice(pattern, 2);
        return number == 2 ? Sequencer::LoopTrack::separateFile : choice(style, 5) * 2 + number;
    };
    auto& kit = p->files.parts[0].track;
    auto& line = p->files.parts[1].track;
    kit.requested = select(p->drum_style, p->drumPattern);
    line.requested = select(p->bassStyle, p->bassPattern);
    const auto factoryBar = Sequencer::factoryMeters[
        choice(p->factoryMeter, Sequencer::factoryMeters.size() - 1)];
    const int sound = choice(p->instrument, 2);
    const int transpose = choice(p->key, 11, 4) - 4;

    p->musical_clock.configure(p->sample_rate, bpm, 480);

    if (!transport_running ||
        (!p->drums_were_enabled && !p->bass_was_enabled)) {
        p->musical_clock.reset();
        p->nextBar = 0;
    }
    if (!bass_enabled) p->bass_engine.stopAll();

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

        float drums = 0.0f;
        float bass = 0.0f;
        if (transport_running) {
            const auto tick = p->musical_clock.elapsedTick();
            if (tick >= p->nextBar) {
                kit.boundary(tick);
                line.boundary(tick);
                p->sound = sound;
                p->transpose = transpose;
                p->nextBar += Sequencer::transportBar(tick, factoryBar,
                    drums_enabled ? &kit : nullptr, bass_enabled ? &line : nullptr);
            }
            // Advance muted tracks too, so enabling one never replays old attacks.
            kit.process(tick, [&](const auto& note, uint64_t) {
                if (drums_enabled) p->playDrum(note);
            });
            line.process(tick, [&](const auto& note, uint64_t end) {
                if (bass_enabled) p->playBass(note, end);
            });
        }
        if (drums_enabled) {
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
            bass = p->bass_engine.process(
                p->musical_clock.elapsedTick()
            ) * bass_level;
        }

        if (transport_running)
            p->musical_clock.advance();

        p->output_l[i] = l * dry + drums + bass;
        p->output_r[i] = r * dry + drums + bass;
    }
}

static void cleanup(LV2_Handle instance)
{
    delete static_cast<Plugin*>(instance);
}

static const void* extension(const char* uri)
{
    static const LV2_Worker_Interface worker = {
        [](LV2_Handle h, LV2_Worker_Respond_Function reply, LV2_Worker_Respond_Handle ctx,
           uint32_t size, const void* data) {
            if (size != 1 || *static_cast<const uint8_t*>(data) >= MidiFiles::partCount)
                return LV2_WORKER_ERR_UNKNOWN;
            const auto i = *static_cast<const uint8_t*>(data);
            const uint8_t result[] = {i, static_cast<Plugin*>(h)->files.load(i)};
            return reply(ctx, sizeof(result), result);
        },
        [](LV2_Handle h, uint32_t size, const void* data) {
            const auto result = static_cast<const uint8_t*>(data);
            if (size != 2 || result[0] >= MidiFiles::partCount) return LV2_WORKER_ERR_UNKNOWN;
            auto& files = static_cast<Plugin*>(h)->files;
            auto& part = files.parts[result[0]];
            part.busy = false;
            if (!part.queued) {
                if (result[1]) {
                    files.accept(result[0]);
                    files.dirty = true;
                }
                part.notify = true;
            }
            return LV2_WORKER_SUCCESS;
        }, nullptr
    };
    static const LV2_State_Interface state = {
        [](LV2_Handle h, LV2_State_Store_Function store, LV2_State_Handle ctx,
           uint32_t, const LV2_Feature* const* features) {
            return static_cast<Plugin*>(h)->files.state(store, nullptr, ctx, features);
        },
        [](LV2_Handle h, LV2_State_Retrieve_Function retrieve, LV2_State_Handle ctx,
           uint32_t, const LV2_Feature* const* features) {
            return static_cast<Plugin*>(h)->files.state(nullptr, retrieve, ctx, features);
        }
    };
    if (!std::strcmp(uri, LV2_WORKER__interface)) return &worker;
    if (!std::strcmp(uri, LV2_STATE__interface)) return &state;
    return nullptr;
}

static const LV2_Descriptor descriptor = {
    PLUGIN_URI, instantiate, connect_port, nullptr, run, nullptr, cleanup, extension
};

LV2_SYMBOL_EXPORT
const LV2_Descriptor* lv2_descriptor(uint32_t index)
{
    return index == 0 ? &descriptor : nullptr;
}
