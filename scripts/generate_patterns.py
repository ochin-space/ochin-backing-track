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


def write(part, style, number, notes):
    track = bytearray.fromhex("00 ff 58 04 04 02 18 08")
    channel = 9 if part == "drums" else 0
    events = []
    for start, duration, pitch, velocity in notes:
        events.append((start, 144 + channel, pitch, velocity))
        events.append((start + duration, 128 + channel, pitch, 0))
    last = 0
    for tick, *message in sorted(events):
        track.extend(vlq(tick - last) + bytes(message))
        last = tick
    track.extend(vlq(1920 - last) + bytes.fromhex("ff 2f 00"))
    path = ROOT / part / style / f"{number:02}.mid"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(pack(">4sIHHH4sI", b"MThd", 6, 0, 1, 480, b"MTrk", len(track)) + track)


for (style, steps, kit, kicks), pair in zip(kits, lines):
    unit = 1920 // steps
    for number, line in enumerate(pair, 1):
        if number == 2:
            kit[36] = kicks
        write("drums", style, number, [
            (i * unit, 60, note, 127 if number == 1 or i % 2 == 0 else 94)
            for note, hits in kit.items() for i in hits])
        if line:
            write("bass", style, number, [
                (i * unit, unit - 30, note, 105 if i % 2 == 0 else 85)
                for i, note in enumerate(line) if note])
