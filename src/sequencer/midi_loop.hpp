#pragma once

#include "midi_file_loader.hpp"
#include <array>
#include <algorithm>
#include <cstdio>

namespace Sequencer {

constexpr uint64_t bar = 1920;
constexpr const char* styles[] = {"rock", "pop", "blues", "half_time", "jazz", "bossa_nova"};

inline bool supportedDrum(uint8_t n)
{
    switch (n) {
    case 35: case 36: case 37: case 38: case 40: case 42:
    case 44: case 46: case 51: case 53: case 59: return true;
    default: return false;
    }
}

struct MidiLoop {
    std::vector<MidiNote> notes;
    uint64_t length = 0;

    bool load(const std::string& path, bool drums)
    {
        MidiPattern midi;
        if (!MidiFileLoader::load(path, midi) || !midi.durationTicks ||
            midi.notes.size() > 65536)
            return false;
        for (auto meter : midi.timeSignatures)
            if (meter.numerator != 4 || meter.denominator != 4)
                return false;

        const auto scale = [&](uint64_t t) {
            return (t * 480 + midi.ticksPerQuarter / 2) / midi.ticksPerQuarter;
        };
        // Preserve trailing rests and pad short exports to a whole bar.
        length = ((scale(midi.durationTicks) + bar - 1) / bar) * bar;
        notes.clear();
        unsigned simultaneous = 0;
        for (auto n : midi.notes) {
            if (n.endTick <= n.startTick || (drums && !supportedDrum(n.note)))
                continue;
            n.startTick = scale(n.startTick);
            n.endTick = std::max(n.startTick + 1, scale(n.endTick));
            if (n.startTick >= length)
                continue;
            if (notes.empty() || notes.back().startTick != n.startTick)
                simultaneous = 0;
            if (++simultaneous > 64)
                return false;
            notes.push_back(n);
        }
        return !notes.empty();
    }
};

struct LoopTrack {
    std::array<MidiLoop, 12> factory;
    MidiLoop custom, pending;
    bool replace = false;
    int requested = 0;
    int playing = -1;
    const MidiLoop* loop = nullptr;
    size_t index = 0;
    uint64_t cycle = 0;

    bool loadBank(const std::string& dir, bool drums)
    {
        for (int i = 0; i < 12; ++i) {
            const auto path = dir + styles[i / 2] + (i % 2 ? "/02.mid" : "/01.mid");
            if (!factory[i].load(path, drums)) {
                std::fprintf(stderr, "Unable to load loop %s\n", path.c_str());
                return false;
            }
        }
        return true;
    }

    // Only the audio thread changes playback pointers. Swaps never free storage.
    void boundary(uint64_t tick)
    {
        const bool changed = replace && playing == 12;
        if (replace) {
            std::swap(custom, pending);
            replace = false;
        }
        if (requested == playing && !changed && tick)
            return;
        playing = requested;
        loop = playing == 12 ? &custom : &factory[playing];
        cycle = tick;
        index = 0;
    }

    template<class Trigger>
    void process(uint64_t tick, Trigger trigger)
    {
        if (!loop || !loop->length)
            return;
        if (tick >= cycle + loop->length) {
            cycle += loop->length;
            index = 0;
        }
        while (index < loop->notes.size() &&
               cycle + loop->notes[index].startTick <= tick) {
            const auto& n = loop->notes[index++];
            trigger(n, cycle + n.endTick);
        }
    }
};

} // namespace Sequencer
