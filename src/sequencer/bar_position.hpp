#pragma once

#include <cstdint>
#include <limits>
#include "midi_importer.hpp"
#include "bass_pattern.hpp"

namespace Sequencer {

class BarPosition {
public:
    static uint64_t ticksPerBar(
        uint16_t ticksPerQuarter,
        uint8_t numerator,
        uint8_t denominator)
    {
        if (ticksPerQuarter == 0 ||
            numerator == 0 ||
            denominator == 0)
            return 0;

        const uint64_t ticks =
            static_cast<uint64_t>(ticksPerQuarter) *
            numerator * 4;

        if (ticks % denominator != 0)
            return 0;

        return ticks / denominator;
    }

    static uint64_t nextBarBoundary(
        const BassPattern& pattern,
        uint64_t currentTick)
    {
        if (pattern.ticksPerQuarter == 0)
            return 0;

        uint64_t segmentStart = 0;
        uint8_t numerator = 4;
        uint8_t denominator = 4;

        for (const auto& change : pattern.timeSignatures) {
            if (change.tick > currentTick)
                break;

            segmentStart = change.tick;
            numerator = change.numerator;
            denominator = change.denominator;
        }

        const uint64_t barTicks =
            ticksPerBar(pattern.ticksPerQuarter, numerator, denominator);

        if (barTicks == 0)
            return 0;

        const uint64_t elapsed = currentTick - segmentStart;
        const uint64_t bars = elapsed / barTicks + 1;

        if (bars >
            (std::numeric_limits<uint64_t>::max() - segmentStart) /
            barTicks)
            return 0;

        return segmentStart + bars * barTicks;
    }

    static uint64_t nextBarBoundary(
        const MidiPattern& pattern,
        uint64_t currentTick)
    {
        if (pattern.ticksPerQuarter == 0)
            return 0;

        uint64_t segmentStart = 0;
        uint8_t numerator = pattern.timeSignatureNumerator;
        uint8_t denominator = pattern.timeSignatureDenominator;

        for (const auto& change : pattern.timeSignatures) {
            if (change.tick > currentTick)
                break;

            segmentStart = change.tick;
            numerator = change.numerator;
            denominator = change.denominator;
        }

        const uint64_t barTicks =
            ticksPerBar(pattern.ticksPerQuarter, numerator, denominator);

        if (barTicks == 0)
            return 0;

        const uint64_t elapsed = currentTick - segmentStart;
        const uint64_t bars = elapsed / barTicks + 1;

        if (bars >
            (std::numeric_limits<uint64_t>::max() - segmentStart) /
            barTicks)
            return 0;

        return segmentStart + bars * barTicks;
    }
};

} // namespace Sequencer
