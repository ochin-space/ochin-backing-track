#include <iostream>

#include "../src/audio/sample_player.hpp"
#include "../src/audio/embedded_samples.hpp"

int main()
{
    Audio::Sample kick, snare, hihat;

    bool a = kick.loadWav(
        EmbeddedSamples::KICK_WAV,
        EmbeddedSamples::KICK_WAV_SIZE
    );

    bool b = snare.loadWav(
        EmbeddedSamples::SNARE_WAV,
        EmbeddedSamples::SNARE_WAV_SIZE
    );

    bool c = hihat.loadWav(
        EmbeddedSamples::HIHAT_WAV,
        EmbeddedSamples::HIHAT_WAV_SIZE
    );

    std::cout << "Kick:  " << a << " - " << kick.length() << " samples\n";
    std::cout << "Snare: " << b << " - " << snare.length() << " samples\n";
    std::cout << "HiHat: " << c << " - " << hihat.length() << " samples\n";

    return (a && b && c) ? 0 : 1;
}
