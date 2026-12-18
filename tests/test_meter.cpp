#include "sequencer/midi_loop.hpp"
#include <iostream>
#include <filesystem>

#define CHECK(test) do { if (!(test)) { std::cerr << "Failed: " #test << '\n'; return 1; } } while (0)

int main(int argc, char** argv)
{
    CHECK(argc == 2);
    for (auto style : Sequencer::styles) {
        auto root = std::filesystem::path(argv[1]);
        unsigned count = 0;
        for (auto& entry : std::filesystem::directory_iterator(root / "bass" / style)) {
            auto name = entry.path().filename();
            if (name.extension() != ".mid") continue;
            Sequencer::MidiLoop line, kit;
            CHECK(line.load(entry.path().string(), false));
            CHECK(kit.load((root / "drums" / style / name).string(), true));
            CHECK(line.barSpan(0) && line.barSpan(0) == kit.barSpan(0));
            CHECK(line.length == kit.length);
            CHECK(line.length == line.barSpan(0) * (name.string().size() == 6 ? 1 : 4));
            Sequencer::MidiLoop split;
            for (auto part : {&line, &kit}) {
                CHECK(split.load((root / style / name).string(), part == &kit));
                CHECK(split.length == part->length && split.barSpan(0) == part->barSpan(0));
                CHECK(split.notes.size() == part->notes.size());
                for (size_t i = 0; i < split.notes.size(); ++i) {
                    auto& a = split.notes[i];
                    auto& b = part->notes[i];
                    CHECK(a.startTick == b.startTick && a.endTick == b.endTick &&
                          a.note == b.note && a.velocity == b.velocity);
                }
            }
            ++count;
        }
        CHECK(count == 4);
    }

    Sequencer::LoopTrack bass;
    bass.requested = 12;
    bass.pending.length = 2160;
    bass.pending.signatures = {{0, 3, 8}, {720, 3, 4}};
    bass.pending.notes = {{0, 100, 28, 90, 0}, {720, 820, 30, 90, 0},
                          {1920, 2020, 32, 90, 0}};
    bass.replace = true;
    std::vector<uint64_t> attacks;
    auto render = [&](uint64_t tick) {
        bass.process(tick, [&](const auto&, uint64_t end) { attacks.push_back(end - 100); });
    };
    bass.boundary(0);
    CHECK(bass.barSpan(0) == 720);
    Sequencer::LoopTrack drums;
    drums.boundary(0);
    for (auto bar : Sequencer::factoryMeters) {
        CHECK(Sequencer::transportBar(0, bar, &drums, nullptr) == bar);
        CHECK(Sequencer::transportBar(0, bar, &drums, &bass) == 720);
    }
    drums.requested = 12;
    drums.custom.signatures = {{0, 6, 8}};
    drums.custom.length = 1440;
    drums.boundary(0);
    CHECK(Sequencer::transportBar(0, 2400, &drums, &bass) == 1440);
    CHECK(Sequencer::transportBar(0, 2400, nullptr, &bass) == 720);
    render(0);
    bass.boundary(720);
    CHECK(bass.barSpan(720) == 1440);
    render(720);
    render(1920);
    bass.boundary(2160);
    CHECK(bass.barSpan(2160) == 720);
    render(2160);
    CHECK(attacks == std::vector<uint64_t>({0, 720, 1920, 2160}));

    // The other part supplies the clock. Wait for a complete bar before looping.
    bass.custom.signatures.clear();
    bass.custom.length = 2050;
    bass.boundary(0);
    CHECK(bass.barSpan(0) == 0);
    CHECK(Sequencer::transportBar(0, 720, nullptr, &bass) == 1920);
    attacks.clear();
    render(0);
    render(2050);
    render(2159);
    CHECK(attacks.size() == 3);
    bass.boundary(2160);
    render(2160);
    CHECK(attacks.back() == 2160);
}
