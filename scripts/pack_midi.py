#!/usr/bin/env python3
"""Create one PiPedal upload containing all MIDI files under a directory."""
import argparse
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED


def pack(source, output):
    files = sorted(p for p in source.rglob("*")
                   if p.is_file() and not p.is_symlink()
                   and p.suffix.lower() in (".mid", ".midi"))
    if not files:
        raise ValueError(f"No MIDI files found in {source}")
    if output.suffix != ".zip":
        raise ValueError("Choose an output name ending in lowercase .zip")
    entries = {}
    for path in files:
        name = path.relative_to(source).with_suffix(".mid").as_posix()
        if name in entries:
            raise ValueError(f"Duplicate MIDI name after extension normalization: {name}")
        if path.stat().st_size > 16 * 1024 * 1024:
            raise ValueError(f"Exceeds the 16 MiB MIDI limit: {path}")
        with path.open("rb") as stream:
            if stream.read(4) != b"MThd":
                raise ValueError(f"Missing Standard MIDI header: {path}")
        entries[name] = path

    with ZipFile(output, "w") as archive:
        for name, path in entries.items():
            info = ZipInfo(f"{output.stem}/{name}")
            info.external_attr = 0o100644 << 16
            archive.writestr(info, path.read_bytes(), compress_type=ZIP_DEFLATED)
        # Some PiPedal versions leave short single-read HTTP bodies buffered.
        # A ZIP comment increases the transfer size without altering MIDI files.
        if output.stat().st_size < 32768:
            archive.comment = b"Ochin MIDI loops".ljust(32768)
    print(f"{output}: {len(entries)} MIDI files")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="directory with MIDI files and subfolders")
    parser.add_argument("output", type=Path, help="output .zip file")
    args = parser.parse_args()
    try:
        pack(args.source, args.output)
    except (OSError, ValueError) as error:
        parser.error(str(error))
