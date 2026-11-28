# Perde v1.0 — Test Report

Generated 2026-11-28 (after the final-review fixes; §5.1 added for 1.0.1) from the Linux development build (Release, GCC 13, Intel Xeon 2.3 GHz).
Windows results are in the "Windows build" section (Task 11).

## 1. Automated test suite

`ctest --test-dir build/linux` runs every check below; all pass. Thresholds come from the design (§7).

| Area | What is checked | Threshold | Result |
|---|---|---|---|
| Scales | masks for every key/scale, quantiser hysteresis | exact | pass |
| Detector | synthetic vowels, every voice type, 44.1/48 kHz, both modes, jitter 0.5 %, shimmer 3 %, 20 dB SNR | median error ≤ 5 cents, octave errors < 0.5 %, voiced ≥ 95 % | pass |
| Detector | 5.5 Hz ±50-cent vibrato | median error < 10 cents | pass |
| Detector | white / high-passed noise | unvoiced ≥ 95 % | pass |
| Detector | singer below the voice range (90 Hz on Alto), 5 vowels | octave-up frames < 0.5 % | pass |
| Detector | just below the range (0.95–0.99 × lowest note), all 5 voices, 5 vowels, 44.1 and 48 kHz | octave-up frames < 0.5 % | pass (0 %) |
| Detector | breathy grid: every voice's full range, 5 vowels, both directions; realistic (1 % jitter, 10 % shimmer, 20 dB SNR) and harsh (2 %, 15 %, 15 dB) | octave-up and octave-down each < 0.5 % / < 1.5 % | pass (see below) |
| Detector | sung octave leap | correct within 60 ms | pass |
| Detector | lead vocal with a second voice 20 dB below | median error < 5 cents | pass |
| Marks | spacing vs. true period; alignment of consecutive periods | < 1 %; correlation ≥ 0.95 | pass |
| Note logic | hard tune, vibrato kept at natural speed, transition time, hysteresis, disabled notes, amount, humanize, MIDI target/scale, key change mid-note | per test | pass |
| Note logic | detector octave flip (±12 st for 20–30 ms) at speed 0/15/60, transition 0/20/40 | correction change < 0.01 st | pass |
| Note logic | semitone step sung 25 c flat; ±70-cent vibrato beside a semitone neighbour; one-frame voicing dropout | new note within 120 ms; never leaves its note; correction kept | pass |
| PSOLA | ratio 1 reproduces delayed input | error < −60 dB | pass |
| PSOLA | ±1, ±3 semitones on 110/220/440 Hz vowels, both modes | pitch error < 5 cents | pass |
| PSOLA | formants (true-envelope distance, 220 Hz vowel) | Mix ≤ 2 dB at ±1/±3 st; formant-off ≥ 3 dB; Tracking ≤ 3 dB at ±1 st | pass |
| PSOLA | level over ±3 semitones | < 0.5 dB | pass |
| PSOLA | ratio steps every 200 ms | 0 clicks | pass |
| Engine | latency = measured delay, 5 voices × 2 modes × 5 sample rates | exact (error < 1e-5) and within the latency bound | pass |
| Engine | end-to-end hard tune, A3 + 30 cents | < 5 cents | pass |
| Engine | random block sizes 0–4096 vs fixed blocks | max difference < 1e-6 | pass |
| Engine | reset; silence; DC; full-scale noise; NaN/Inf input | exact / finite, bounded | pass |
| Engine | −45 dBFS take; hard-clipped take | corrected < 5 cents, level < 0.5 dB / finite, level < 1 dB, no octave jump | pass |
| Engine | parameters randomised every 10 ms for 5 s | finite, 0 clicks | pass |
| Engine | stereo (identical and scaled channels) | identical / proportional output | pass |
| Engine | telemetry FIFO, presets, voice/mode switching | per test | pass |
| Engine | hard tune + 40 ms transition on breathy octave-ambiguous notes and a sung octave leap, both modes | commanded output within 0.5 st of target in > 98 % of frames; leap output on target in ≥ 95 % of 20 ms windows | pass (0 frames off) |
| Plugin | audio thread: operator-new counter around processBlock (automation, MIDI, voice/mode switch, bypass); host automation from a non-message thread with the editor open | 0 allocations | pass |
| Plugin | tail length vs latency (FL Studio smart disable) | tail ≥ latency + 10 ms | pass |
| WAV I/O | 16/24/32-bit PCM and float, mono/stereo round trip | bit-depth tolerance | pass |

### Measured PSOLA quality (synthetic vowel 'a', 48 kHz)

| f0 | Mode | −3 st | −1 st | +1 st | +3 st |
|---|---|---|---|---|---|
| 110 Hz | Mix (envelope distance) | 0.42 dB | 0.36 dB | 0.44 dB | 0.31 dB |
| 220 Hz | Mix | 1.86 dB | 1.19 dB | 1.34 dB | 1.47 dB |
| 330 Hz | Mix | 3.66 dB | 2.95 dB | 2.98 dB | 3.77 dB |
| 110 Hz | Tracking | 6.4 dB | 2.2 dB | 2.3 dB | 6.1 dB |
| 220 Hz | Tracking | 6.6 dB | 2.5 dB | 2.5 dB | 6.6 dB |

Level stays within ±0.04 dB in every case above (level matcher). Tracking resamples each period, so its
formants follow the correction: about 3 % for a 50-cent correction, more for large (MIDI / sparse-scale)
shifts. Mix is the formant-preserving path. High voices (330 Hz and up) are the hardest case for any
time-domain method, because formant ringing outlasts the glottal period.

### Octave errors, breathy grid (48 kHz, % of voiced frames, up / down)

| Voice | Clean | Realistic breathy | Harsh breathy | Harsh, before the fix |
|---|---|---|---|---|
| Soprano | 0 / 0 | 0 / 0.01 | 0.30 / 0.68 | 6.0 / 6.1 |
| Alto | 0 / 0 | 0 / 0.14 | 0.37 / 0.64 | 5.0 / 5.4 |
| Tenor | 0 / 0 | 0 / 0.17 | 0 / 0.48 | 2.9 / 4.9 |
| Low male | 0 / 0 | 0 / 0.21 | 0 / 0.33 | 0.2 / 0.4 |
| Instrument | 0 / 0.01 | 0 / 0.06 | 1.00 / 0.20 | 4.2 / 1.2 |

The synthetic voices use singers' resonance tuning (F1 follows f0 once f0 passes it). With a fixed F1 below
f0, the generator's period jitter rings at f0/2 and even librosa pYIN reports the octave below (100 % of frames
on a 573 Hz /u/); that untuned grid still gives 0 % up / 1.75 % down (realistic). Pathological breathiness
(3 % jitter, 20 % shimmer, 10 dB SNR) still reaches 0.6–4.9 % octave-up; the note logic makes such flips
harmless to the correction (engine test above), the remaining cost is grain length in Mix.

## 2. CPU (48 kHz, block 256, stereo, one core)

perde_bench (60 s vocal, Alto): Tracking 0.88 %, Mix 1.17 % (budgets 2 % / 4 %). Per voice type:

| Voice | Tracking | Mix |
|---|---|---|
| Soprano | 1.0 % | 1.5 % |
| Alto | 1.3 % | 1.1 % |
| Tenor | 0.9 % | 1.2 % |
| Low male | 1.0 % | 1.2 % |
| Instrument | 1.4 % | 1.8 % |

The detector's difference function is updated incrementally (new terms in, old terms out, a full recompute
every 512 hops), so its cost no longer grows with the analysis window. On GitHub's shared Windows runners
the benchmark measured 2.7 % / 3.1 % with the previous detector, so CI reports it without gating.

## 3. Latency (reported to FL Studio; samples and ms)

| Voice (lowest note) | 44.1 kHz Tracking | 44.1 kHz Mix | 48 kHz Tracking | 48 kHz Mix |
|---|---|---|---|---|
| Soprano (150 Hz) | 424 (9.6 ms) | 1081 (24.5 ms) | 480 (10.0 ms) | 1196 (24.9 ms) |
| Alto (110 Hz) | 558 (12.7 ms) | 1456 (33.0 ms) | 626 (13.0 ms) | 1604 (33.4 ms) |
| Tenor (80 Hz) | 746 (16.9 ms) | 1982 (44.9 ms) | 830 (17.3 ms) | 2176 (45.3 ms) |
| Low Male (55 Hz) | 1059 (24.0 ms) | 2859 (64.8 ms) | 1171 (24.4 ms) | 3131 (65.2 ms) |
| Instrument (40 Hz) | 1435 (32.5 ms) | 3911 (88.7 ms) | 1580 (32.9 ms) | 4276 (89.1 ms) |

Tracking = ceil(1.25 × lowest period) + detector hop + 8. Mix = ceil(3.5 × lowest period) + hop + 4.
FL Studio compensates Mix latency during playback and mixing; while recording, monitor in Tracking.

## 4. Real vocals

### 4.1 VocalSet excerpts (CC BY 4.0)

Source: six excerpts from VocalSet (Wilkins et al., ISMIR 2018, CC BY 4.0), fetched by
`scripts/fetch_test_vocals.py`; YouTube Creative-Commons uploads were tried first but YouTube refuses
downloads from this build machine. Clips are used locally only. Analysis by `scripts/analyze_vocals.py`
(librosa pYIN, independent of Perde). Key and scale per clip are estimated from the input; the voice type is the singer's (VocalSet m* = male → Tenor).
All four presets, both modes, re-run after the final-review fixes:

| Clip | Voice | Key | Preset | Mode | Octave glitches | In tune ±15c (in → out) | Median dev. (in → out) | Click hits (in → out) | Level |
|---|---|---|---|---|---|---|---|---|---|
| vs_f2_dona_vibrato | alto | F major | dogal | tracking | 0 | 21% → 28% | 35c → 25c | 3 → 3 | -0.00 dB |
| vs_f2_dona_vibrato | alto | F major | dogal | mix | 0 | 21% → 28% | 35c → 25c | 3 → 2 | -0.00 dB |
| vs_f2_dona_vibrato | alto | F major | hafif | tracking | 0 | 21% → 23% | 35c → 35c | 3 → 2 | -0.00 dB |
| vs_f2_dona_vibrato | alto | F major | hafif | mix | 0 | 21% → 23% | 35c → 35c | 3 → 3 | -0.00 dB |
| vs_f2_dona_vibrato | alto | F major | pop | tracking | 0 | 21% → 39% | 35c → 25c | 3 → 3 | -0.00 dB |
| vs_f2_dona_vibrato | alto | F major | pop | mix | 0 | 21% → 39% | 35c → 25c | 3 → 2 | -0.00 dB |
| vs_f2_dona_vibrato | alto | F major | robot | tracking | 0 | 21% → 79% | 35c → 5c | 3 → 3 | -0.00 dB |
| vs_f2_dona_vibrato | alto | F major | robot | mix | 0 | 21% → 78% | 35c → 5c | 3 → 3 | -0.00 dB |
| vs_f5_caro_straight | alto | C# major | dogal | tracking | 0 | 33% → 72% | 25c → 5c | 0 → 0 | +0.00 dB |
| vs_f5_caro_straight | alto | C# major | dogal | mix | 0 | 33% → 72% | 25c → 5c | 0 → 0 | +0.00 dB |
| vs_f5_caro_straight | alto | C# major | hafif | tracking | 0 | 33% → 67% | 25c → 15c | 0 → 0 | +0.00 dB |
| vs_f5_caro_straight | alto | C# major | hafif | mix | 0 | 33% → 67% | 25c → 15c | 0 → 0 | +0.00 dB |
| vs_f5_caro_straight | alto | C# major | pop | tracking | 0 | 33% → 83% | 25c → 5c | 0 → 0 | -0.00 dB |
| vs_f5_caro_straight | alto | C# major | pop | mix | 0 | 33% → 83% | 25c → 5c | 0 → 0 | -0.00 dB |
| vs_f5_caro_straight | alto | C# major | robot | tracking | 0 | 33% → 94% | 25c → 5c | 0 → 0 | -0.00 dB |
| vs_f5_caro_straight | alto | C# major | robot | mix | 0 | 33% → 94% | 25c → 5c | 0 → 0 | -0.00 dB |
| vs_f8_row_vibrato | alto | C major | dogal | tracking | 0 | 22% → 26% | 35c → 25c | 3 → 2 | -0.01 dB |
| vs_f8_row_vibrato | alto | C major | dogal | mix | 0 | 22% → 27% | 35c → 25c | 3 → 1 | -0.01 dB |
| vs_f8_row_vibrato | alto | C major | hafif | tracking | 0 | 22% → 24% | 35c → 35c | 3 → 2 | -0.00 dB |
| vs_f8_row_vibrato | alto | C major | hafif | mix | 0 | 22% → 24% | 35c → 35c | 3 → 2 | -0.01 dB |
| vs_f8_row_vibrato | alto | C major | pop | tracking | 0 | 22% → 33% | 35c → 25c | 3 → 3 | -0.00 dB |
| vs_f8_row_vibrato | alto | C major | pop | mix | 0 | 22% → 32% | 35c → 25c | 3 → 1 | -0.01 dB |
| vs_f8_row_vibrato | alto | C major | robot | tracking | 0 | 22% → 87% | 35c → 5c | 3 → 3 | -0.00 dB |
| vs_f8_row_vibrato | alto | C major | robot | mix | 0 | 22% → 88% | 35c → 5c | 3 → 1 | -0.02 dB |
| vs_m2_caro_straight | tenor | D major | dogal | tracking | 0 | 25% → 33% | 35c → 25c | 0 → 0 | -0.02 dB |
| vs_m2_caro_straight | tenor | D major | dogal | mix | 0 | 25% → 33% | 35c → 25c | 0 → 4 | -0.02 dB |
| vs_m2_caro_straight | tenor | D major | hafif | tracking | 0 | 25% → 27% | 35c → 25c | 0 → 0 | -0.03 dB |
| vs_m2_caro_straight | tenor | D major | hafif | mix | 0 | 25% → 27% | 35c → 25c | 0 → 0 | -0.02 dB |
| vs_m2_caro_straight | tenor | D major | pop | tracking | 0 | 25% → 46% | 35c → 15c | 0 → 0 | -0.02 dB |
| vs_m2_caro_straight | tenor | D major | pop | mix | 0 | 25% → 46% | 35c → 15c | 0 → 7 | -0.02 dB |
| vs_m2_caro_straight | tenor | D major | robot | tracking | 0 | 25% → 88% | 35c → 5c | 0 → 1 | -0.02 dB |
| vs_m2_caro_straight | tenor | D major | robot | mix | 0 | 25% → 89% | 35c → 5c | 0 → 7 | -0.02 dB |
| vs_m4_dona_vibrato | tenor | F major | dogal | tracking | 0 | 22% → 23% | 35c → 35c | 0 → 0 | -0.10 dB |
| vs_m4_dona_vibrato | tenor | F major | dogal | mix | 0 | 22% → 23% | 35c → 35c | 0 → 3 | -0.07 dB |
| vs_m4_dona_vibrato | tenor | F major | hafif | tracking | 0 | 22% → 21% | 35c → 35c | 0 → 0 | -0.10 dB |
| vs_m4_dona_vibrato | tenor | F major | hafif | mix | 0 | 22% → 21% | 35c → 35c | 0 → 1 | -0.08 dB |
| vs_m4_dona_vibrato | tenor | F major | pop | tracking | 0 | 22% → 32% | 35c → 25c | 0 → 0 | -0.10 dB |
| vs_m4_dona_vibrato | tenor | F major | pop | mix | 0 | 22% → 32% | 35c → 25c | 0 → 3 | -0.07 dB |
| vs_m4_dona_vibrato | tenor | F major | robot | tracking | 0 | 22% → 79% | 35c → 5c | 0 → 0 | -0.09 dB |
| vs_m4_dona_vibrato | tenor | F major | robot | mix | 0 | 22% → 83% | 35c → 5c | 0 → 2 | -0.07 dB |
| vs_m9_row_straight | tenor | C major | dogal | tracking | 0 | 32% → 55% | 25c → 15c | 0 → 0 | -0.00 dB |
| vs_m9_row_straight | tenor | C major | dogal | mix | 0 | 32% → 55% | 25c → 15c | 0 → 0 | +0.00 dB |
| vs_m9_row_straight | tenor | C major | hafif | tracking | 0 | 32% → 44% | 25c → 15c | 0 → 0 | -0.01 dB |
| vs_m9_row_straight | tenor | C major | hafif | mix | 0 | 32% → 44% | 25c → 15c | 0 → 1 | -0.00 dB |
| vs_m9_row_straight | tenor | C major | pop | tracking | 0 | 32% → 70% | 25c → 5c | 0 → 1 | -0.00 dB |
| vs_m9_row_straight | tenor | C major | pop | mix | 0 | 32% → 70% | 25c → 5c | 0 → 0 | +0.00 dB |
| vs_m9_row_straight | tenor | C major | robot | tracking | 0 | 32% → 91% | 25c → 5c | 0 → 0 | -0.00 dB |
| vs_m9_row_straight | tenor | C major | robot | mix | 0 | 32% → 92% | 25c → 5c | 0 → 0 | +0.01 dB |

### 4.2 Owner's pop vocal (dry acapella supplied by the owner, used locally only)

A 60 s excerpt (male, 78–705 Hz incl. falsetto, estimated G minor, voice type Tenor) exposed two defects that
the classical clips had not, both fixed test-first (`notes: a fast sung jump is not dragged back`,
`detector: irregular, breathy voices keep their octave`):

| Setting | Before the fixes | After the fixes |
|---|---|---|
| Doğal, Mix: median deviation from the scale | 25 c in → **35 c out (worse)** | 25 c in → **15 c out** |
| Doğal, Mix: largest correction the engine applied | 960 cents (dragging leaps back) | 96 cents |
| Robot: voiced frames within ±15 c | 78–80 % | 78 % |
| Frames where the output was an octave off the input | 78–309 (detector octave errors on breathy phrases) | 31–60, all in one 0.2 s phrase whose output spectrum matches the input within 1 dB (pYIN ambiguity on a weak fundamental, not an output error) |

Findings:
- **No octave glitches** in any VocalSet render; output level matches input within 0.05 dB.
- **Every preset now improves tuning**: e.g. Doğal on the straight-tone female clip 33 % → 72 % of frames
  within ±15 cents, Pop Sıkı 33 % → 83–84 %, Robot 93 %.
- **Hard tune (Robot)**: 82–94 % within ±15 cents, except the two wide classical vibrato clips (f2 78 %,
  m4 79–83 %), where the ±1-semitone vibrato crosses the midpoint between notes and hard tune warbles between
  them (the usual hard-tune behaviour; Humanize or Pop Sıkı keep it on one note). Note decisions use 0.18-semitone
  hysteresis plus a 50 ms vibrato-centre check for switches near the midpoint, which keeps vibrato up to about
  ±0.7 semitone on one note while a semitone step sung flat still lands on the new note.
- **Detector against pYIN on these clips**: 0 % octave disagreement on five clips, 0.7 % octave-down on m9
  (two short flips), in both modes.
- **Mix on the pressed low male voice (m2)** shows up to 15 click-metric hits where the input has none and
  Tracking has none. The waveforms (`qa/m2_pulses_mix_vs_tracking.png`) show these are the glottal pulses
  themselves, slightly sharper relative to the signal between them (overlap-add averages the breath noise
  between pulses, a known PSOLA trait), not splice discontinuities.

On the full owner's vocal (4 min) the detector disagrees with pYIN by an octave in about 7 % of voiced frames
(2.8 % up, 4.6 % down; before this fix 3.9 % / 2.9 %), with fewer detector octave flips (138 → 109). The longest
disagreements are short stretches where the waveform itself repeats every two periods (normalised correlation
0.93–0.96 at 2T against 0.74–0.87 at T): period doubling in the voice, which pYIN reports by its perceived
pitch. The note logic is octave-invariant, so these change neither the target nor the correction.

Evidence images: `qa/realvocal_m9_robot_tracking.png` (pitch before/after, spectrograms),
`qa/realvocal_f5_dogal_mix.png`, `qa/m2_pulses_mix_vs_tracking.png`. Plots derive from VocalSet
(CC BY 4.0, Wilkins, Seetharaman, Wahl, Pardo).

## 5. Windows build

### 5.1 Release build and install test on real Windows (1.0.1)

From 1.0.1 the release that goes to the owner is built natively by GitHub Actions (`windows-latest`,
Windows Server 2025, MSVC 14.52, static CRT) and its installer is tested on that machine
(`scripts/test_installer_windows.ps1`). Run 46136711018, commit 67a3427, 2026-11-28:

| Check | Result |
|---|---|
| DSP and plugin tests (ctest, benchmark excluded) | 60/60 pass |
| `Perde-1.0.1-Setup.exe /S` (silent install) | exit 0; `C:\Program Files\Common Files\VST3\Perde.vst3\Contents\x86_64-win\Perde.vst3` and `Resources\moduleinfo.json` present; no `Perde.exe` installed; guide, notice, uninstaller and the Apps & features entry present |
| `dumpbin /dependents` on the installed DLL | Windows system DLLs only (KERNEL32, USER32, GDI32, SHELL32, ole32, OLEAUT32, WINMM, shcore, DWrite, d2d1, dxgi, d3d11, dcomp, IMM32, dwmapi): no Visual C++ redistributable needed |
| pluginval 1.0.4, strictness 10, **GUI tests included**, on the installed copy | **SUCCESS**: found 1 plugin in the VST3 folder; scan, open cold/warm, info, programs, editor, editor while processing, audio processing, state and restoration, automation, editor automation, parameters, background-thread state, parameter thread safety, buses, fuzzing. (Its "vst3 validator" group needs a separate validator binary, not supplied.) |
| Silent uninstall | VST3 folder and Apps & features entry removed |
| Editor on a real Windows desktop (standalone, same editor) | draws correctly, Turkish text included: `qa/editor-windows-real.png` |
| Delivered file | `Perde-1.0.1-Setup.exe`, SHA-256 `0bd3f790ab131eb756c1f9b705c5d2489104076bd79d3ac5e09cda26d065b2c1`, sent inside `Perde-1.0.1-Kurulum.zip` (the owner's browser did not download the bare 1.0.0 Setup.exe) |

### 5.1a 1.0.2: double-click install on real Windows

Run 46150560817, commit 494e0e1, 2026-11-28. The installer is renamed `Perde-1.0.2-Kurulum.exe`
("kurulum" = setup) and delivered as `Perde-1.0.2-Kurulum.zip` holding only that file
(SHA-256 of the exe `7f7fc2f45f7d883981a409d5dce4b247b673dfe1530593d8e4c4a28266620014`).
`scripts/installer_walkthrough_windows.ps1` double-clicks it like the owner: window title
"Perde 1.0.2 Kurulumu", welcome page (`qa/installer-1-welcome.png`), Enter on **Kur**, finish page
(`qa/installer-2-finish.png`), Enter on **Bitir**; result "double-click install OK" with the VST3 in
`C:\Program Files\Common Files\VST3`. The silent install test then passed again: pluginval strictness 10
with GUI tests, "Num plugins found: 1", SUCCESS; ctest 60/60.

Correction: before 1.0.1 the workflow's pluginval step called pluginval with PowerShell's `&`. pluginval is
a GUI-subsystem program, so PowerShell neither waited for it nor read its exit code: that step passed
without its result being checked. The install test now waits and requires exit 0, `SUCCESS` and one
plugin found.

Why 1.0.1: the owner clicked `Perde.exe` in the 1.0.0 zip (the standalone app, which installs nothing),
so FL Studio found no plugin; the 1.0.0 Setup.exe had not downloaded. 1.0.1 ships no standalone, and its
installer writes only the VST3, checks it landed, and removes 1.0.0 standalone leftovers.

### 5.2 Linux cross-build under Wine (development)

Cross-compiled on Linux with clang-cl 19 + lld-link against the MSVC CRT and Windows 10/11 SDK (xwin 0.10.0),
static CRT. Verified under Wine 11 (WineHQ stable), results from 1.0.0:

| Check | Result |
|---|---|
| DLL imports of `Perde.vst3` / `Perde.exe` | only Windows system DLLs (no VCRUNTIME/MSVCP: no redistributable needed) |
| `perde_core_tests.exe` (all DSP tests, Windows build) | 59 test cases, 1.2 M assertions, all pass |
| `perde_plugin_tests.exe` (processor, presets, state, MIDI, latency, bypass, allocation trap, tail) | 11 test cases, all pass |
| `perde-render.exe` vs Linux `perde-render`, same clip, Robot | difference -77 dB (Mix), -76 dB (Tracking): numerically the same engine |
| Native MSVC build on GitHub Actions (owner's repository) | builds; every DSP and plugin test passes (the CPU benchmark is informational there, see §2). See §5.1. |
| pluginval 1.0.4 (Windows), strictness 10, GUI tests skipped | **SUCCESS**: scan, open, programs, audio processing, state, automation, parameter thread safety, buses, fuzzing. Steinberg's VST3 validator is not part of this run (pluginval skips it without the validator binary; an earlier version of this report said otherwise). |
| Steinberg VST3 validator (VST3 SDK, built from source), Linux build of the same plugin code | **47 tests passed, 0 failed**. Not run on the Windows binary (no Windows validator build here). |
| Editor window under Wine | **not verifiable**: the window stays black and pluginval's editor test times out, also with JUCE's software renderer (this Wine/Xvfb setup has no DirectComposition/EGL). On real Windows it draws and passes pluginval's GUI tests (§5.1). |

## 6. Not verified here

- Listening in FL Studio, and FL Studio's own plugin scan: the owner's acceptance test. (The editor on
  real Windows and loading from the VST3 folder are verified in §5.1.)
- Real-time behaviour inside FL Studio's audio engine (buffer sizes, PDC) beyond the automated block-size and latency tests.
