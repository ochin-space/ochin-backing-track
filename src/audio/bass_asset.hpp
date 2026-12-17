#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

#include "audio/bass_engine.hpp"
#include "audio/bass_sample_loader.hpp"

namespace Audio {

enum class BassInstrument : uint8_t {
    Fingerstyle = 0,
    Pick = 1,
    Upright = 2
};

struct BassAsset {
    BassAsset() = default;
    BassAsset(const BassAsset&) = delete;
    BassAsset& operator=(const BassAsset&) = delete;
    BassAsset(BassAsset&&) = delete;
    BassAsset& operator=(BassAsset&&) = delete;

    // Memoria proprietaria del campione.
    std::vector<int16_t> pcm;

    // Vista utilizzata da BassEngine.
    BassSample sample;

    // Strumento e metadati per la selezione del campione.
    BassInstrument instrument = BassInstrument::Fingerstyle;
    uint8_t rootNote = 0;
    uint8_t lowNote = 0;
    uint8_t highNote = 127;
    uint8_t velocityLow = 1;
    uint8_t velocityHigh = 127;
    uint8_t roundRobin = 0;

    bool load(
        const std::string& filename,
        uint8_t midiRoot,
        uint8_t midiLow,
        uint8_t midiHigh,
        uint8_t velLow = 1,
        uint8_t velHigh = 127,
        uint8_t rr = 0,
        std::string* error = nullptr)
    {
        sample = {};

        if (midiLow > midiHigh || velLow == 0 || velHigh < velLow) {
            if (error)
                *error = "Invalid MIDI note or velocity range";
            return false;
        }

        if (!BassWavLoader::load(filename, pcm, error))
            return false;

        rootNote = midiRoot;
        lowNote = midiLow;
        highNote = midiHigh;
        velocityLow = velLow;
        velocityHigh = velHigh;
        roundRobin = rr;

        // Aggiorna la vista solo dopo il caricamento completo.
        sample.data = pcm.data();
        sample.length = pcm.size();

        return sample.valid();
    }

    bool valid() const
    {
        return sample.valid();
    }

    const BassSample* getSample() const
    {
        return valid() ? &sample : nullptr;
    }
};

} // namespace Audio

