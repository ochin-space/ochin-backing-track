"""Check the exact archive layout used by PiPedal's single-root ZIP importer."""
import subprocess
import sys
import tempfile
from pathlib import Path
from zipfile import ZipFile

root = Path(__file__).resolve().parents[1]
patterns = root / "patterns"
with tempfile.TemporaryDirectory() as temp:
    archive = Path(temp) / "Ochin-MIDI.zip"
    subprocess.run([sys.executable, root / "scripts/pack_midi.py", patterns, archive],
                   check=True)
    with ZipFile(archive) as z:
        assert z.testzip() is None
        expected = {"Ochin-MIDI/" + p.relative_to(patterns).as_posix(): p
                    for p in patterns.rglob("*.mid")}
        assert len(expected) == 72
        assert sorted(z.namelist()) == sorted(expected)
        for name, source in expected.items():
            assert z.read(name) == source.read_bytes()
    assert archive.read_bytes() == (root / archive.name).read_bytes()

ttl = (root / "plugin.ttl").read_text()
assert ttl.count('pi:directory "OchinMidiLoops"') == 2
