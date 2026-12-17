#pragma once

#include <cstdint>
#include <vector>

#include "midi_importer.hpp"

namespace Sequencer {

struct BassPattern {
    std::vector<MidiNote> notes;
    std::vector<MidiTimeSignature> timeSignatures;

    uint16_t ticksPerQuarter = 480;
    uint64_t durationTicks = 0;

    bool valid() const
    {
        return ticksPerQuarter > 0 &&
               durationTicks > 0 &&
               !notes.empty();
    }

    bool load(const MidiPattern& source)
    {
        notes.clear();

        if (source.ticksPerQuarter == 0 ||
            source.durationTicks == 0 ||
            source.notes.empty()) {
            return false;
        }

        notes = source.notes;
        timeSignatures = source.timeSignatures;
        ticksPerQuarter = source.ticksPerQuarter;
        durationTicks = source.durationTicks;

        return valid();
    }

    void clear()
    {
        notes.clear();
        timeSignatures.clear();
        ticksPerQuarter = 480;
        durationTicks = 0;
    }
};

} // namespace Sequencer
