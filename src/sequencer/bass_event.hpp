#pragma once

#include <cstdint>

#include "audio/bass_engine.hpp"

namespace Sequencer {

struct BassEvent {
    uint64_t startTick = 0;
    uint64_t endTick = 0;

    const Audio::BassSample* sample = nullptr;

    uint8_t midiNote = 0;
    uint8_t rootNote = 0;
    uint8_t velocity = 0;

    bool valid() const
    {
        return sample &&
               sample->valid() &&
               velocity > 0;
    }
};

} // namespace Sequencer
