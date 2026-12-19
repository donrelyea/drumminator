#!/usr/bin/env python3
"""Trim FreePats MuldjordKit into a compact Drumminator factory pack."""

from __future__ import annotations

import os
import subprocess
import sys
from pathlib import Path

SRC = Path(sys.argv[1] if len(sys.argv) > 1 else "/tmp/muldjord/muldjordkit/samples")
DST = Path(sys.argv[2] if len(sys.argv) > 2 else "/workspace/Samples")


def numbered(folder: Path) -> list[Path]:
    files = [p for p in folder.iterdir() if p.suffix.lower() == ".flac"]
    files.sort(key=lambda p: int(p.name.split("-")[0]))
    return files


def pick(files: list[Path], indexes: list[int]) -> list[Path]:
    out = []
    for i in indexes:
        i = max(0, min(len(files) - 1, i))
        out.append(files[i])
    return out


def render(src: Path, dst: Path, seconds: float, pitch: float = 1.0) -> None:
    dst.parent.mkdir(parents=True, exist_ok=True)
    filters = [
        f"atrim=0:{seconds:.3f}",
        "afade=t=out:st={:.3f}:d=0.04".format(max(0.02, seconds - 0.04)),
        "aformat=sample_fmts=s16:sample_rates=44100:channel_layouts=stereo",
    ]
    if abs(pitch - 1.0) > 0.001:
        # asetrate changes pitch and duration; atempo restores duration.
        filters.insert(0, f"asetrate=44100*{pitch:.5f}")
        filters.insert(1, "aresample=44100")
        tempo = 1.0 / pitch
        # atempo accepts 0.5-2.0
        while tempo < 0.5:
            filters.insert(2, "atempo=0.5")
            tempo /= 0.5
        while tempo > 2.0:
            filters.insert(2, "atempo=2.0")
            tempo /= 2.0
        filters.insert(2, f"atempo={tempo:.5f}")
    cmd = [
        "ffmpeg", "-y", "-hide_banner", "-loglevel", "error",
        "-i", str(src),
        "-af", ",".join(filters),
        "-c:a", "flac", "-compression_level", "8",
        str(dst),
    ]
    subprocess.check_call(cmd)


def write_layers(name: str, files: list[Path], seconds: float, pitch: float = 1.0) -> None:
    # 3 velocity layers, up to 2 round-robins each.
    n = len(files)
    groups = [
        pick(files, [max(0, n // 6), max(0, n // 6 + 1)]),
        pick(files, [n // 2, min(n - 1, n // 2 + 1)]),
        pick(files, [max(0, n - 2), n - 1]),
    ]
    for vi, group in enumerate(groups, start=1):
        for ri, src in enumerate(group, start=1):
            render(src, DST / f"{name}_v{vi}_rr{ri}.flac", seconds, pitch)


def main() -> None:
    DST.mkdir(parents=True, exist_ok=True)
    mapping = {
        "kick": (SRC / "KdrumL", 0.85),
        "snare": (SRC / "Snare1", 0.70),
        "rim": (SRC / "Snare2", 0.45),
        "ghost": (SRC / "SnareRest1", 0.40),
        "hatc": (SRC / "HihatClosed", 0.45),
        "hato": (SRC / "HihatOpen", 0.90),
        "tom1": (SRC / "Tom1", 1.05),
        "tom2": (SRC / "Tom2", 1.10),
        "tom3": (SRC / "Tom3", 1.15),
        "floor1": (SRC / "Tom4", 1.25),
        "crashl": (SRC / "CrashL", 2.10),
        "crashr": (SRC / "CrashR", 2.10),
        "china": (SRC / "China", 1.80),
        "ride": (SRC / "RideL", 1.60),
        "bell": (SRC / "RideRBell", 1.40),
    }
    for name, (folder, seconds) in mapping.items():
        write_layers(name, numbered(folder), seconds)

    # Extra kit voices derived from the same acoustic kit.
    write_layers("tom0", numbered(SRC / "Tom1"), 0.95, pitch=1.122)   # ~2 semitones up
    write_layers("floor2", numbered(SRC / "Tom4"), 1.35, pitch=0.841)  # ~3 semitones down
    write_layers("splash", numbered(SRC / "CrashR"), 0.85, pitch=1.260)
    write_layers("stack", numbered(SRC / "CrashL"), 1.10, pitch=1.059)
    write_layers("pedal", numbered(SRC / "HihatClosed")[:8], 0.28)
    write_layers("octoban", numbered(SRC / "Tom1"), 0.70, pitch=1.498)
    write_layers("gong", numbered(SRC / "Tom4"), 1.80, pitch=0.630)

    total = sum(p.stat().st_size for p in DST.glob("*.flac"))
    print(f"wrote {len(list(DST.glob('*.flac')))} files, {total / (1024 * 1024):.2f} MB")


if __name__ == "__main__":
    main()
