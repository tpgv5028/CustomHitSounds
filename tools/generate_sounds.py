#!/usr/bin/env python3
"""Synthesises the eight built-in hit sounds from scratch (no samples) and encodes them as OGG Vorbis.
Needs numpy and ffmpeg (with libvorbis). Usage: python3 tools/generate_sounds.py [output_dir]"""
import subprocess, sys
from pathlib import Path
import numpy as np

SR = 44100
rng = np.random.default_rng(1453)

def t(d): return np.arange(int(SR * d)) / SR
def decay(x, tau): return np.exp(-x / tau)
def sweep(x, f0, f1, tau):
    """Sine whose frequency glides exponentially from f0 to f1."""
    f = f1 + (f0 - f1) * np.exp(-x / tau)
    return np.sin(2 * np.pi * np.cumsum(f) / SR)
def band(x, lo, hi):
    s = np.fft.rfft(x); f = np.fft.rfftfreq(len(x), 1 / SR)
    s[(f < lo) | (f > hi)] = 0
    return np.fft.irfft(s, len(x))
def noise(x, lo, hi): return band(rng.standard_normal(len(x)), lo, hi)
def norm(y): return y / np.max(np.abs(y))

def soft_click():
    x = t(0.09)
    return np.sin(2*np.pi*1850*x)*decay(x,.012) + .35*np.sin(2*np.pi*3700*x)*decay(x,.006) + .25*norm(noise(x,3000,9000))*decay(x,.002)

def digital_laser():
    x = t(0.18)
    y = sweep(x, 3600, 380, .040)
    return (.7*y + .3*np.sign(y)*.6) * decay(x,.050)

def metallic_impact():
    x = t(0.32)
    partials = [(523,1.0,.09),(1327,.8,.075),(2231,.7,.06),(3517,.5,.045),(5119,.35,.03)]
    y = sum(a*np.sin(2*np.pi*f*x)*decay(x,d) for f,a,d in partials)
    return norm(y) + .6*norm(noise(x,2000,12000))*decay(x,.005)

def electronic_pop():
    x = t(0.10)
    return sweep(x, 180, 900, .018)*decay(x,.022) + .2*norm(noise(x,1000,5000))*decay(x,.0015)

def retro_arcade():
    x = t(0.14)
    f = np.where(x < .035, 784.0, np.where(x < .07, 1047.0, 1568.0))
    sq = np.sign(np.sin(2*np.pi*np.cumsum(f)/SR))
    sq = np.round(sq*7)/7
    return band(sq*decay(x,.060), 80, 9000)

def energy_burst():
    x = t(0.28)
    body = sweep(x, 220, 1400, .060)*decay(x,.080)
    fm = np.sin(2*np.pi*660*x + 5*np.sin(2*np.pi*91*x))*decay(x,.055)
    air = norm(noise(x,1500,10000))*decay(x,.045)
    return .6*body + .45*fm + .4*air

def robotic_click():
    x = t(0.08)
    ring = np.sin(2*np.pi*1200*x)*np.sin(2*np.pi*310*x)
    gate = np.where((x % .016) < .009, 1.0, .15)
    return ring*gate*decay(x,.025) + .4*np.sign(np.sin(2*np.pi*2400*x))*decay(x,.004)

def deep_impact():
    x = t(0.34)
    sub = sweep(x, 190, 52, .045)*decay(x,.095)
    knock = norm(noise(x,200,1800))*decay(x,.016)
    snap = norm(noise(x,2500,8000))*decay(x,.003)
    return np.tanh(1.8*(sub + .45*knock + .25*snap))

SOUNDS = [("01_soft_click", soft_click), ("02_digital_laser", digital_laser), ("03_metallic_impact", metallic_impact),
          ("04_electronic_pop", electronic_pop), ("05_arcade_hit", retro_arcade), ("06_energy_burst", energy_burst),
          ("07_robo_click", robotic_click), ("08_deep_impact", deep_impact)]

def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent / "sounds")
    out.mkdir(parents=True, exist_ok=True)
    for name, make in SOUNDS:
        y = make()
        # 0.5 ms fade-in keeps the attack immediate without a DC click; 8 ms fade-out avoids a tail click.
        a, r = int(SR*.0005), int(SR*.008)
        y[:a] *= np.linspace(0, 1, a); y[-r:] *= np.linspace(1, 0, r)
        y = norm(y) * 0.84
        subprocess.run(["ffmpeg","-loglevel","error","-y","-f","f32le","-ar",str(SR),"-ac","1","-i","pipe:0",
                        "-c:a","libvorbis","-q:a","6","-map_metadata","-1","-fflags","+bitexact","-flags:a","+bitexact",
                        str(out / f"{name}.ogg")], input=y.astype("<f4").tobytes(), check=True)
        print("wrote", name)

if __name__ == "__main__":
    main()
