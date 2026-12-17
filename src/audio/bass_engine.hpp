
#pragma once

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace Audio {

struct BassSample {
    const int16_t* data = nullptr;
    size_t length = 0;

    bool valid() const {
        return data != nullptr && length > 1;
    }
};

class BassEngine {
public:
    static constexpr size_t MAX_VOICES = 8;
    static constexpr uint32_t RELEASE_SAMPLES = 1440;

    struct Voice {
        const BassSample* sample = nullptr;
        double position = 0.0;
        double increment = 1.0;
        float gain = 0.0f;
        bool active = false;
        uint64_t endTick = std::numeric_limits<uint64_t>::max();
        uint32_t releaseRemaining = RELEASE_SAMPLES;
        bool releasing = false;
    };

private:
    std::array<Voice, MAX_VOICES> voices {};
    double rateRatio = 1.0;
    uint32_t releaseSamples = RELEASE_SAMPLES;
    size_t next_voice = 0;
    std::array<double, 128> note_ratio {};

public:
    BassEngine()
    {
        for (size_t note = 0; note < note_ratio.size(); ++note) {
            note_ratio[note] = std::pow(
                2.0,
                static_cast<double>(note) / 12.0
            );
        }
    }


    void setSampleRate(double rate)
    {
        rateRatio = 48000.0 / rate;
        releaseSamples = static_cast<uint32_t>(
            std::max(1.0, std::round(RELEASE_SAMPLES / rateRatio)));
    }

    void trigger(
        const BassSample* sample,
        int midi_note,
        int root_note,
        uint8_t velocity,
        float volume,
        uint64_t endTick = std::numeric_limits<uint64_t>::max())
    {
        if (!sample || !sample->valid() || velocity == 0)
            return;

        if (midi_note < 0 || midi_note > 127 ||
            root_note < 0 || root_note > 127)
            return;

        Voice& voice = voices[next_voice];

        next_voice = (next_voice + 1) % MAX_VOICES;

        voice.sample = sample;
        voice.position = 0.0;

        voice.increment = rateRatio *
            note_ratio[static_cast<size_t>(midi_note)] /
            note_ratio[static_cast<size_t>(root_note)];

        voice.gain =
            (static_cast<float>(velocity) / 127.0f) * volume;

        voice.endTick = endTick;
        voice.releaseRemaining = releaseSamples;
        voice.releasing = false;
        voice.active = true;
    }

    float process(uint64_t currentTick = 0)
    {
        float output = 0.0f;

        for (auto& voice : voices) {
            if (!voice.active || !voice.sample)
                continue;

            const BassSample& sample = *voice.sample;

            size_t index =
                static_cast<size_t>(voice.position);

            if (index + 1 >= sample.length) {
                voice.active = false;
                continue;
            }

            float fraction =
                static_cast<float>(
                    voice.position - static_cast<double>(index)
                );

            float a = static_cast<float>(sample.data[index]);
            float b = static_cast<float>(sample.data[index + 1]);

            float value = a + (b - a) * fraction;

            if (currentTick >= voice.endTick)
                voice.releasing = true;

            float envelope = 1.0f;

            if (voice.releasing) {
                envelope =
                    static_cast<float>(voice.releaseRemaining) /
                    static_cast<float>(releaseSamples);

                if (--voice.releaseRemaining == 0)
                    voice.active = false;
            }

            output += (value / 32768.0f) *
                      voice.gain * envelope;

            voice.position += voice.increment;
        }

        return output;
    }

    void stopAll()
    {
        for (auto& voice : voices)
            voice.active = false;
    }
};

} // namespace Audio
