#!/usr/bin/env python3
"""Convert the GML sounds to romfs/audio/*.nta (DSP-ADPCM, 22050 Hz).

Needs ffmpeg and a host C compiler (gcc) on PATH. SFX are mono; mus*/amb* stay stereo.
"""
import os
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GML = ROOT / "ref"
V100 = ROOT / "ref" / "sounds"
OUT = ROOT / "romfs" / "audio"
RATE = 22050


def source_file(name):
    for base in (GML / "sounds", V100):
        for ext in (".wav", ".ogg"):
            path = base / name / (name + ext)
            if path.exists():
                return path
    return None


def convert(job):
    name, source, encoder, tmp = job
    target = OUT / (name + ".nta")
    if target.exists() and target.stat().st_mtime >= source.stat().st_mtime:
        return None
    channels = 2 if name.startswith(("mus", "amb")) else 1
    raw = Path(tmp) / (name + ".raw")
    steps = (
        ["ffmpeg", "-y", "-loglevel", "error", "-i", str(source), "-ac", str(channels),
         "-ar", str(RATE), "-f", "s16le", str(raw)],
        [str(encoder), str(raw), str(target), str(channels), str(RATE)],
    )
    for step in steps:
        if subprocess.run(step).returncode != 0:
            if target.exists():
                target.unlink()
            return name
    raw.unlink()
    return None


def main():
    gcc = os.environ.get("HOST_CC") or shutil.which("gcc")
    if not gcc or not shutil.which("ffmpeg"):
        sys.exit("Falta gcc o ffmpeg en PATH (need gcc and ffmpeg on PATH).")
    OUT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="nt3ds-audio-") as tmp:
        encoder = Path(tmp) / ("dsp_adpcm_enc.exe" if os.name == "nt" else "dsp_adpcm_enc")
        subprocess.run([gcc, "-O2", "-std=c99", str(ROOT / "tools" / "dsp_adpcm_enc.c"),
                        "-o", str(encoder)], check=True)
        jobs, missing = [], []
        for folder in sorted((GML / "sounds").iterdir()):
            if not folder.is_dir():
                continue
            source = source_file(folder.name)
            if source:
                jobs.append((folder.name, source, encoder, tmp))
            else:
                missing.append(folder.name)
        print("Convirtiendo %d sonidos..." % len(jobs))
        with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as pool:
            failed = [name for name in pool.map(convert, jobs) if name]
    total = sum(f.stat().st_size for f in OUT.glob("*.nta"))
    print("romfs/audio: %d archivos, %.1f MB" % (len(list(OUT.glob("*.nta"))), total / 1048576))
    print("sin archivo fuente: %d %s" % (len(missing), " ".join(missing[:20])))
    if failed:
        sys.exit("FALLARON: " + " ".join(failed))


if __name__ == "__main__":
    main()
