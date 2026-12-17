#pragma once

#include <cstdint>
#include <cstddef>
#include <vector>
#include <algorithm>
#include <limits>
#include <cstring>
#include <utility>

namespace Sequencer {

struct MidiNote {
    uint64_t startTick = 0;
    uint64_t endTick = 0;
    uint8_t note = 0;
    uint8_t velocity = 0;
    uint8_t channel = 0;
};

struct MidiTempo {
    uint64_t tick = 0;
    uint32_t microsecondsPerQuarter = 500000;
};

struct MidiTimeSignature {
    uint64_t tick = 0;
    uint8_t numerator = 4;
    uint8_t denominator = 4;
};

struct MidiPattern {
    uint16_t ticksPerQuarter = 480;
    std::vector<MidiNote> notes;
    std::vector<MidiTempo> tempos;
    std::vector<MidiTimeSignature> timeSignatures;
    uint64_t durationTicks = 0;

    uint8_t timeSignatureNumerator = 4;
    uint8_t timeSignatureDenominator = 4;

    void clear()
    {
        notes.clear();
        tempos.clear();
        timeSignatures.clear();
        ticksPerQuarter = 480;
        durationTicks = 0;
        timeSignatureNumerator = 4;
        timeSignatureDenominator = 4;
    }
};

class MidiImporter {
    struct Reader {
        const uint8_t* data;
        size_t size;
        size_t pos = 0;

        bool read8(uint8_t& v)
        {
            if (pos >= size) return false;
            v = data[pos++];
            return true;
        }

        bool read16(uint16_t& v)
        {
            if (size - pos < 2) return false;
            v = (uint16_t(data[pos]) << 8) | data[pos + 1];
            pos += 2;
            return true;
        }

        bool read32(uint32_t& v)
        {
            if (size - pos < 4) return false;
            v = (uint32_t(data[pos]) << 24) |
                (uint32_t(data[pos + 1]) << 16) |
                (uint32_t(data[pos + 2]) << 8) |
                uint32_t(data[pos + 3]);
            pos += 4;
            return true;
        }

        bool readVLQ(uint32_t& value)
        {
            value = 0;

            for (int i = 0; i < 4; ++i) {
                uint8_t b;
                if (!read8(b)) return false;

                if (value > 0x0FFFFFFF >> 7)
                    return false;

                value = (value << 7) | (b & 0x7F);

                if (!(b & 0x80))
                    return true;
            }

            return false;
        }
    };

    struct Event {
        uint64_t tick;
        uint16_t track;
        uint8_t status;
        uint8_t a;
        uint8_t b;
    };

    struct PendingNote {
        uint64_t tick;
        uint16_t track;
        uint8_t note;
        uint8_t velocity;
        uint8_t channel;
    };

    static bool parseTrack(
        const uint8_t* data,
        size_t size,
        uint16_t trackIndex,
        std::vector<Event>& events,
        std::vector<MidiTempo>& tempos,
        std::vector<MidiTimeSignature>& timeSignatures,
        uint64_t& duration,
        uint64_t& trackEndTick,
        uint8_t& timeSignatureNumerator,
        uint8_t& timeSignatureDenominator)
    {
        Reader r{data, size};
        uint64_t tick = 0;
        uint8_t runningStatus = 0;

        while (r.pos < r.size) {
            uint32_t delta;
            if (!r.readVLQ(delta))
                return false;

            if (tick > std::numeric_limits<uint64_t>::max() - delta)
                return false;

            tick += delta;
            duration = std::max(duration, tick);

            uint8_t first;
            if (!r.read8(first))
                return false;

            uint8_t status;

            if (first & 0x80) {
                status = first;
            } else {
                if (runningStatus < 0x80 || runningStatus >= 0xF0)
                    return false;

                status = runningStatus;
                --r.pos;
            }

            if (status == 0xFF) {
                runningStatus = 0;

                uint8_t type;
                uint32_t length;

                if (!r.read8(type) || !r.readVLQ(length))
                    return false;

                if (length > r.size - r.pos)
                    return false;

                if (type == 0x51) {
                    if (length != 3)
                        return false;

                    uint32_t tempo =
                        (uint32_t(r.data[r.pos]) << 16) |
                        (uint32_t(r.data[r.pos + 1]) << 8) |
                        uint32_t(r.data[r.pos + 2]);

                    if (tempo == 0)
                        return false;

                    tempos.push_back({tick, tempo});
                }

                if (type == 0x58) {
                    if (length != 4)
                        return false;

                    const uint8_t numerator = r.data[r.pos];
                    const uint8_t denominatorPower = r.data[r.pos + 1];

                    if (numerator == 0 || denominatorPower > 7)
                        return false;

                    const uint8_t denominator =
                        static_cast<uint8_t>(1u << denominatorPower);

                    timeSignatures.push_back({tick, numerator, denominator});

                    if (tick == 0) {
                        timeSignatureNumerator = numerator;
                        timeSignatureDenominator = denominator;
                    }
                }

                r.pos += length;

                if (type == 0x2F) {
                    if (length != 0 || r.pos != r.size)
                        return false;
                    trackEndTick = tick;
                    return true;
                }

                continue;
            }

            if (status == 0xF0 || status == 0xF7) {
                runningStatus = 0;

                uint32_t length;
                if (!r.readVLQ(length) || length > r.size - r.pos)
                    return false;

                r.pos += length;
                continue;
            }

            if (status >= 0xF0)
                return false;

            if (status & 0x80)
                runningStatus = status;

            uint8_t command = status & 0xF0;
            uint8_t a, b = 0;

            if (!r.read8(a) || a >= 0x80)
                return false;

            if (command != 0xC0 && command != 0xD0) {
                if (!r.read8(b) || b >= 0x80)
                    return false;
            }

            if (command == 0x80 || command == 0x90) {
                events.push_back({tick, trackIndex, status, a, b});
            }
        }

        trackEndTick = tick;
        return true;
    }

public:
    bool load(const uint8_t* data, size_t size, MidiPattern& pattern)
    {
        if (!data || size < 14)
            return false;

        Reader r{data, size};

        if (std::memcmp(data, "MThd", 4) != 0)
            return false;

        r.pos = 4;

        uint32_t headerLength;
        uint16_t format, trackCount, division;

        if (!r.read32(headerLength) || headerLength < 6 ||
            headerLength > size - 8)
            return false;

        if (!r.read16(format) || !r.read16(trackCount) ||
            !r.read16(division))
            return false;

        if (format > 1 || trackCount == 0 ||
            (format == 0 && trackCount != 1) ||
            (division & 0x8000) || division == 0)
            return false;

        r.pos = 8 + headerLength;

        std::vector<Event> events;
        std::vector<MidiTempo> tempos;
        MidiPattern result;
        uint64_t duration = 0;
        std::vector<uint64_t> trackEndTicks;
        trackEndTicks.reserve(trackCount);

        for (uint16_t t = 0; t < trackCount; ++t) {
            if (r.size - r.pos < 8 ||
                std::memcmp(r.data + r.pos, "MTrk", 4) != 0)
                return false;

            r.pos += 4;

            uint32_t trackLength;
            if (!r.read32(trackLength) || trackLength > r.size - r.pos)
                return false;

            uint64_t trackEndTick = 0;

            if (!parseTrack(
                    r.data + r.pos,
                    trackLength,
                    t,
                    events,
                    tempos,
                    result.timeSignatures,
                    duration,
                    trackEndTick,
                    result.timeSignatureNumerator,
                    result.timeSignatureDenominator))
                return false;

            trackEndTicks.push_back(trackEndTick);
            r.pos += trackLength;
        }

        std::stable_sort(
            events.begin(), events.end(),
            [](const Event& a, const Event& b) {
                return a.tick < b.tick;
            });

        std::stable_sort(
            tempos.begin(), tempos.end(),
            [](const MidiTempo& a, const MidiTempo& b) {
                return a.tick < b.tick;
            });

        std::stable_sort(
            result.timeSignatures.begin(), result.timeSignatures.end(),
            [](const MidiTimeSignature& a, const MidiTimeSignature& b) {
                return a.tick < b.tick;
            });

        std::vector<PendingNote> pending;
        result.ticksPerQuarter = division;
        result.tempos = std::move(tempos);
        result.durationTicks = duration;

        for (const Event& e : events) {
            uint8_t command = e.status & 0xF0;
            uint8_t channel = e.status & 0x0F;

            bool noteOn = command == 0x90 && e.b != 0;

            if (noteOn) {
                pending.push_back({e.tick, e.track, e.a, e.b, channel});
                continue;
            }

            auto it = std::find_if(
                pending.begin(), pending.end(),
                [&](const PendingNote& p) {
                    return p.track == e.track &&
                          p.note == e.a &&
                          p.channel == channel;
                });

            if (it != pending.end()) {
                result.notes.push_back({
                    it->tick, e.tick,
                    it->note, it->velocity, it->channel
                });

                pending.erase(it);
            }
        }

        for (const PendingNote& p : pending) {
            if (p.track >= trackEndTicks.size())
                return false;

            uint64_t endTick = trackEndTicks[p.track];

            if (endTick > p.tick) {
                result.notes.push_back({
                    p.tick, endTick,
                    p.note, p.velocity, p.channel
                });
            }
        }

        std::stable_sort(
            result.notes.begin(), result.notes.end(),
            [](const MidiNote& a, const MidiNote& b) {
                return a.startTick < b.startTick;
            });

        pattern = std::move(result);
        return true;
    }
};

}
