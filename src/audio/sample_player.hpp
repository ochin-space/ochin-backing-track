#pragma once

#include <cstdint>
#include <cstddef>
#include <vector>
#include <cstring>

namespace Audio {

struct Sample {
    std::vector<float> data;

    bool loadWav(const uint8_t* wav, size_t size)
    {
        data.clear();

        if (!wav || size < 44)
            return false;

        auto read16 = [](const uint8_t* p) -> uint16_t {
            return uint16_t(p[0]) | (uint16_t(p[1]) << 8);
        };

        auto read32 = [](const uint8_t* p) -> uint32_t {
            return uint32_t(p[0]) |
                   (uint32_t(p[1]) << 8) |
                   (uint32_t(p[2]) << 16) |
                   (uint32_t(p[3]) << 24);
        };

        if (std::memcmp(wav, "RIFF", 4) != 0 ||
            std::memcmp(wav + 8, "WAVE", 4) != 0)
            return false;

        uint16_t format = 0;
        uint16_t channels = 0;
        uint16_t bits = 0;
        const uint8_t* audio = nullptr;
        size_t audioSize = 0;

        size_t pos = 12;

        while (pos + 8 <= size) {
            const uint8_t* chunk = wav + pos;
            uint32_t chunkSize = read32(chunk + 4);
            size_t payload = pos + 8;

            if (chunkSize > size - payload)
                return false;

            if (std::memcmp(chunk, "fmt ", 4) == 0) {
                if (chunkSize < 16)
                    return false;

                format = read16(wav + payload);
                channels = read16(wav + payload + 2);
                bits = read16(wav + payload + 14);
            }

            if (std::memcmp(chunk, "data", 4) == 0) {
                audio = wav + payload;
                audioSize = chunkSize;
            }

            pos = payload + chunkSize + (chunkSize & 1);
        }

        if (format != 1 || channels != 1 || bits != 16 ||
            !audio || audioSize < 2)
            return false;

        const size_t count = audioSize / 2;
        data.resize(count);

        for (size_t i = 0; i < count; ++i) {
            int16_t value = static_cast<int16_t>(
                read16(audio + i * 2)
            );

            data[i] = static_cast<float>(value) / 32768.0f;
        }

        return true;
    }

    float at(size_t position) const
    {
        return position < data.size() ? data[position] : 0.0f;
    }

    size_t length() const
    {
        return data.size();
    }
};

struct Voice {
    const Sample* sample = nullptr;
    double position = 0.0;
    float gain = 1.0f;

    void trigger(const Sample* s, float level = 1.0f)
    {
        sample = s;
        position = 0;
        gain = level;
    }

    float next(double increment = 1.0)
    {
        if (!sample || position >= sample->length()) {
            sample = nullptr;
            return 0.0f;
        }

        const size_t index = static_cast<size_t>(position);
        const float fraction = static_cast<float>(position - index);
        const float a = sample->at(index);
        position += increment;
        return (a + fraction * (sample->at(index + 1) - a)) * gain;
    }
};

}
