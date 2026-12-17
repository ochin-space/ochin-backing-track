from pathlib import Path

files = {
    "KICK_WAV": "samples/kick.wav",
    "SNARE_WAV": "samples/snare.wav",
    "HIHAT_WAV": "samples/hihat.wav",
    "RIDE_WAV": "samples/ride.wav",
    "OPEN_HIHAT_WAV": "samples/open_hihat.wav",
    "RIMCLICK_WAV": "samples/rimclick.wav",
}

out = Path("src/audio/embedded_samples.hpp")

with out.open("w") as f:
    f.write("#pragma once\n")
    f.write("#include <cstdint>\n\n")
    f.write("namespace EmbeddedSamples {\n\n")

    for name, filename in files.items():
        data = Path(filename).read_bytes()

        f.write(f"static constexpr uint8_t {name}[] = {{\n")

        for i in range(0, len(data), 16):
            chunk = data[i:i+16]
            values = ", ".join(f"0x{b:02x}" for b in chunk)
            f.write("    " + values + ",\n")

        f.write("};\n")
        f.write(f"static constexpr unsigned int {name}_SIZE = sizeof({name});\n\n")

    f.write("}\n")

print(f"Created {out}")
