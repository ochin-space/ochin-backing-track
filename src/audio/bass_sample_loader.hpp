
#pragma once

#include <cstdint>
#include <cstddef>
#include <fstream>
#include <vector>
#include <string>
#include <limits>

namespace Audio {

class BassWavLoader {
private:
    static uint16_t read16(const uint8_t* p)
    {
        return static_cast<uint16_t>(p[0]) |
               (static_cast<uint16_t>(p[1]) << 8);
    }

    static uint32_t read32(const uint8_t* p)
    {
        return static_cast<uint32_t>(p[0]) |
               (static_cast<uint32_t>(p[1]) << 8) |
               (static_cast<uint32_t>(p[2]) << 16) |
               (static_cast<uint32_t>(p[3]) << 24);
    }

public:
    // Carica un WAV PCM16 mono a 48000 Hz.
    // La memoria risultante appartiene al vettore pcm.
    // Da chiamare esclusivamente fuori dal callback audio.

    static bool load(
        const std::string& filename,
        std::vector<int16_t>& pcm,
        std::string* error = nullptr)
    {
        pcm.clear();

        auto fail = [&](const char* message) {
            if (error)
                *error = message;
            return false;
        };

        std::ifstream file(filename, std::ios::binary);

        if (!file)
            return fail("Cannot open WAV file");

        file.seekg(0, std::ios::end);
        std::streamoff fileSize = file.tellg();

        if (fileSize < 44)
            return fail("WAV file too small");

        if (static_cast<uintmax_t>(fileSize) >
            static_cast<uintmax_t>(
                std::numeric_limits<size_t>::max()))
            return fail("WAV file too large");

        file.seekg(0, std::ios::beg);

        std::vector<uint8_t> bytes(
            static_cast<size_t>(fileSize));

        if (!file.read(
                reinterpret_cast<char*>(bytes.data()),
                fileSize))
            return fail("Cannot read WAV file");

        const uint8_t* data = bytes.data();
        const size_t size = bytes.size();

        if (data[0] != 'R' || data[1] != 'I' ||
            data[2] != 'F' || data[3] != 'F' ||
            data[8] != 'W' || data[9] != 'A' ||
            data[10] != 'V' || data[11] != 'E')
            return fail("Invalid RIFF/WAVE header");

        uint32_t riffSize = read32(data + 4);

        if (riffSize < 36 ||
            static_cast<uint64_t>(riffSize) + 8 > size)
            return fail("Invalid RIFF size");

        bool haveFormat = false;
        bool haveData = false;

        uint16_t format = 0;
        uint16_t channels = 0;
        uint16_t bits = 0;
        uint32_t sampleRate = 0;

        size_t dataOffset = 0;
        size_t dataSize = 0;

        size_t position = 12;
        const size_t riffEnd =
            static_cast<size_t>(riffSize) + 8;

        while (position + 8 <= riffEnd) {
            const uint8_t* chunk = data + position;
            uint32_t chunkSize = read32(chunk + 4);

            position += 8;

            if (chunkSize > riffEnd - position)
                return fail("Invalid WAV chunk size");

            if (chunk[0] == 'f' && chunk[1] == 'm' &&
                chunk[2] == 't' && chunk[3] == ' ') {

                if (chunkSize < 16)
                    return fail("Invalid WAV format chunk");

                format = read16(data + position);
                channels = read16(data + position + 2);
                sampleRate = read32(data + position + 4);
                bits = read16(data + position + 14);

                haveFormat = true;
            }

            if (chunk[0] == 'd' && chunk[1] == 'a' &&
                chunk[2] == 't' && chunk[3] == 'a') {

                if (!haveData) {
                    dataOffset = position;
                    dataSize = chunkSize;
                    haveData = true;
                }
            }

            position += chunkSize;

            if (chunkSize & 1) {
                if (position >= riffEnd)
                    return fail("Invalid WAV padding");

                ++position;
            }
        }

        if (!haveFormat || !haveData)
            return fail("Missing WAV format or data chunk");

        if (format != 1)
            return fail("WAV is not integer PCM");

        if (channels != 1)
            return fail("WAV must be mono");

        if (bits != 16)
            return fail("WAV must be 16-bit");

        if (sampleRate != 48000)
            return fail("WAV must be 48000 Hz");

        if (dataSize == 0 || (dataSize % 2) != 0)
            return fail("Invalid PCM data size");

        pcm.resize(dataSize / 2);

        for (size_t i = 0; i < pcm.size(); ++i) {
            pcm[i] = static_cast<int16_t>(
                read16(data + dataOffset + i * 2));
        }

        if (error)
            error->clear();

        return true;
    }
};

} // namespace Audio
