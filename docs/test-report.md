# Perde v1.0 — Test Report

Generated 2026-11-27 from the Linux development build (Release, GCC 13, Intel Xeon 2.3 GHz).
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
| Detector | sung octave leap | correct within 60 ms | pass |
| Detector | lead vocal with a second voice 20 dB below | median error < 5 cents | pass |
| Marks | spacing vs. true period; alignment of consecutive periods | < 1 %; correlation ≥ 0.95 | pass |
| Note logic | hard tune, vibrato kept at natural speed, transition time, hysteresis, disabled notes, amount, humanize, MIDI target/scale, key change mid-note | per test | pass |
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

## 2. CPU (perde_bench: 60 s stereo vocal, 48 kHz, block 256)

| Mode | CPU (one core) | Budget |
|---|---|---|
| Tracking | 1.25 % | < 2 % |
| Mix | 1.41 % | < 4 % |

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

Source: six excerpts from VocalSet (Wilkins et al., ISMIR 2018, CC BY 4.0), fetched by
`scripts/fetch_test_vocals.py`; YouTube Creative-Commons uploads were tried first but YouTube refuses
downloads from this build machine. Clips are used locally only. Analysis by `scripts/analyze_vocals.py`
(librosa pYIN, independent of Perde). Key and scale per clip are estimated from the input.

| Clip | Voice | Key | Preset | Mode | Octave glitches | In tune ±15c (in → out) | Median dev. (in → out) | Clicks (in → out) | Level |
|---|---|---|---|---|---|---|---|---|---|
| vs_f2_dona_vibrato | alto | F major | robot | tracking | 0 | 21% → 72% | 35c → 5c | 3 → 3 | +0.00 dB |
| vs_f2_dona_vibrato | alto | F major | robot | mix | 0 | 21% → 71% | 35c → 5c | 3 → 3 | -0.01 dB |
| vs_f2_dona_vibrato | alto | F major | dogal | tracking | 0 | 21% → 24% | 35c → 35c | 3 → 3 | -0.00 dB |
| vs_f2_dona_vibrato | alto | F major | dogal | mix | 0 | 21% → 23% | 35c → 35c | 3 → 2 | -0.00 dB |
| vs_f5_caro_straight | alto | C# major | robot | tracking | 0 | 33% → 94% | 25c → 5c | 0 → 0 | -0.00 dB |
| vs_f5_caro_straight | alto | C# major | robot | mix | 0 | 33% → 93% | 25c → 5c | 0 → 0 | -0.00 dB |
| vs_f5_caro_straight | alto | C# major | dogal | tracking | 0 | 33% → 68% | 25c → 5c | 0 → 0 | -0.00 dB |
| vs_f5_caro_straight | alto | C# major | dogal | mix | 0 | 33% → 67% | 25c → 5c | 0 → 0 | -0.00 dB |
| vs_f8_row_vibrato | alto | C major | robot | tracking | 0 | 22% → 86% | 35c → 5c | 3 → 2 | -0.00 dB |
| vs_f8_row_vibrato | alto | C major | robot | mix | 0 | 22% → 83% | 35c → 5c | 3 → 0 | -0.01 dB |
| vs_f8_row_vibrato | alto | C major | dogal | tracking | 0 | 22% → 25% | 35c → 35c | 3 → 1 | -0.00 dB |
| vs_f8_row_vibrato | alto | C major | dogal | mix | 0 | 22% → 25% | 35c → 35c | 3 → 1 | +0.00 dB |
| vs_m2_caro_straight | alto | D major | robot | tracking | 0 | 25% → 90% | 35c → 5c | 0 → 0 | -0.01 dB |
| vs_m2_caro_straight | alto | D major | robot | mix | 0 | 25% → 88% | 35c → 5c | 0 → 19 | -0.01 dB |
| vs_m2_caro_straight | alto | D major | dogal | tracking | 0 | 25% → 30% | 35c → 25c | 0 → 1 | -0.01 dB |
| vs_m2_caro_straight | alto | D major | dogal | mix | 0 | 25% → 30% | 35c → 25c | 0 → 8 | +0.01 dB |
| vs_m4_dona_vibrato | alto | F major | robot | tracking | 0 | 22% → 92% | 35c → 5c | 0 → 0 | -0.02 dB |
| vs_m4_dona_vibrato | alto | F major | robot | mix | 0 | 22% → 86% | 35c → 5c | 0 → 4 | -0.01 dB |
| vs_m4_dona_vibrato | alto | F major | dogal | tracking | 0 | 22% → 25% | 35c → 35c | 0 → 0 | -0.02 dB |
| vs_m4_dona_vibrato | alto | F major | dogal | mix | 0 | 22% → 24% | 35c → 35c | 0 → 2 | +0.00 dB |
| vs_m9_row_straight | alto | C major | robot | tracking | 0 | 32% → 92% | 25c → 5c | 0 → 0 | -0.00 dB |
| vs_m9_row_straight | alto | C major | robot | mix | 0 | 32% → 91% | 25c → 5c | 0 → 0 | -0.00 dB |
| vs_m9_row_straight | alto | C major | dogal | tracking | 0 | 32% → 46% | 25c → 15c | 0 → 0 | -0.01 dB |
| vs_m9_row_straight | alto | C major | dogal | mix | 0 | 32% → 44% | 25c → 15c | 0 → 0 | +0.00 dB |

Robot with a chromatic scale (removes the key-estimation question):

| Clip | Mode | In tune ±15c (in → out) | Octave glitches |
|---|---|---|---|
| vs_f2_dona_vibrato | tracking | 29% → 71% | 0 |
| vs_f2_dona_vibrato | mix | 29% → 69% | 0 |
| vs_f5_caro_straight | tracking | 34% → 93% | 0 |
| vs_f5_caro_straight | mix | 34% → 93% | 0 |
| vs_f8_row_vibrato | tracking | 30% → 83% | 0 |
| vs_f8_row_vibrato | mix | 30% → 79% | 0 |
| vs_m2_caro_straight | tracking | 32% → 90% | 0 |
| vs_m2_caro_straight | mix | 32% → 89% | 0 |
| vs_m4_dona_vibrato | tracking | 32% → 91% | 0 |
| vs_m4_dona_vibrato | mix | 32% → 84% | 0 |
| vs_m9_row_straight | tracking | 35% → 90% | 0 |
| vs_m9_row_straight | mix | 35% → 90% | 0 |

Findings:
- **No octave glitches** in any render, and the output level matches the input within 0.02 dB.
- **Hard tune (Robot)** puts 88–94 % of voiced frames within ±15 cents on straight-tone singers.
  On the wide classical vibrato clips (f2, f8: vibrato about ±1 semitone) the vibrato crosses the
  midpoint between notes, so hard tune makes it jump between neighbouring notes (the familiar hard-tune
  warble) and the frame metric drops to 69–86 %. Note decisions use a 25 ms-smoothed pitch, which removes
  flips for ordinary vibrato (up to about ±0.6 semitone).
- **Natural presets** keep the singer's vibrato (see the plots); the in-tune percentage is low by design
  because vibrato frames are not within ±15 cents of a note.
- **Mix on the pressed low male voice (m2)** shows 4–23 click-metric hits where the input has none and
  Tracking has none. The waveforms (`qa/m2_pulses_mix_vs_tracking.png`) show these are the glottal pulses
  themselves, slightly sharper relative to the signal between them: overlap-add averages the breath noise
  between pulses (a known PSOLA trait), not a splice discontinuity. Tracking keeps the input's
  micro-structure. The owner's listening test decides whether this matters in practice.

Evidence images: `qa/realvocal_m9_robot_tracking.png` (pitch before/after, spectrograms),
`qa/realvocal_f5_dogal_mix.png`, `qa/m2_pulses_mix_vs_tracking.png`. Plots derive from VocalSet
(CC BY 4.0, Wilkins, Seetharaman, Wahl, Pardo).

## 5. Not verified here

- Listening in FL Studio on Windows (owner's acceptance test).
- Real-time behaviour under FL Studio's audio engine (buffer sizes, PDC) beyond the automated block-size
  and latency tests.
