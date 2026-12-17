#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "audio/bass_sample_bank.hpp"

namespace Audio {

class BassMeatbassLoader {
private:
    struct Mapping {
        const char* name;
        uint8_t root;
        uint8_t low;
        uint8_t high;
    };

    static constexpr Mapping zones[] = {
        {"a0",  21, 12, 22},
        {"c1",  24, 23, 25},
        {"eb1", 27, 26, 28},
        {"gb1", 30, 29, 31},
        {"a1",  33, 32, 34},
        {"c2",  36, 35, 37},
        {"eb2", 39, 38, 40},
        {"gb2", 42, 41, 43},
        {"a2",  45, 44, 46},
        {"c3",  48, 47, 49},
        {"eb3", 51, 50, 52},
        {"gb3", 54, 53, 55},
        {"a3",  57, 56, 58},
        {"c4",  57, 59, 65}
    };

public:
    static constexpr uint8_t VELOCITY_LAYERS = 4;
    static constexpr uint8_t ROUND_ROBIN_COUNT = 4;

    static bool load(
        BassSampleBank& bank,
        const std::string& directory,
        std::string* error = nullptr)
    {
        std::vector<std::unique_ptr<BassAsset>> pending;
        pending.reserve(224);

        for (const auto& zone : zones) {
            for (uint8_t velocity = 1; velocity <= VELOCITY_LAYERS; ++velocity) {
                const uint8_t velocityLow =
                    static_cast<uint8_t>((velocity - 1) * 32 + 1);
                const uint8_t velocityHigh =
                    static_cast<uint8_t>(velocity * 32);

                for (uint8_t rr = 1; rr <= ROUND_ROBIN_COUNT; ++rr) {
                    const std::string filename =
                        directory + "/" + zone.name +
                        "_vl" + std::to_string(velocity) +
                        "_rr" + std::to_string(rr) + ".wav";

                    auto asset = std::make_unique<BassAsset>();

                    if (!asset->load(
                            filename,
                            zone.root,
                            zone.low,
                            zone.high,
                            velocityLow,
                            velocityHigh,
                            rr,
                            error)) {
                        return false;
                    }

                    asset->instrument = BassInstrument::Upright;
                    pending.push_back(std::move(asset));
                }
            }
        }

        for (auto& asset : pending) {
            if (!bank.add(std::move(asset))) {
                if (error)
                    *error = "Unable to add Meatbass asset to sample bank";
                return false;
            }
        }

        return true;
    }
};

} // namespace Audio
