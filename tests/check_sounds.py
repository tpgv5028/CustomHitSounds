#!/usr/bin/env python3
"""Decodes every built-in sound and checks format, length, level and onset delay."""
import subprocess, sys
from pathlib import Path
import numpy as np
files = sorted((Path(__file__).resolve().parent.parent / "sounds").glob("*.ogg"))
ok = len(files) == 8
decoded = []
for f in files:
    info = subprocess.run(["ffprobe","-v","error","-show_entries","stream=codec_name,sample_rate,channels","-of","csv=p=0",str(f)],capture_output=True,text=True,check=True).stdout.strip()
    y = np.frombuffer(subprocess.run(["ffmpeg","-v","error","-i",str(f),"-f","f32le","pipe:1"],capture_output=True,check=True).stdout,"<f4")
    peak = np.abs(y).max(); onset = 1000*np.argmax(np.abs(y) > .1*peak)/44100; dur = len(y)/44100
    good = info == "vorbis,44100,1" and dur < .4 and .5 < peak <= 1.0 and onset < 5
    ok &= good
    decoded.append(y)
    print(f"{'PASS' if good else 'FAIL'} {f.name:26s} {info}  {dur*1000:4.0f} ms  peak {20*np.log10(peak):5.1f} dBFS  onset {onset:.2f} ms  {f.stat().st_size} B")
distinct = all(len(a) != len(b) or np.abs(a-b).max() > .1 for i,a in enumerate(decoded) for b in decoded[i+1:])
print("PASS all eight differ" if distinct else "FAIL duplicate sounds")
sys.exit(0 if ok and distinct else 1)
