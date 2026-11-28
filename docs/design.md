# Perde — Real-Time Vocal Pitch Correction Plugin (Design)

Date: 2026-11-27
Status: approved by owner 2026-11-27
Working name: **Perde** (Turkish music term for "pitch/fret"). Original name and UI; no Waves branding, names, look or presets.

## 1. Intent and the why

The owner wants a vocal pitch-correction plugin that does what **Waves Tune Real-Time** does, at comparable quality, for their own music production in **FL Studio on Windows**. It must work *live* (auto-correct while recording/playing back), **not** Melodyne-style offline note editing. When asked which engine to use, the owner said: "use whichever gives the highest-quality output."

Success, in the owner's terms: they insert Perde on a vocal mixer track in FL Studio, pick key + scale, and get either transparent natural correction or the hard "robot" effect, with no glitches, low enough latency to sing through, and quality they'd accept in place of Waves Tune Real-Time.

## 2. Goals

1. **Automatic real-time correction** of a monophonic vocal to the nearest allowed note.
2. **Key + scale** selection (Chromatic, Major, Natural/Harmonic/Melodic Minor, Major/Minor Pentatonic, Blues, Dorian, Phrygian, Lydian, Mixolydian, Locrian, Phrygian Dominant/"Hicaz-like"), plus per-note enable/disable on an on-screen keyboard (a disabled note is never a target).
3. **Retune Speed**: from 0 ms (instant, hard-tune/robot) to slow (natural, ~400 ms).
4. **Note Transition**: how quickly the target glides when the sung note changes (independent of retune speed).
5. **Humanize**: sustained notes get gentler correction than short notes, so long notes don't sound flat-lined.
6. **Vibrato preservation**: natural vibrato passes through at natural settings (falls out of the speed design, see §6.4).
7. **Correction Amount** (0–100%): partial correction.
8. **Formant preservation**: pitch changes must not cause "chipmunk"/"giant" timbre. On by default; a toggle exists.
9. **Voice type** (Soprano / Alto / Tenor / Low Male / Instrument): narrows detection range → better accuracy and lower latency.
10. **Two quality modes**:
    - *Tracking* (record/monitor): lowest latency ≈ 1.25 periods of the voice type's lowest note + one detector hop (a pitch-synchronous grain needs one full period plus a short crossfade): ≈ 10 ms Soprano (150 Hz), ≈ 13 ms Alto (110 Hz), ≈ 17 ms Tenor (80 Hz), ≈ 24 ms Low Male (55 Hz). (Corrected during planning; the earlier 8/10–11/14/20 ms figures ignored the crossfade.)
    - *Mix* (highest quality): more lookahead for better analysis and grain placement; latency reported to FL Studio so its plugin delay compensation (PDC) keeps the track in sync.
    - *Builder's call (recorded here):* Tracking is the **same engine as Mix with less lookahead**, not a separate lower-quality path; the §7 quality thresholds apply to both modes. The only relaxed criterion in Tracking is the onset of a genuine sung octave leap (may take up to the octave-guard hold time to be accepted). Latency is not bought by raising each voice type's lowest note. Default mode: Mix.
11. **MIDI control** (optional mode): incoming MIDI notes either (a) force the target note, or (b) define the allowed scale while held.
12. **Display**: current detected note, target note, cents deviation meter, and a scrolling graph of input pitch vs. corrected pitch.
13. **Reference pitch** A4 = 430–450 Hz (default 440).
14. **Factory presets** (original names): e.g. "Doğal" (natural), "Hafif Dokunuş" (light), "Pop Sıkı" (tight pop), "Robot" (hard tune).
15. All parameters **automatable** in FL Studio; full state saved in the FL project.

## 3. Non-goals

- Melodyne/Waves Tune (non-RT) style graphical note editing, offline analysis, note drawing.
- Polyphonic correction (chords, choirs, mixed tracks).
- Microtonal Turkish makam tuning with komas (possible later; v1 is 12-TET, Hicaz approximated by Phrygian Dominant).
- macOS/AU, AAX, Linux distribution (a Linux build exists only for development testing).
- Harmony generation, doubling, auto key detection.
- Copy protection / licensing / installer wizard (v1 ships as a zip + instructions).

## 4. Anti-goals (fails even if it "works")

- **Octave glitches**: detector jumping an octave and the output yelping. This is the #1 quality killer and must be guarded.
- **Clicks/pops** at note changes, at voiced/unvoiced boundaries, or on parameter changes.
- **Warbling consonants/breaths**: "s", "sh", "t", breaths must pass through clean, not pitch-processed.
- **Metallic/phasey/robotic tone when settings are natural.** At natural settings a listener should not hear processing.
- **Chipmunk timbre** on large corrections with formant preservation on.
- Crashes, hangs, or audio dropouts in FL Studio; CPU so high that several instances choke a normal PC.
- Audio-thread allocations, locks, or file I/O (real-time safety).

## 5. Constraints

- **Host**: FL Studio (current version) on Windows 10/11 x64. Format **VST3** (primary). Standalone .exe also built (JUCE gives it nearly free; useful for mic testing).
- FL Studio behaviours to handle: variable block sizes (including tiny and non-power-of-2 blocks), sample-rate changes (44.1–192 kHz), offline render, bypass, stereo mixer tracks (FL inserts are stereo), "smart disable", transport jumps. Must report latency to the host.
- **Framework**: JUCE 9.0.6 (C++17), CMake. JUCE is AGPLv3 / commercial dual-licensed: fine for personal use; **selling the plugin requires checking JUCE's licence terms** (see §10).
- **Real-time safety**: no allocation/locks/logging in `processBlock`; all buffers pre-allocated in `prepareToPlay` for the max block size and max sample rate; denormals flushed.
- **CPU budget**: < 2% of one modern core per instance at 48 kHz in Tracking mode; < 4% in Mix mode.
- **DSP core independent of JUCE** (builder's call): detector, note logic and PSOLA live in a plain C++ library with no JUCE dependency, so they are unit-testable alone and a later move to iPlug2 (if selling requires it) stays cheap.
- **Build environment**: development container is Linux. Windows binary is produced either by cross-compiling (clang-cl + MSVC SDK fetched by xwin) in the container, or natively by GitHub Actions `windows-latest`/MSVC in a repository the owner controls. Both build scripts are kept.

## 6. Approaches (decided)

Considered:

- **A. JUCE + custom pitch-synchronous engine (TD-PSOLA family)** — time-domain, pitch-synchronous overlap-add. Lowest latency (≈ one pitch period), formants preserved inherently because grains keep their spectral envelope, clean on monophonic voice. This is the family used by real-time vocal tuners. **Chosen** — owner asked for highest quality; for a real-time monophonic vocal this gives the most natural result at the lowest latency.
- **B. JUCE + spectral library (phase vocoder: Signalsmith Stretch / Rubber Band)** — faster to build, but 30–90 ms latency (bad for tracking), phasiness/metallic colour on voice, formant preservation needs extra cepstral processing; Rubber Band is GPL. Rejected.
- **C. iPlug2 instead of JUCE, same engine** — fully permissive licence (zlib), but less mature Windows/FL Studio GUI and tooling. Rejected for v1; remains the escape hatch if JUCE licensing blocks selling.

### 6.1 Signal flow

```
in (stereo) ─┬─► analysis mono sum (L+R)/2 ─► pre-filter (HPF 50 Hz, LPF ~1 kHz for detection only)
             │        └─► Pitch detector (f0, confidence, voiced?) ─► Note logic (scale, MIDI, speed,
             │                                                          transition, humanize, amount)
             │                                                          └─► target ratio r(t)
             ├─► Pitch-mark tracker (epochs on full-band mono)
             └─► per-channel PSOLA synth (shared marks + shared r(t)) ─► voiced/unvoiced crossfade
                 dry path delayed by the same latency ───────────────────┘          └─► out (stereo)
```

Both channels are resynthesised with the **same** analysis marks and ratio so the stereo image is preserved and channels stay phase-coherent. Mono-in/mono-out layout also supported.

### 6.2 Pitch detection

- YIN-family detector (difference function → cumulative mean normalised difference, absolute threshold, parabolic interpolation), FFT-accelerated, evaluated every hop (≈ 1–2 ms).
- Search range set by voice type (e.g. Soprano 150–1100 Hz, Alto 110–900 Hz, Tenor 80–700 Hz, Low Male 55–400 Hz, Instrument 40–1500 Hz).
- **Octave-error guards**: prefer the candidate consistent with the previous frame (continuity cost), sub-harmonic check, and require an octave jump to persist for N ms before accepting it.
- **Voicing decision** from YIN aperiodicity + RMS gate + zero-crossing rate, with hysteresis; outputs a confidence 0–1 that drives the dry/wet crossfade so consonants and breath pass through unprocessed.
- Short median/hysteresis smoothing of f0 in cents domain (must not smear vibrato: window ≤ ~10 ms).
- Mix mode may use a longer window/lookahead (e.g. 2× lowest period) for steadier estimates.

### 6.3 Pitch marks (epochs)

- Place one mark per period, refined to a consistent waveform landmark (e.g. local energy/peak maximum of a low-passed copy within ±¼ period of the predicted position) so grains line up period to period. Mark consistency is a primary quality driver; it gets its own tests.
- In unvoiced regions, marks continue at a fixed pseudo-period (e.g. 5 ms) so the synthesiser never starves; those regions are crossfaded to dry anyway.

### 6.4 Note logic (what pitch to aim for)

- Convert f0 → fractional MIDI note using the reference pitch.
- **Quantise** to the nearest *enabled* note of the current key/scale (or to held MIDI notes in MIDI mode), with **hysteresis** (≈ 10–20 cents beyond the midpoint) so the target doesn't flip-flop when singing between two notes.
- **Note Transition**: when the chosen target note changes, the target glides to the new note with time constant `T_transition`.
- **Retune Speed**: output pitch `p_out = p_in + c`, where the correction `c` follows `(target − p_in)` through a smoothing filter with time constant `T_speed`. `T_speed = 0` ⇒ `p_out = target` exactly (hard tune). With larger `T_speed`, fast pitch movements (vibrato, scoops) pass through while slow offsets are corrected — this is how vibrato is preserved.
- **Humanize**: `T_speed` is lengthened progressively the longer a note is sustained (scaled by the Humanize amount).
- **Amount**: `c ← c × amount`.
- Ratio `r = 2^((p_out − p_in)/12)`, clamped to a safe range (±1 octave), smoothed per sample to avoid zipper noise.
- When unvoiced: `r → 1` (and wet/dry crossfade to dry).

### 6.5 Pitch shifting (synthesis)

- TD-PSOLA: synthesis marks spaced by the *output* period `T_in / r`; for each synthesis mark choose the nearest analysis mark, take a ~2-period Hann-windowed grain centred on it, overlap-add at the synthesis mark. Mix mode uses symmetric 2-period Hann grains (latency ≈ 3.5 longest periods, compensated by FL Studio). Tracking mode uses grains that extend one period before the mark and a short crossfade (¼ period) after it, so the algorithmic delay ≈ 1.25 longest periods + detector hop.
- **Formant preservation ON**: grains used as-is (envelope preserved). **OFF**: grains resampled by `r` (formants move with pitch — creative effect).
- Window/grain normalisation so steady output level is constant regardless of `r` (no amplitude ripple).
- Latency-compensated dry path; voicing-confidence crossfade (≈ 5–10 ms ramps) between dry and PSOLA output.
- Large ratio guard: beyond ~±7 semitones quality naturally drops; acceptable since correction is normally < 1 semitone.

### 6.6 Latency

- Fixed per (voice type, quality mode, sample rate); reported via `setLatencySamples`. Changing voice type/mode updates latency (FL Studio re-syncs PDC). Measured latency must equal the reported latency (tested).

### 6.7 UI (original design)

Single resizable window (default ~900×520), dark theme:

```
┌──────────────────────────────────────────────────────────────────────┐
│ PERDE        Preset [Doğal ▾]          Voice [Alto ▾]  Mode [Mix ▾]  │
├──────────────────────────────────────────────────────────────────────┤
│  scrolling pitch graph: input (grey) vs corrected (accent), note grid │
├──────────────────────────────────────────────────────────────────────┤
│ Key [C ▾] Scale [Major ▾]   ▒ keyboard: click notes to enable/disable │
├──────────────────────────────────────────────────────────────────────┤
│ (Speed) (Transition) (Humanize) (Amount)  Formant[●]  A4 [440] MIDI[▾]│
│        Detected: A3  ‹──|──›  +12 ¢   Target: A3                      │
└──────────────────────────────────────────────────────────────────────┘
```

GUI reads analysis data from the audio thread via a lock-free FIFO; GUI never blocks audio.

## 7. Verification (how we prove quality)

Objective, automated (unit/integration tests, run on Linux build; Windows build runs the same tests in CI where possible):

1. **Detector accuracy**: synthetic sources (sine, saw, glottal-pulse train through vowel formant filters, with jitter, shimmer, vibrato, noise at 20 dB SNR) across each voice type's range: median error < 5 cents, gross (octave) error rate < 0.5% of voiced frames.
2. **Voicing**: noise bursts / fricative-like signals classified unvoiced ≥ 95%.
3. **Quantiser & note logic**: every key × scale; hysteresis; disabled notes never targeted; speed 0 ⇒ output exactly on target; vibrato depth retained ≥ 80% at natural speed settings.
4. **Shift accuracy**: shift synthetic vowels by −3…+3 semitones: output f0 error < 5 cents.
5. **Formant preservation**: spectral-envelope (cepstral/LPC) distance between input and shifted output stays below a threshold at ±3 semitones with formant ON, and clearly moves with formant OFF.
6. **Artifacts**: no samples above a click detector threshold at note changes and voiced/unvoiced transitions; no NaN/Inf/denormals; level change < 0.5 dB on steady tones.
7. **Latency**: measured (impulse/onset alignment) == reported, every mode/voice/sample rate.
8. **Robustness**: random block sizes 1–4096, sample rates 44.1/48/88.2/96/192 kHz, silence, DC, full-scale noise, parameter automation sweeps.
9. **CPU**: benchmark against the §5 budget.
10. **Host compatibility**: `pluginval` (strictness 10) on the VST3.

Listening/observation:

11. An offline CLI renderer (`perde-render in.wav out.wav --key C --scale major ...`) produces before/after WAVs for listening, using synthetic vowels plus any real dry vocal the owner supplies.
12. Screenshots of the UI retained alongside the build.
13. Final acceptance is the owner loading the Windows VST3 in FL Studio and listening (cannot be done in the container).

## 8. Deliverables

- Source: `perde/` (CMake project, `Source/` DSP + UI, `tests/`, `tools/perde-render`).
- Windows build: `Perde.vst3` (+ `Perde.exe` standalone), zipped, with a short Turkish install guide (copy to `C:\Program Files\Common Files\VST3`, rescan in FL Studio Plugin Manager, insert on mixer track).
- GitHub Actions workflow for native Windows MSVC builds + tests + pluginval.
- Test report with the measured numbers from §7.

## 9. Left to the builder

Exact DSP constants (thresholds, window sizes, hop, hysteresis values) within the targets above; code structure and class layout; test framework choice (Catch2 or JUCE UnitTest); UI colours and exact layout; preset parameter values; cross-compile toolchain details.

## 10. Owner decisions (2026-11-27)

- **Code location**: a new folder `perde/` in the current working copy. Nothing is pushed to the current repository (it belongs to someone else). The source and the Windows build are handed to the owner as zip files so nothing is lost when the container is reclaimed.
- **Real vocals**: the owner asked that open-licensed dry vocals be found online (e.g. YouTube, Creative Commons). Builder's call: prefer clearly licensed material (CC-licensed YouTube uploads, or an open dataset such as VocalSet, CC BY 4.0, on Zenodo); use it only locally for tests and listening; do not redistribute it with the plugin.
- **Intermediate builds**: none. The full v1 is built, then the owner tests it in FL Studio. Risk accepted: tuning happens without the owner's ears until the end; mitigated by the real-vocal tests and objective metrics in §7.
- **Windows verification** (follows from no owner-controlled repository): the Windows VST3 is cross-compiled in the container (clang-cl + xwin) and smoke-tested under Wine (load, process, pluginval where it runs). The GitHub Actions workflow is still included for a future repository. Final acceptance: the owner in FL Studio.
- **Name**: "Perde" unless the owner renames it.
- **Selling**: not decided; personal use assumed (JUCE under AGPLv3). The DSP core stays JUCE-free so this can change later.
- **Distribution (owner decision, 2026-11-28)**: free download, optional donations, **closed source**. JUCE is used under the JUCE 9 EULA **Starter** licence: free, annual revenue or funding limit $20,000, which for an individual counts all revenue from use of the Framework, "including donations, sponsorship, advertising". Above the limit: buy Indie ($40/month or $800 perpetual, up to $300,000) or move the JUCE-free DSP core to iPlug2. The repository must be private.
