#!/usr/bin/env python3
"""Independent analysis of a Perde render (pYIN via librosa; no Perde code involved).

  analyze_vocals.py IN.wav OUT.wav --key C --scale major [--png PREFIX]
  analyze_vocals.py --estimate-key IN.wav

Prints one JSON object: octave glitches, % of voiced output frames within +-15 cents of an
allowed note, median deviation, click count (same rule as the C++ tests), RMS difference.
"""
import argparse
import json
import sys

import numpy as np
import soundfile as sf
import librosa

INTERVALS = {
    "chromatic": range(12), "major": [0, 2, 4, 5, 7, 9, 11], "minor": [0, 2, 3, 5, 7, 8, 10],
    "harmonic-minor": [0, 2, 3, 5, 7, 8, 11], "melodic-minor": [0, 2, 3, 5, 7, 9, 11],
    "major-pentatonic": [0, 2, 4, 7, 9], "minor-pentatonic": [0, 3, 5, 7, 10], "blues": [0, 3, 5, 6, 7, 10],
    "dorian": [0, 2, 3, 5, 7, 9, 10], "phrygian": [0, 1, 3, 5, 7, 8, 10], "lydian": [0, 2, 4, 6, 7, 9, 11],
    "mixolydian": [0, 2, 4, 5, 7, 9, 10], "locrian": [0, 1, 3, 5, 6, 8, 10], "hicaz": [0, 1, 4, 5, 7, 8, 10],
}
KEYS = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]


def load(path):
    x, sr = sf.read(path, always_2d=True)
    return x.mean(axis=1).astype(np.float64), sr


def pitch(x, sr):
    f0, vflag, _ = librosa.pyin(x, fmin=50, fmax=1200, sr=sr, frame_length=2048, hop_length=256)
    return f0, vflag


def allowed(key, scale):
    k = KEYS.index(key)
    return sorted({(k + i) % 12 for i in INTERVALS[scale]})


def deviation_cents(f0, pcs):
    midi = 69 + 12 * np.log2(f0 / 440.0)
    best = np.full(midi.shape, np.inf)
    for pc in pcs:
        d = (midi - pc) % 12
        d = np.minimum(d, 12 - d)
        best = np.minimum(best, d)
    return 100 * best


def clicks(y, sr):
    d2 = np.zeros_like(y)
    d2[1:-1] = y[2:] - 2 * y[1:-1] + y[:-2]
    pre = np.concatenate([[0], np.cumsum(d2 * d2)])
    n = len(y)
    half, guard, merge = max(4, int(0.005 * sr)), max(1, int(0.0005 * sr)), max(1, int(0.001 * sr))
    i = np.arange(n)
    a, b = np.clip(i - half, 0, n), np.clip(i + half + 1, 0, n)
    ga, gb = np.clip(i - guard, 0, n), np.clip(i + guard + 1, 0, n)
    e = (pre[b] - pre[a]) - (pre[gb] - pre[ga])
    cnt = np.maximum(1, (b - a) - (gb - ga))
    rms = np.sqrt(np.maximum(e, 0) / cnt)
    hits = np.flatnonzero(np.abs(d2) > np.maximum(12 * rms, 2e-4))
    if len(hits) == 0:
        return 0
    return int(1 + np.sum(np.diff(hits) > merge))


def estimate_key(path):
    x, sr = load(path)
    f0, v = pitch(x, sr)
    f = f0[v & np.isfinite(f0)]
    pcs = np.round(69 + 12 * np.log2(f / 440.0)).astype(int) % 12
    hist = np.bincount(pcs, minlength=12)
    best = max(((sum(hist[(k + i) % 12] for i in INTERVALS[s]), KEYS[k], s) for k in range(12) for s in ("major", "minor")))
    return {"key": best[1], "scale": best[2], "in_scale_fraction": best[0] / max(1, hist.sum())}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("inp", nargs="?")
    ap.add_argument("out", nargs="?")
    ap.add_argument("--key", default="C")
    ap.add_argument("--scale", default="chromatic")
    ap.add_argument("--png")
    ap.add_argument("--estimate-key")
    a = ap.parse_args()
    if a.estimate_key:
        print(json.dumps(estimate_key(a.estimate_key)))
        return
    xi, sr = load(a.inp)
    xo, sr2 = load(a.out)
    n = min(len(xi), len(xo))
    xi, xo = xi[:n], xo[:n]
    fi, vi = pitch(xi, sr)
    fo, vo = pitch(xo, sr)
    both = vi & vo & np.isfinite(fi) & np.isfinite(fo)
    semis = 12 * np.log2(fo[both] / fi[both])
    pcs = allowed(a.key, a.scale)
    dev_o = deviation_cents(fo[vo & np.isfinite(fo)], pcs)
    dev_i = deviation_cents(fi[vi & np.isfinite(fi)], pcs)
    res = {
        "voiced_frames_out": int(np.sum(vo)), "voiced_frames_in": int(np.sum(vi)),
        "octave_glitches": int(np.sum(np.abs(semis) > 6)),
        "in_tune_15c_out": float(np.mean(dev_o <= 15)) if len(dev_o) else 0.0,
        "in_tune_15c_in": float(np.mean(dev_i <= 15)) if len(dev_i) else 0.0,
        "median_dev_cents_out": float(np.median(dev_o)) if len(dev_o) else 0.0,
        "median_dev_cents_in": float(np.median(dev_i)) if len(dev_i) else 0.0,
        "median_abs_correction_cents": float(np.median(np.abs(semis)) * 100) if len(semis) else 0.0,
        "clicks_out": clicks(xo, sr), "clicks_in": clicks(xi, sr),
        "rms_diff_db": float(20 * np.log10(np.sqrt(np.mean(xo ** 2)) / max(1e-12, np.sqrt(np.mean(xi ** 2))))),
    }
    print(json.dumps(res))
    if a.png:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        t = librosa.times_like(fi, sr=sr, hop_length=256)
        fig, ax = plt.subplots(3, 1, figsize=(12, 9), sharex=True)
        mi = 69 + 12 * np.log2(fi / 440.0)
        mo = 69 + 12 * np.log2(fo / 440.0)
        lo, hi = np.nanmin(np.concatenate([mi, mo])) - 1, np.nanmax(np.concatenate([mi, mo])) + 1
        for m in range(int(np.floor(lo)), int(np.ceil(hi)) + 1):
            ax[0].axhline(m, color="#ddd" if m % 12 not in pcs else "#aac", lw=0.6)
        ax[0].plot(t, mi, color="#888", lw=1, label="input")
        ax[0].plot(t, mo, color="#d33", lw=1, label="output")
        ax[0].set_ylim(lo, hi); ax[0].set_ylabel("MIDI note"); ax[0].legend(loc="upper right")
        for k, (x, title) in enumerate(((xi, "input"), (xo, "output"))):
            S = librosa.amplitude_to_db(np.abs(librosa.stft(x, n_fft=2048, hop_length=256)), ref=np.max)
            librosa.display.specshow(S, sr=sr, hop_length=256, x_axis="time", y_axis="linear", ax=ax[k + 1], vmin=-80, vmax=0)
            ax[k + 1].set_ylim(0, 6000); ax[k + 1].set_title(title)
        fig.tight_layout()
        fig.savefig(a.png + ".png", dpi=90)


if __name__ == "__main__":
    import librosa.display  # noqa: F401
    main()
