#pragma once

#include <cstddef>
#include <cstdint>

#include "bass_event.hpp"
#include "audio/bass_engine.hpp"

namespace Sequencer {

class BassEventSequencer {
private:
    const BassEvent* events = nullptr;
    size_t eventCount = 0;
    uint64_t patternDuration = 0;
    size_t nextEvent = 0;
    uint64_t previousLoop = 0;
    bool hasPreviousLoop = false;

public:
    bool configure(
        const BassEvent* source,
        size_t count,
        uint64_t durationTicks)
    {
        if (!source || count == 0 || durationTicks == 0)
            return false;

        events = source;
        eventCount = count;
        patternDuration = durationTicks;
        reset();

        return true;
    }

    void reset()
    {
        nextEvent = 0;
        previousLoop = 0;
        hasPreviousLoop = false;
    }

    void seek(uint64_t absoluteTick)
    {
        if (!valid())
            return;

        previousLoop = absoluteTick / patternDuration;
        hasPreviousLoop = true;

        const uint64_t localTick = absoluteTick % patternDuration;

        nextEvent = 0;

        while (nextEvent < eventCount &&
               events[nextEvent].startTick < localTick) {
            ++nextEvent;
        }
    }

    bool valid() const
    {
        return events != nullptr &&
               eventCount > 0 &&
               patternDuration > 0;
    }

    void process(
        uint64_t patternTick,
        Audio::BassEngine& engine,
        float volume)
    {
        if (!valid())
            return;

        const uint64_t loop = patternTick / patternDuration;
        patternTick %= patternDuration;

        if (hasPreviousLoop && loop < previousLoop)
            return;

        if (hasPreviousLoop && loop > previousLoop)
            nextEvent = 0;

        previousLoop = loop;
        hasPreviousLoop = true;

        while (nextEvent < eventCount &&
               events[nextEvent].startTick <= patternTick) {
            const BassEvent& event = events[nextEvent];

            if (event.valid()) {
                engine.trigger(
                    event.sample,
                    event.midiNote,
                    event.rootNote,
                    event.velocity,
                    volume,
                    loop * patternDuration + event.endTick
                );
            }

            ++nextEvent;
        }
    }

    void nextLoop()
    {
        nextEvent = 0;
        previousLoop = 0;
        hasPreviousLoop = false;
    }
};

} // namespace Sequencer
