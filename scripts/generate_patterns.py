"""Rebuild factory loops, preserving the original Rock bass MIDI."""
from pathlib import Path
from struct import pack

ROOT = Path(__file__).resolve().parents[1] / "patterns"
# Style, steps per bar, General MIDI percussion lanes, alternate kick steps.
kits = [
    ("rock", 8, {36:[0,4], 38:[2,6], 42:range(8)}, [0,3,4,5]),
    ("pop", 8, {36:[0,4], 38:[2,6], 42:[2,6]}, [0,2,4,6]),
    ("blues", 12, {36:[0,6], 38:[3,9], 42:[0,2,3,5,6,8,9,11]}, [0,5,6,11]),
    ("half_time", 8, {36:[0], 38:[4], 42:range(8)}, [0,3,6]),
    ("jazz", 12, {51:[0,3,4,6,9,10], 36:[0,6], 38:[3,9], 46:[10]}, [0,5,9]),
    ("bossa_nova", 8, {36:[0,4], 37:[2,6], 42:[0,2,4,6], 46:[7]}, [0,3,4,7]),
]
# MIDI numbers in E. A zero leaves space between notes.
lines = [
    ([], [28,35,40,35,28,31,33,35]),
    ([28,0,35,35,28,0,40,35], [28,28,40,0,35,0,33,35]),
    ([28,0,35,37,0,35,28,0,35,37,0,38], [28,0,32,35,0,37,38,0,37,35,0,32]),
    ([28,0,0,35,28,0,31,33], [28,0,35,0,40,0,35,31]),
    ([28,0,0,32,0,0,35,0,0,37,0,0], [28,0,32,35,0,0,38,0,0,35,0,29]),
    ([28,0,0,28,35,0,0,35], [28,0,35,40,35,0,33,35]),
]


def vlq(value):
    data = [value & 127]
    while value > 127:
        value >>= 7
        data.insert(0, 128 | (value & 127))
    return bytes(data)


def write(part, style, number, notes, meter=(4, 4), bars=1):
    numerator, denominator = meter
    length = bars * 1920 * numerator // denominator
    track = bytearray((0, 255, 88, 4, numerator, denominator.bit_length() - 1, 24, 8))
    channel = 9 if part == "drums" else 0
    events = []
    for start, duration, pitch, velocity in notes:
        assert 0 <= start < start + duration <= length
        events.append((start, 144 + channel, pitch, velocity))
        events.append((start + duration, 128 + channel, pitch, 0))
    last = 0
    for tick, *message in sorted(events):
        track.extend(vlq(tick - last) + bytes(message))
        last = tick
    track.extend(vlq(length - last) + bytes.fromhex("ff 2f 00"))
    path = ROOT / part / style / f"{number}.mid"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(pack(">4sIHHH4sI", b"MThd", 6, 0, 1, 480, b"MTrk", len(track)) + track)


for (style, steps, kit, kicks), pair in zip(kits, lines):
    unit = 1920 // steps
    for number, line in enumerate(pair, 1):
        if number == 2:
            kit[36] = kicks
        write("drums", style, f"{number:02}", [
            (i * unit, 60, note, 127 if number == 1 or i % 2 == 0 else 94)
            for note, hits in kit.items() for i in hits])
        if line:
            write("bass", style, f"{number:02}", [
                (i * unit, unit - 30, note, 105 if i % 2 == 0 else 85)
                for i, note in enumerate(line) if note])

# Four-bar studies. Bass symbols indicate intervals above the current root.
# Each row gives the bass rhythm, kick, backbeat and cymbal attacks.
studies = [
    ("rock", "03-Overdrive", (4,4), "R.R5R.b4", [0,3,4], [2,6], range(8)),
    ("rock", "04-Three-Lanes", (3,4), "R.55b4", [0,3], [2,4], range(6)),
    ("pop", "03-Glass-Lights", (4,4), "R..5O.57", [0,2,4,6], [2,6], [1,3,5,7]),
    ("pop", "04-Carousel", (3,8), "R.5", [0], [2], [0,1,2]),
    ("blues", "03-Shuffle", (4,4), "R..5.66.75.3", [0,5,6,11], [3,9], [0,2,3,5,6,8,9,11]),
    ("blues", "04-Slow-Burn", (6,8), "R.3565", [0,2], [3], range(6)),
    ("half_time", "03-Low-Tide", (4,4), "R.....57", [0,3,7], [4], range(8)),
    ("half_time", "04-After-Dark", (4,4), "R..b..45", [0,2,5], [4], [0,2,3,4,6,7]),
    ("jazz", "03-Blue-Walk", (4,4), "R..3..5..6..", [0,6], [3,9], [0,3,5,6,9,11]),
    ("jazz", "04-Waltz", (3,4), "R..5..6.7", [0], [3,6], [0,3,5,6,8]),
    ("bossa_nova", "03-Copacabana", (4,4), "R..R5..5", [0,3,4,7], [0,3,6], range(8)),
    ("bossa_nova", "04-Quiet-Bay", (4,4), "R.5.O..5", [0,3,4,7], [2,5], range(8)),
]
intervals = dict(R=0, b=3, O=12, **{"3":4, "4":5, "5":7, "6":9, "7":10})
for style, name, meter, riff, kick, snare, hats in studies:
    size = 1920 * meter[0] // meter[1]
    unit = size // len(riff)
    assert unit * len(riff) == size
    bass, drums = [], []
    for bar, root in enumerate([28, 33, 28, 35]):
        offset = bar * size
        starts = [i for i, symbol in enumerate(riff) if symbol != "."]
        for i, end in zip(starts, starts[1:] + [len(riff)]):
            pitch = root + intervals[riff[i]]
            if bar == 3 and i == starts[-1]:
                pitch = 27  # D sharp leads back into E.
            if pitch > 45:
                pitch -= 12
            duration = (end - i) * unit - (55 if style == "bossa_nova" else 24)
            bass.append((offset + i * unit, duration, pitch, 109 if i == 0 else 86 + i % 4 * 4))
        side = 37 if style == "bossa_nova" else 38
        cymbal = 51 if style == "jazz" else 42
        backbeat = snare
        if style == "bossa_nova" and bar % 2:
            backbeat = [2,5] if snare == [0,3,6] else [0,3,6]
        for note, hits, level in [(36, kick, 110), (side, backbeat, 98), (cymbal, hats, 75)]:
            for i in hits:
                velocity = level if i % 2 == 0 else level - 12
                drums.append((offset + i * unit, 55, note, velocity))
        if bar == 3 and style not in ("jazz", "bossa_nova"):
            drums.extend([(offset + size - 115, 40, 38, 64), (offset + size - 60, 40, 38, 85)])
    write("bass", style, name, bass, meter, 4)
    write("drums", style, name, drums, meter, 4)

# These paired sources are single-track format 0 files at 480 PPQN.
for style, *_ in kits:
    for drum in sorted((ROOT / "drums" / style).glob("*.mid")):
        bass = ROOT / "bass" / style / drum.name
        tracks = [path.read_bytes() for path in (bass, drum)]
        assert all(data[:14] == pack(">4sIHHH", b"MThd", 6, 0, 1, 480) for data in tracks)
        target = ROOT / style / drum.name
        target.parent.mkdir(exist_ok=True)
        target.write_bytes(pack(">4sIHHH", b"MThd", 6, 1, 2, 480)
                           + b"".join(data[14:] for data in tracks))
