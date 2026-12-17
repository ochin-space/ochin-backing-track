#pragma once

#include <cstdint>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

#include "audio/bass_asset.hpp"

namespace Audio {

struct BassSelection {
    const BassSample* sample = nullptr;
    uint8_t rootNote = 0;

    bool valid() const {
        return sample && sample->valid();
    }
};


class BassSampleBank {
private:
    std::vector<std::unique_ptr<BassAsset>> assets;
    std::vector<size_t> roundRobinCounters;

    static bool sameGroup(const BassAsset& a, const BassAsset& b)
    {
        return a.instrument == b.instrument &&
               a.rootNote == b.rootNote &&
               a.lowNote == b.lowNote &&
               a.highNote == b.highNote &&
               a.velocityLow == b.velocityLow &&
               a.velocityHigh == b.velocityHigh;
    }

public:
    bool add(std::unique_ptr<BassAsset> asset)
    {
        if (!asset || !asset->valid())
            return false;

        for (const auto& existing : assets) {
            if (sameGroup(*existing, *asset) &&
                existing->roundRobin == asset->roundRobin)
                return false;
        }

        assets.push_back(std::move(asset));
        roundRobinCounters.push_back(0);
        return true;
    }

    size_t size() const
    {
        return assets.size();
    }

    void clear()
    {
        assets.clear();
        roundRobinCounters.clear();
    }

    const BassSample* select(
        BassInstrument instrument,
        uint8_t note,
        uint8_t velocity)
    {
        size_t leader = assets.size();

        for (size_t i = 0; i < assets.size(); ++i) {
            const BassAsset& a = *assets[i];

            if (a.valid() &&
                a.instrument == instrument &&
                note >= a.lowNote && note <= a.highNote &&
                velocity >= a.velocityLow &&
                velocity <= a.velocityHigh) {
                leader = i;
                break;
            }
        }

        if (leader == assets.size())
            return nullptr;

        const BassAsset& group = *assets[leader];
        size_t count = 0;

        for (const auto& item : assets) {
            if (item->valid() && sameGroup(*item, group))
                ++count;
        }

        if (count == 0)
            return nullptr;

        const size_t choice = roundRobinCounters[leader] % count;
        ++roundRobinCounters[leader];

        for (const auto& item : assets) {
            if (!item->valid() || !sameGroup(*item, group))
                continue;

            size_t rank = 0;

            for (const auto& other : assets) {
                if (other->valid() &&
                    sameGroup(*other, group) &&
                    other->roundRobin < item->roundRobin)
                    ++rank;
            }

            if (rank == choice)
                return item->getSample();
        }

        return nullptr;
    }

    BassSelection selectWithRoot(
        BassInstrument instrument,
        uint8_t note,
        uint8_t velocity)
    {
        BassSelection result;

        result.sample = select(instrument, note, velocity);

        if (!result.sample)
            return result;

        for (const auto& asset : assets) {
            if (asset->getSample() == result.sample) {
                result.rootNote = asset->rootNote;
                break;
            }
        }

        return result;
    }
};

} // namespace Audio
