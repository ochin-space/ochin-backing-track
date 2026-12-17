#pragma once

#include <cstdint>

namespace Sequencer {

inline bool transposeNote(
    uint8_t source,
    int semitones,
    uint8_t& result)
{
    if (semitones < -12 || semitones > 12)
        return false;

    const int note = static_cast<int>(source) + semitones;

    if (note < 0 || note > 127)
        return false;

    result = static_cast<uint8_t>(note);
    return true;
}

} // namespace Sequencer
