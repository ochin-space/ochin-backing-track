#pragma once

#include "midi_file_loader.hpp"
#include <array>
#include <algorithm>
#include <cstdio>

namespace Sequencer {

constexpr uint64_t whole = 4 * 480;
// Keep these in the same order as the factory_meter LV2 scale points.
constexpr std::array<uint64_t, 11> factoryMeters = {
    whole, whole / 2, 3 * whole / 4, 5 * whole / 4, 7 * whole / 4,
    3 * whole / 8, 5 * whole / 8, 6 * whole / 8, 7 * whole / 8,
    9 * whole / 8, 12 * whole / 8
};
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
    std::vector<MidiTimeSignature> signatures;

    // Return the distance to the next bar or meter change, whichever comes first.
    uint64_t barSpan(uint64_t position) const
    {
        if (signatures.empty()) return 0;
        auto next = std::upper_bound(signatures.begin(), signatures.end(), position,
            [](uint64_t t, const auto& meter) { return t < meter.tick; });
        uint64_t span = whole;
        if (next != signatures.begin()) {
            const auto& meter = *(next - 1);
            span = whole * meter.numerator / meter.denominator;
        }
        if (next != signatures.end())
            span = std::min(span, next->tick - position);
        return span;
    }

    bool load(const std::string& path, bool drums)
    {
        MidiPattern midi;
        if (!MidiFileLoader::load(path, midi)) return false;
        // Single-part exports may use any channel. Paired files use GM drums and bass on 1.
        bool hasDrums = false, hasBass = false;
        for (const auto& note : midi.notes) {
            hasDrums |= note.channel == 9;
            hasBass |= note.channel == 0;
        }
        return prepare(midi, drums, hasDrums && hasBass ? (drums ? 9 : 0) : -1);
    }

    bool prepare(const MidiPattern& midi, bool drums, int channel = -1)
    {
        if (!midi.durationTicks ||
            midi.notes.size() > 65536)
            return false;
        const auto scale = [&](uint64_t t) {
            return (t * 480 + midi.ticksPerQuarter / 2) / midi.ticksPerQuarter;
        };
        length = scale(midi.durationTicks);
        signatures.clear();
        for (auto meter : midi.timeSignatures) {
            meter.tick = scale(meter.tick);
            if (meter.tick < length) signatures.push_back(meter);
        }
        notes.clear();
        unsigned simultaneous = 0;
        for (auto n : midi.notes) {
            if (channel >= 0 && n.channel != channel) continue;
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
    static constexpr int separateFile = 12;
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

    uint64_t barSpan(uint64_t tick) const
    {
        return playing >= separateFile ? loop->barSpan(tick - cycle) : 0;
    }

    // Only the audio thread changes playback pointers. Swaps never free storage.
    void boundary(uint64_t tick)
    {
        const bool changed = replace && playing == separateFile;
        if (replace) {
            std::swap(custom, pending);
            replace = false;
        }
        // Factory parts restart each bar. Keep an imported multi-bar clip
        // running until the first shared boundary at or after its end.
        if (playing >= separateFile && requested == playing && !changed && tick &&
            tick - cycle < loop->length)
            return;
        playing = requested;
        loop = playing == separateFile ? &custom : &factory[playing];
        cycle = tick;
        index = 0;
    }

    template<class Trigger>
    void process(uint64_t tick, Trigger trigger)
    {
        if (!loop || !loop->length)
            return;
        if (playing < separateFile && tick >= cycle + loop->length) {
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

inline uint64_t transportBar(uint64_t tick, uint64_t factoryBar,
                             const LoopTrack* drums, const LoopTrack* bass)
{
    bool external = false;
    for (auto part : {drums, bass}) {
        if (part && part->playing >= LoopTrack::separateFile && part->loop->length) {
            external = true;
            if (auto span = part->barSpan(tick)) return span;
        }
    }
    // Standard MIDI without a time signature defaults to 4/4.
    return external ? whole : factoryBar;
}

} // namespace Sequencer
