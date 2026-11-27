#!/usr/bin/env python3
"""Fetch openly licensed dry vocal recordings for Perde's listening/metric tests.

1. Tries YouTube uploads tagged Creative Commons (needs yt-dlp; YouTube often blocks
   data-centre IPs, in which case this step is reported and skipped).
2. Falls back to VocalSet (Wilkins et al., ISMIR 2018; Zenodo record 1442513, CC BY 4.0):
   only the listed files are read out of the remote zip with HTTP range requests.

Files land in perde/testdata/ (git-ignored) with their source and licence in SOURCES.md.
They are for local testing only and are never redistributed with the plugin.
Usage: fetch_test_vocals.py [--no-youtube]
"""
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, "..", "testdata"))
VOCALSET = "https://zenodo.org/api/records/1442513/files/VocalSet11.zip/content"
PICKS = [  # (zip member, local name, description)
    ("FULL/male2/excerpts/straight/m2_caro_straight.wav", "vs_m2_caro_straight.wav", "low male, straight tone"),
    ("FULL/male4/excerpts/vibrato/m4_dona_vibrato.wav", "vs_m4_dona_vibrato.wav", "male, vibrato"),
    ("FULL/male9/excerpts/straight/m9_row_straight.wav", "vs_m9_row_straight.wav", "male, straight, fast song"),
    ("FULL/female2/excerpts/vibrato/f2_dona_vibrato.wav", "vs_f2_dona_vibrato.wav", "female, vibrato"),
    ("FULL/female5/excerpts/straight/f5_caro_straight.wav", "vs_f5_caro_straight.wav", "female, straight tone"),
    ("FULL/female8/excerpts/vibrato/f8_row_vibrato.wav", "vs_f8_row_vibrato.wav", "female, vibrato, fast song"),
]


def try_youtube(sources):
    try:
        import yt_dlp  # noqa: F401
    except ImportError:
        sources.append("- YouTube: skipped (yt-dlp not installed)")
        return 0
    url = "https://www.youtube.com/results?search_query=acapella+vocals+only+dry&sp=EgIwAQ%253D%253D"
    try:
        ids = subprocess.run([sys.executable, "-m", "yt_dlp", "--flat-playlist", "--playlist-end", "10",
                              "--print", "%(id)s", url], capture_output=True, text=True, timeout=120).stdout.split()
    except Exception as exc:  # network or tool failure
        sources.append(f"- YouTube: search failed ({exc})")
        return 0
    got = 0
    for vid in ids:
        r = subprocess.run([sys.executable, "-m", "yt_dlp", "--skip-download", "-J", f"https://www.youtube.com/watch?v={vid}"],
                           capture_output=True, text=True, timeout=120)
        if r.returncode != 0:
            reason = (r.stderr.strip().splitlines() or ["unknown error"])[-1]
            sources.append(f"- YouTube: download blocked for this machine ({reason[:120]}...)")
            return got
        info = json.loads(r.stdout)
        if "creative commons" not in str(info.get("license", "")).lower():
            continue
        name = f"yt_{vid}.wav"
        subprocess.run([sys.executable, "-m", "yt_dlp", "-x", "--audio-format", "wav", "-o", os.path.join(OUT, f"yt_{vid}.%(ext)s"),
                        f"https://www.youtube.com/watch?v={vid}"], check=False, timeout=600)
        if os.path.exists(os.path.join(OUT, name)):
            sources.append(f"- {name}: YouTube {vid} \"{info.get('title')}\" by {info.get('uploader')}, licence: {info.get('license')}")
            got += 1
    return got


def fetch_vocalset(sources):
    from remotezip import RemoteZip
    with RemoteZip(VOCALSET) as z:
        names = set(i.filename for i in z.infolist())
        for member, local, desc in PICKS:
            dest = os.path.join(OUT, local)
            if not os.path.exists(dest):
                if member not in names:
                    print("missing in archive:", member)
                    continue
                with z.open(member) as src, open(dest, "wb") as dst:
                    dst.write(src.read())
            sources.append(f"- {local}: VocalSet `{member}` ({desc}). Wilkins, Seetharaman, Wahl, Pardo, "
                           f"\"VocalSet: A Singing Voice Dataset\", ISMIR 2018, Zenodo 10.5281/zenodo.1442513, CC BY 4.0.")


def main():
    os.makedirs(OUT, exist_ok=True)
    sources = ["# Test vocal sources", "", "Local test material only; not redistributed with Perde.", ""]
    if "--no-youtube" not in sys.argv:
        try_youtube(sources)
    fetch_vocalset(sources)
    with open(os.path.join(OUT, "SOURCES.md"), "w", encoding="utf-8") as f:
        f.write("\n".join(sources) + "\n")
    print("\n".join(sources))


if __name__ == "__main__":
    main()
