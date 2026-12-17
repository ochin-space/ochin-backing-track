#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "audio/bass_sample_bank.hpp"

namespace Audio {

class BassFreePatsLoader {
private:
    struct Mapping {
        const char* filename;
        uint8_t root;
        uint8_t low;
        uint8_t high;
    };

    static constexpr Mapping finger[] = {
        {"E.wav",  28, 26, 28},
        {"F.wav",  29, 29, 29},
        {"F#.wav", 30, 30, 30},
        {"G.wav",  31, 31, 31},
        {"G#.wav", 32, 32, 32},
        {"A.wav",  33, 33, 33},
        {"A#.wav", 34, 34, 34},
        {"B.wav",  35, 35, 35},
        {"C.wav",  36, 36, 36},
        {"C#.wav", 37, 37, 37},
        {"D.wav",  38, 38, 38},
        {"D#.wav", 39, 39, 45}
    };

    static constexpr Mapping pick[] = {
        {"E.wav",  28, 26, 28},
        {"F.wav",  29, 29, 29},
        {"F#.wav", 30, 30, 30},
        {"G.wav",  31, 31, 31},
        {"G#.wav", 32, 32, 32},
        {"A.wav",  33, 33, 33},
        {"A#.wav", 34, 34, 34},
        {"B.wav",  35, 35, 35},
        {"C.wav",  36, 36, 36},
        {"C#.wav", 37, 37, 37},
        {"D.wav",  38, 38, 38},
        {"D#.wav", 39, 39, 39},
        {"E2.wav", 40, 40, 46}
    };

public:
    static bool load(
        BassSampleBank& bank,
        const std::string& directory,
        bool picked,
        std::string* error = nullptr)
    {
        std::vector<std::unique_ptr<BassAsset>> pending;

        auto loadMappings = [&](const auto& mappings) {
            for (const auto& mapping : mappings) {
                auto asset = std::make_unique<BassAsset>();

                const std::string path =
                    directory + "/" + mapping.filename;

                if (!asset->load(
                        path,
                        mapping.root,
                        mapping.low,
                        mapping.high,
                        1, 127, 1, error))
                    return false;

                asset->instrument = picked
                    ? BassInstrument::Pick
                    : BassInstrument::Fingerstyle;

                pending.push_back(std::move(asset));
            }

            return true;
        };

        if (picked) {
            if (!loadMappings(pick))
                return false;
        } else {
            if (!loadMappings(finger))
                return false;
        }

        for (auto& asset : pending) {
            if (!bank.add(std::move(asset))) {
                if (error)
                    *error = "Unable to add bass asset to sample bank";
                return false;
            }
        }

        return true;
    }
};

} // namespace Audio
