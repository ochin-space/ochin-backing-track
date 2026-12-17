#pragma once

#include <fstream>
#include <string>
#include <vector>
#include <cstdint>

#include "midi_importer.hpp"

namespace Sequencer {

class MidiFileLoader {
public:
    static bool load(
        const std::string& filename,
        MidiPattern& pattern)
    {
        std::ifstream file(
            filename,
            std::ios::binary | std::ios::ate
        );

        if (!file)
            return false;

        const auto size = file.tellg();

        if (size < 14 || size > 16 * 1024 * 1024)
            return false;

        std::vector<uint8_t> data(
            static_cast<size_t>(size)
        );

        file.seekg(0, std::ios::beg);

        if (!file.read(
                reinterpret_cast<char*>(data.data()),
                static_cast<std::streamsize>(data.size())))
            return false;

        MidiImporter importer;

        return importer.load(
            data.data(),
            data.size(),
            pattern
        );
    }
};

} // namespace Sequencer
