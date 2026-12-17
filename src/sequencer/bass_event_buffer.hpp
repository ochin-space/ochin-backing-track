#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "bass_event.hpp"

namespace Sequencer {

class BassEventBuffer {
private:
    enum class State : uint8_t {
        Free,
        Writing,
        Ready,
        Reading
    };

    struct Buffer {
        std::vector<BassEvent> events;
        uint64_t activationTick = 0;
        std::atomic<State> state{State::Free};
    };

    Buffer buffers[3];

    std::atomic<int> readyBuffer{-1};
    int activeBuffer = 0;

public:
    BassEventBuffer()
    {
        buffers[0].state.store(
            State::Reading, std::memory_order_relaxed);
    }

    bool prepare(
        const std::vector<BassEvent>& events,
        uint64_t activation)
    {
        if (activation == 0 ||
            readyBuffer.load(std::memory_order_acquire) != -1)
            return false;

        for (int i = 0; i < 3; ++i) {
            State expected = State::Free;

            if (!buffers[i].state.compare_exchange_strong(
                    expected, State::Writing,
                    std::memory_order_acq_rel))
                continue;

            buffers[i].events = events;
            buffers[i].activationTick = activation;

            buffers[i].state.store(
                State::Ready, std::memory_order_release);

            int noBuffer = -1;
            if (!readyBuffer.compare_exchange_strong(
                    noBuffer, i,
                    std::memory_order_release,
                    std::memory_order_relaxed)) {
                buffers[i].state.store(
                    State::Free, std::memory_order_release);
                return false;
            }

            return true;
        }

        return false;
    }

    bool activate(uint64_t currentTick)
    {
        const int next =
            readyBuffer.load(std::memory_order_acquire);

        if (next < 0 || currentTick < buffers[next].activationTick)
            return false;

        if (readyBuffer.exchange(-1, std::memory_order_acq_rel) != next)
            return false;

        buffers[next].state.store(
            State::Reading, std::memory_order_release);

        const int previous = activeBuffer;
        activeBuffer = next;

        buffers[previous].state.store(
            State::Free, std::memory_order_release);

        return true;
    }

    const BassEvent* data() const
    {
        return buffers[activeBuffer].events.data();
    }

    size_t size() const
    {
        return buffers[activeBuffer].events.size();
    }

    bool hasPending() const
    {
        return readyBuffer.load(std::memory_order_acquire) >= 0;
    }
};

} // namespace Sequencer
