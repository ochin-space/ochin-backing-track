#pragma once

#include <cstdint>
#include <vector>

#include "audio/bass_sample_bank.hpp"
#include "sequencer/bass_pattern.hpp"
#include "sequencer/bass_event.hpp"
#include "sequencer/midi_transpose.hpp"

namespace Sequencer {

class BassEventBuilder {
public:
    static bool build(
        const BassPattern& pattern,
        Audio::BassSampleBank& bank,
        Audio::BassInstrument instrument,
        int transpose,
        std::vector<BassEvent>& events)
    {
        events.clear();

        if (!pattern.valid() || transpose < -12 || transpose > 12)
            return false;

        events.reserve(pattern.notes.size());

        for (const MidiNote& note : pattern.notes) {
            uint8_t transposedNote = 0;

            if (!transposeNote(note.note, transpose, transposedNote))
                continue;

            const Audio::BassSelection selection =
                bank.selectWithRoot(
                    instrument,
                    transposedNote,
                    note.velocity
                );

            if (!selection.valid())
                continue;

            BassEvent event;
            event.startTick = note.startTick;
            event.endTick = note.endTick;
            event.sample = selection.sample;
            event.midiNote = transposedNote;
            event.rootNote = selection.rootNote;
            event.velocity = note.velocity;

            events.push_back(event);
        }

        return !events.empty();
    }
};

} // namespace Sequencer
