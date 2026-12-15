#include <lv2/core/lv2.h>
#include <cmath>
#include <algorithm>
#include <cstdint>

#include "audio/sample_player.hpp"
#include "audio/embedded_samples.hpp"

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
    DRUM_VOLUME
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

    double sample_rate = 48000.0;
    double phase = 0.0;

    Audio::Sample kick;
    Audio::Sample snare;
    Audio::Sample hihat;

    Audio::Voice kick_voice;
    Audio::Voice snare_voice;
    Audio::Voice hihat_voice;

    bool drums_were_enabled = false;
    double samples_until_step = 0.0;
    unsigned int step = 0;
};

static LV2_Handle instantiate(
    const LV2_Descriptor*,
    double rate,
    const char*,
    const LV2_Feature* const*)
{
    auto* p = new Plugin();

    p->sample_rate = rate > 0.0 ? rate : 48000.0;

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
        );

    if (!samples_ok) {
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

    const float bpm = p->drum_bpm
        ? std::clamp(*p->drum_bpm, 40.0f, 240.0f) : 100.0f;

    const float drum_level = p->drum_volume
        ? std::clamp(*p->drum_volume, 0.0f, 1.0f) : 0.5f;

    const double step_interval = p->sample_rate * 30.0 / bpm;

    if (drums_enabled && !p->drums_were_enabled) {
        p->step = 0;
        p->samples_until_step = 0.0;
    }

    if (!drums_enabled) {
        p->kick_voice.sample = nullptr;
        p->snare_voice.sample = nullptr;
        p->hihat_voice.sample = nullptr;
        p->step = 0;
        p->samples_until_step = 0.0;
    }

    p->drums_were_enabled = drums_enabled;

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

        if (drums_enabled) {
            if (p->samples_until_step <= 0.0) {
                // Hi-hat on every eighth note.
                p->hihat_voice.trigger(&p->hihat);

                // Kick on beats 1 and 3.
                if (p->step == 0 || p->step == 4)
                    p->kick_voice.trigger(&p->kick);

                // Snare on beats 2 and 4.
                if (p->step == 2 || p->step == 6)
                    p->snare_voice.trigger(&p->snare);

                p->step = (p->step + 1) % 8;
                p->samples_until_step += step_interval;
            }

            drums = (
                p->kick_voice.next() +
                p->snare_voice.next() +
                p->hihat_voice.next()
            ) * drum_level;

            p->samples_until_step -= 1.0;
        }

        p->output_l[i] = l * dry + tone + drums;
        p->output_r[i] = r * dry + tone + drums;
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
