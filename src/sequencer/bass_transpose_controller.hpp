#pragma once

#include <cstdint>

namespace Sequencer {

class BassTransposeController {
private:
    int currentTranspose = 0;
    int pendingTranspose = 0;
    uint64_t activationTick = 0;
    bool pending = false;

public:
    int current() const
    {
        return currentTranspose;
    }

    bool hasPending() const
    {
        return pending;
    }

    int requested() const
    {
        return pending ? pendingTranspose : currentTranspose;
    }

    bool request(int semitones, uint64_t nextBarTick)
    {
        if (semitones < -12 || semitones > 12)
            return false;

        if (nextBarTick == 0)
            return false;

        if (semitones == currentTranspose) {
            pending = false;
            pendingTranspose = currentTranspose;
            activationTick = 0;
            return true;
        }

        pendingTranspose = semitones;
        activationTick = nextBarTick;
        pending = true;
        return true;
    }

    bool update(uint64_t currentTick)
    {
        if (!pending || currentTick < activationTick)
            return false;

        currentTranspose = pendingTranspose;
        pending = false;
        activationTick = 0;
        return true;
    }

    void reset(int semitones = 0)
    {
        if (semitones < -12 || semitones > 12)
            semitones = 0;

        currentTranspose = semitones;
        pendingTranspose = semitones;
        activationTick = 0;
        pending = false;
    }
};

} // namespace Sequencer
