#pragma once

#include <cstdint>

namespace Sequencer {

class MusicalClock {
private:
    double sampleRate = 48000.0;
    double bpm = 120.0;
    double ticksPerQuarter = 480.0;
    double currentTick = 0.0;
    double ticksPerSample = 0.0;

    void updateIncrement()
    {
        ticksPerSample =
            (bpm * ticksPerQuarter) / (60.0 * sampleRate);
    }

public:
    MusicalClock()
    {
        updateIncrement();
    }

    bool configure(double rate, double tempo, uint16_t ppqn = 480)
    {
        if (rate <= 0.0 || tempo < 40.0 ||
            tempo > 240.0 || ppqn == 0)
            return false;

        sampleRate = rate;
        bpm = tempo;
        ticksPerQuarter = static_cast<double>(ppqn);

        updateIncrement();
        return true;
    }

    void reset(uint64_t tick = 0)
    {
        currentTick = static_cast<double>(tick);
    }

    void advance()
    {
        currentTick += ticksPerSample;
    }

    uint64_t tick() const
    {
        return static_cast<uint64_t>(currentTick + 0.5);
    }

    uint64_t elapsedTick() const
    {
        return static_cast<uint64_t>(currentTick + 1e-6);
    }

    double preciseTick() const
    {
        return currentTick;
    }

    bool reached(uint64_t targetTick) const
    {
        return currentTick + 1e-6 >= static_cast<double>(targetTick);
    }

    double increment() const
    {
        return ticksPerSample;
    }
};

} // namespace Sequencer
