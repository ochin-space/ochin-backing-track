import wave
import math
import random
import struct

SAMPLE_RATE = 48000
random.seed(42)

def save_wav(filename, samples):
    peak = max(abs(x) for x in samples) or 1.0
    with wave.open("samples/" + filename, "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(SAMPLE_RATE)
        data = bytearray()
        for x in samples:
            value = max(-1.0, min(1.0, x / peak * 0.85))
            data.extend(struct.pack("<h", int(value * 32767)))
        f.writeframes(data)

# Kick with a downward pitch sweep and an attack transient
samples = []
for i in range(int(0.30 * SAMPLE_RATE)):
    t = i / SAMPLE_RATE
    freq = 42 + 115 * math.exp(-t * 24)
    phase = 2 * math.pi * (42*t + 115/24 * (1-math.exp(-24*t)))
    body = math.sin(phase) * math.exp(-t * 13)
    click = 0.18 * math.exp(-t * 180) * math.sin(2*math.pi*1800*t)
    samples.append(body + click)
save_wav("kick.wav", samples)

# Snare with noise and a pitched component
samples = []
for i in range(int(0.24 * SAMPLE_RATE)):
    t = i / SAMPLE_RATE
    noise = random.uniform(-1, 1) * math.exp(-t * 19)
    tone = math.sin(2 * math.pi * 185 * t) * math.exp(-t * 25)
    samples.append(0.72 * noise + 0.28 * tone)
save_wav("snare.wav", samples)

# Hi-hat with high-frequency metallic noise
samples = []
previous = 0.0
for i in range(int(0.10 * SAMPLE_RATE)):
    t = i / SAMPLE_RATE
    noise = random.uniform(-1, 1)
    high = noise - previous
    previous = noise
    envelope = math.exp(-t * 42)
    samples.append(high * envelope)
save_wav("hihat.wav", samples)

print("Campioni WAV generati correttamente.")
