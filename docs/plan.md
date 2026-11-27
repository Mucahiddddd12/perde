# Perde v1.0 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A real-time, formant-preserving vocal pitch-correction VST3 (+ standalone) for FL Studio on Windows x64, built and verified from a Linux container.

**Architecture:** A JUCE-free C++17 DSP core (`perde_core`: YIN detector → pitch marks → note logic → TD-PSOLA) wrapped by a thin JUCE 9 plugin. Everything in the core works on absolute sample indices so processing is block-size independent. Windows binaries are cross-compiled (clang-cl + xwin) and smoke-tested under Wine.

**Tech Stack:** C++17, CMake ≥ 3.22 + Ninja, JUCE 9.0.6, Catch2 v3.7.1, clang-cl 18 / lld-link + xwin, Wine, pluginval, Python 3 (yt-dlp, librosa, numpy, matplotlib) for test data and independent analysis.

**Spec:** `perde/docs/design.md` (approved 2026-11-27).

## Global Constraints

- All work lives under `perde/` (owner decision). No push to the current repository; deliverables are zips sent to the owner.
- Name **Perde**, company "Perde Audio", manufacturer code `Prde`, plugin code `Prd1`, version 1.0.0. No Waves names, branding, look or presets anywhere.
- Windows 10/11 x64, VST3 + Standalone, static CRT (`/MT`) so no VC++ redistributable is needed.
- Real-time safety in every `process` path: no allocation, locks, logging or I/O; all buffers sized in `prepare` for the worst case (Instrument/LowMale, Mix mode, 192 kHz, block 4096).
- Sample rates 44.1, 48, 88.2, 96, 192 kHz; block sizes 0–4096, varying per call.
- Voice ranges (Hz): Soprano 150–1100, Alto 110–900, Tenor 80–700, LowMale 55–400, Instrument 40–1500. `T_max = sampleRate / minHz`.
- Latency (samples) is exactly `latencySamples()`, and it is ≤ `1.25·T_max + 2 ms` (Tracking) and ≤ `3.5·T_max + 2 ms` (Mix).
- Quality thresholds (§7 of spec), both modes: detector median error < 5 cents, octave errors < 0.5 % of voiced frames, unvoiced classification ≥ 95 %, vibrato retained ≥ 80 % at natural settings, shift error < 5 cents, level change < 0.5 dB, zero clicks by `countClicks`.
- CPU: < 2 % (Tracking) / < 4 % (Mix) of one core per stereo instance at 48 kHz, measured by `perde_bench`.
- Parameter ranges: Speed 0–400 ms, Transition 0–300 ms, Humanize 0–100 %, Amount 0–100 %, A4 430–450 Hz (default 440).
- Test vocals live in `perde/testdata/` (git-ignored), with source + licence recorded in `perde/testdata/SOURCES.md`; never redistributed.
- Commits: Conventional Commits, ending with the session attribution lines.

## Review Focus

1. **Singer below the selected voice range** (male voice on Alto): must never be reported voiced an octave up. Pinned in Task 3 (`below-range input never yields octave-up voiced pitch`).
2. **Very quiet or clipped input** (−45 dBFS whisper-level take; hard-clipped take): correction still works on the quiet take, output stays finite and level-matched. Pinned in Task 7 (`quiet and clipped inputs`).
3. **Backing/reverb bleed** under the vocal (a second, 20 dB quieter voice): detector keeps tracking the lead. Pinned in Task 3 (`lead vocal tracked under 20 dB bleed`).
4. **Key/scale automated mid-note** in FL Studio: target glides, no jump or click. Pinned in Task 5 (`key change mid-note glides`) and Task 7 (`parameter automation sweep`).
5. **Host calls with 0-sample blocks, odd block sizes, or a transport jump (`reset`)**: identical output to fixed-block processing, no stale-state burst. Pinned in Task 7 (`block-size invariance`, `reset clears state`).

---

## File Structure

```
perde/
  CMakeLists.txt                 options PERDE_BUILD_PLUGIN (ON), PERDE_BUILD_TESTS (ON)
  cmake/Dependencies.cmake       FetchContent: JUCE 9.0.6, Catch2 v3.7.1
  cmake/toolchain-windows-clangcl.cmake
  .gitignore                     build*/ dist/ testdata/
  core/include/perde/            JUCE-free public headers (one class per file)
    Types.h  Scale.h  AudioRing.h  PitchTrack.h  PitchDetector.h  PitchMarker.h
    NoteLogic.h  PsolaShifter.h  SpscFifo.h  Engine.h  Presets.h
  core/src/*.cpp
  tests/support/SignalGen.{h,cpp}  Analysis.{h,cpp}   independent of core
  tests/test_*.cpp, tests/bench_engine.cpp
  tools/wav/WavIO.{h,cpp}  tools/render/main.cpp  tools/winsmoke/main.cpp  tools/screenshot/main.cpp
  plugin/Source/Parameters.{h,cpp}  PluginProcessor.{h,cpp}  PluginEditor.{h,cpp}
  plugin/Source/ui/PerdeLookAndFeel.{h,cpp}  PitchGraph.{h,cpp}  NoteKeyboard.{h,cpp}
  scripts/setup_linux_deps.sh  build_linux.sh  setup_xwin.sh  build_windows.sh
          run_pluginval.sh  fetch_test_vocals.py  analyze_vocals.py  package.sh
  .github/workflows/windows.yml  (for a future owner repository; untested here)
  docs/design.md  docs/plan.md  docs/KURULUM.md  docs/test-report.md  docs/screenshots/
```

---

### Task 1: Project skeleton, Linux toolchain, scales

**Files:**
- Create: `perde/CMakeLists.txt`, `perde/cmake/Dependencies.cmake`, `perde/.gitignore`, `perde/core/CMakeLists.txt`, `perde/tests/CMakeLists.txt`, `perde/scripts/setup_linux_deps.sh`, `perde/scripts/build_linux.sh`
- Create: `perde/core/include/perde/Types.h`, `perde/core/include/perde/Scale.h`, `perde/core/src/Scale.cpp`
- Test: `perde/tests/test_scale.cpp`

**Interfaces:**
- Produces (`Types.h`):
  - `enum class VoiceType { Soprano, Alto, Tenor, LowMale, Instrument };`
  - `enum class QualityMode { Tracking, Mix };`
  - `enum class MidiMode { Off, Target, Scale };`
  - `struct VoiceRange { float minHz, maxHz; }; VoiceRange voiceRange(VoiceType);`
  - `struct PitchEstimate { int64_t center; float hz; float confidence; bool voiced; };` (`hz == 0` when unvoiced)
- Produces (`Scale.h`):
  - `enum class ScaleType { Chromatic, Major, NaturalMinor, HarmonicMinor, MelodicMinor, MajorPentatonic, MinorPentatonic, Blues, Dorian, Phrygian, Lydian, Mixolydian, Locrian, PhrygianDominant, Count };`
  - `uint16_t scaleMask(int key, ScaleType s);` bit *i* = pitch class *i* (0 = C) allowed
  - `const char* scaleName(ScaleType s);`
  - `int quantize(float midi, uint16_t mask, int current, float hysteresisSemitones);` nearest allowed MIDI note; ties go to the lower note; a switch away from `current` (≥ 0) happens only once the input is `hysteresis` past the midpoint; returns −1 if `mask == 0`.

- [ ] **Step 1: Install Linux build deps** — `scripts/setup_linux_deps.sh` apt-installs `libasound2-dev libfreetype-dev libfontconfig1-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxext-dev xvfb`. Run it; expected exit 0.
- [ ] **Step 2: Write the failing test** `tests/test_scale.cpp`

```cpp
TEST_CASE("scale masks") {
  REQUIRE(scaleMask(0, ScaleType::Major) == 0xAB5);      // C D E F G A B
  REQUIRE(scaleMask(2, ScaleType::Major) == 0xAD6);      // D major
  REQUIRE(scaleMask(9, ScaleType::NaturalMinor) == scaleMask(0, ScaleType::Major));
  REQUIRE(scaleMask(0, ScaleType::Chromatic) == 0xFFF);
  REQUIRE(scaleMask(4, ScaleType::PhrygianDominant) == 0xB35);  // E F G# A B C D → pcs {0,2,4,5,8,9,11}
}
TEST_CASE("quantize with hysteresis") {
  const auto c = scaleMask(0, ScaleType::Major);
  REQUIRE(quantize(60.4f, c, -1, 0.15f) == 60);
  REQUIRE(quantize(61.0f, c, -1, 0.15f) == 60);          // tie → lower
  REQUIRE(quantize(64.6f, c, 64, 0.15f) == 64);          // not past 64.65
  REQUIRE(quantize(64.7f, c, 64, 0.15f) == 65);
  REQUIRE(quantize(64.6f, c, -1, 0.15f) == 65);
  REQUIRE(quantize(70.0f, 0, -1, 0.15f) == -1);
}
```
- [ ] **Step 3: Run it, expect a build/link failure** — `scripts/build_linux.sh && ctest --test-dir build/linux -R scale` → FAIL (undefined `scaleMask`).
- [ ] **Step 4: Implement `Types.h`, `Scale.h/.cpp`, CMake skeleton.** Intervals: Major {0,2,4,5,7,9,11}, NatMinor {0,2,3,5,7,8,10}, HarmMinor {0,2,3,5,7,8,11}, MelMinor {0,2,3,5,7,9,11}, MajPent {0,2,4,7,9}, MinPent {0,3,5,7,10}, Blues {0,3,5,6,7,10}, Dorian {0,2,3,5,7,9,10}, Phrygian {0,1,3,5,7,8,10}, Lydian {0,2,4,6,7,9,11}, Mixolydian {0,2,4,5,7,9,10}, Locrian {0,1,3,5,6,8,10}, PhrygianDominant {0,1,4,5,7,8,10}. `build_linux.sh` configures `build/linux` (Ninja, Release, `PERDE_BUILD_PLUGIN=OFF` until Task 9 flips the default).
- [ ] **Step 5: Run tests** → PASS.
- [ ] **Step 6: Commit** `feat(perde): project skeleton and scale quantizer`

---

### Task 2: Test signal toolkit (independent of the core)

**Files:**
- Create: `perde/tests/support/SignalGen.{h,cpp}`, `perde/tests/support/Analysis.{h,cpp}`
- Test: `perde/tests/test_support.cpp`

**Interfaces:**
- Produces (`namespace perde::test`):
  - `std::vector<float> sine(double sr, double hz, double seconds, float amp = 0.5f);`
  - `struct VowelSpec { std::vector<std::pair<double,double>> f0Points; /* (t s, Hz), linear in cents */ double seconds; double vibratoHz = 0, vibratoCents = 0; double jitter = 0, shimmer = 0; double snrDb = 1e9; char vowel = 'a'; float amp = 0.5f; uint32_t seed = 1; };`
  - `std::vector<float> vowel(double sr, const VowelSpec&);` glottal pulse train (Rosenberg pulse) through 4 formant resonators (`'a' 'e' 'i' 'o' 'u'` tables), deterministic per seed.
  - `std::vector<float> noise(double sr, double seconds, float amp, uint32_t seed, double highpassHz = 0);`
  - `double trueF0At(const VowelSpec&, double t);` (including vibrato)
  - `double measureF0(const float* x, int len, double sr, double minHz, double maxHz);` long-window normalised autocorrelation + parabolic interpolation (does **not** use core code).
  - `std::vector<double> envelopeDb(const float* x, int len, double sr);` cepstrally liftered log envelope, 64 bands 100–5000 Hz.
  - `double envelopeDistanceDb(const std::vector<double>&, const std::vector<double>&);` mean abs difference after level alignment.
  - `int countClicks(const float* x, int len, double sr);` counts samples whose 2nd difference exceeds 12× the local (5 ms) RMS of the 2nd difference.
  - `double rmsDb(const float* x, int len);` and `double cents(double a, double b);`

- [ ] **Step 1: Write failing tests** — `measureF0(sine 220 Hz, 1 s)` within 0.5 cent; `measureF0(vowel{f0 110 Hz, no jitter})` within 1 cent of 110; vowel with vibrato 5.5 Hz ±50 cents: `trueF0At` peak-to-peak ≈ 100 cents; `countClicks` on a sine = 0 and on a sine with one sample flipped in sign = 1; `envelopeDistanceDb(vowel 'a' @110, vowel 'a' @220) < 2.0` and `('a' vs 'i') > 4.0`.
- [ ] **Step 2: Run** → FAIL (undefined symbols).
- [ ] **Step 3: Implement** SignalGen and Analysis.
- [ ] **Step 4: Run** → PASS.
- [ ] **Step 5: Commit** `test(perde): synthetic vocal signals and independent analysis`

---

### Task 3: Pitch detector

**Files:**
- Create: `perde/core/include/perde/AudioRing.h`, `perde/core/include/perde/PitchDetector.h`, `perde/core/src/PitchDetector.cpp`
- Test: `perde/tests/test_pitch_detector.cpp`

**Interfaces:**
- Produces:
  - `class AudioRing { void prepare(int capacity); void reset(int64_t start = 0); void push(const float* x, int n); int64_t end() const; int64_t begin() const; float at(int64_t idx) const; };` absolute-indexed single-channel history.
  - `class PitchDetector { void prepare(double sr, VoiceRange r, QualityMode m); void reset(); int hop() const; int process(const float* mono, int n, PitchEstimate* out, int maxOut); };` emits one estimate per `hop()` full-rate samples; `center` is the absolute full-rate index the estimate describes.

Algorithm decisions (constants may be tuned within the targets):
- Decimate by `D = max(1, floor(sr / 16000))` with a linear-phase FIR low-pass (cutoff 0.4·sr/D); hop = 24 decimated samples.
- YIN on the decimated signal: integration window = τ_max, CMNDF, absolute threshold 0.15, parabolic interpolation, then refine the period on the full-rate signal by maximising normalised autocorrelation within ±D samples.
- Voiced if CMNDF minimum < 0.25 and RMS > −55 dBFS, with hysteresis (enter 0.20 / leave 0.30). `confidence = clamp(1 − cmndf/0.3, 0, 1)`.
- Octave guard: a candidate within 50 cents of 2× or ½× the tracked pitch is replaced by the candidate nearest the tracked period unless it persists 40 ms. Also prefer the larger-τ candidate when its CMNDF is within 0.05 of the minimum (sub-harmonic check).
- Mix mode: estimate centre = window centre. Tracking mode: same window (past data only); `center = newest − τ_max·D`.

- [ ] **Step 1: Write failing tests**

```cpp
TEST_CASE("vowels across voice ranges") {           // 44.1k and 48k, every VoiceType, f0 ∈ {1.1·min, √(min·max), 0.9·max}
  // vowel{jitter .005, shimmer .03, snrDb 20, 1 s}; skip first 100 ms
  REQUIRE(medianAbsCents <= 5.0);  REQUIRE(octaveErrorRate < 0.005);  REQUIRE(voicedFraction >= 0.95);
}
TEST_CASE("vibrato tracked")      { /* 220 Hz, 5.5 Hz ±50 cents: median |est − trueF0At(center)| < 10 cents */ }
TEST_CASE("noise is unvoiced")    { /* white −20 dBFS and highpassed(3 kHz) −20 dBFS: unvoiced ≥ 95 % */ }
TEST_CASE("silence")              { /* all unvoiced, all finite */ }
TEST_CASE("below-range input never yields octave-up voiced pitch") { /* Alto, vowel 90 Hz: frames voiced within 50 cents of 180 Hz < 0.5 % */ }
TEST_CASE("sung octave leap accepted") { /* 220→440 step at 0.5 s: all estimates from 0.56 s within 10 cents of 440 */ }
TEST_CASE("lead vocal tracked under 20 dB bleed") { /* 'a' 196 Hz + 'o' 261.6 Hz at −20 dB: median error to 196 < 5 cents */ }
TEST_CASE("block size does not change estimates") { /* blocks of 1, 7, 64, 4096 → identical estimate sequences */ }
```
- [ ] **Step 2: Run** → FAIL.
- [ ] **Step 3: Implement** `AudioRing`, `PitchDetector`.
- [ ] **Step 4: Run** → PASS (tune constants until it does; record final constants in a comment block at the top of `PitchDetector.cpp`).
- [ ] **Step 5: Commit** `feat(perde): YIN pitch detector with voicing and octave guard`

---

### Task 4: Pitch track and pitch marks

**Files:**
- Create: `perde/core/include/perde/PitchTrack.h`, `perde/core/include/perde/PitchMarker.h`, `perde/core/src/PitchTrack.cpp`, `perde/core/src/PitchMarker.cpp`
- Test: `perde/tests/test_pitch_marker.cpp`

**Interfaces:**
- Consumes: `AudioRing`, `PitchEstimate`.
- Produces:
  - `class PitchTrack { void prepare(int capacity); void reset(); void push(const PitchEstimate&); float periodAt(int64_t idx, float fallback) const; float confidenceAt(int64_t idx) const; bool voicedAt(int64_t idx) const; int64_t lastCenter() const; };` linear interpolation between centres; holds the last value beyond `lastCenter()`.
  - `struct Mark { int64_t pos; float period; bool voiced; };`
  - `class PitchMarker { void prepare(double sr, VoiceRange r, QualityMode m); void reset(); void update(const AudioRing& mono, const PitchTrack& track); int count() const; const Mark& mark(int i) const; /* i = 0 oldest retained */ int nearest(int64_t pos) const; int latestUsable(int64_t availableEnd) const; };`

Algorithm: next mark predicted at `prev.pos + period(prev.pos)`; refined by maximising the normalised cross-correlation of the one-period segment ending at the candidate against the segment ending at `prev`, over ±25 % of the period. Tracking uses only these one-sided (left) segments, so a mark needs data up to `pos + 0.25·T`; Mix additionally uses a centred segment and needs `pos + 0.75·T`. Unvoiced: pseudo-period = 5 ms, no refinement. First voiced mark after unvoiced: the minimum short-term energy point within one period (so crossfades land in the quiet part of the cycle).

- [ ] **Step 1: Write failing tests** — mark spacing within 1 % of true period (vowels 110/220/440 Hz, both modes); consecutive one-period segments correlate ≥ 0.95 (jitter 0.5 %); Tracking never emits a mark with `pos + 0.25·T > mono.end()`; unvoiced pseudo-marks every 5 ms ± 1 sample; block-size invariance of the mark list.
- [ ] **Step 2: Run** → FAIL.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** → PASS.
- [ ] **Step 5: Commit** `feat(perde): pitch track and correlation-aligned pitch marks`

---

### Task 5: Note logic

**Files:**
- Create: `perde/core/include/perde/NoteLogic.h`, `perde/core/src/NoteLogic.cpp`
- Test: `perde/tests/test_note_logic.cpp`

**Interfaces:**
- Consumes: `quantize`, `scaleMask`, `PitchEstimate`, `MidiMode`.
- Produces:
  - `struct NoteLogicParams { int key = 0; ScaleType scale = ScaleType::Major; uint16_t disabledMask = 0; float speedMs = 60, transitionMs = 40, humanize = 0.3f, amount = 1.0f, referenceHz = 440; MidiMode midiMode = MidiMode::Off; };`
  - `struct NoteResult { float inputMidi, targetMidi, outputMidi, ratio; bool voiced; };`
  - `class NoteLogic { void prepare(double hopSeconds); void reset(); void setParams(const NoteLogicParams&); void setHeldNotes(const std::bitset<128>&); NoteResult step(const PitchEstimate&); };`

Rules (spec §6.4): allowed pitch classes = `scaleMask(key, scale) & ~disabledMask` (MIDI Scale mode: pitch classes of held notes; MIDI Target mode: the most recent held note's pitch class in the octave nearest the input; both fall back to the scale when nothing is held). Hysteresis 0.15 semitone. Target glides to a new note with one-pole τ = transitionMs. Correction `c` follows `(target − input)` with one-pole τ_eff = `speedMs + humanize · 250 ms · clamp((held − 0.15 s)/0.5 s, 0, 1)`; `speedMs == 0` and humanize term 0 ⇒ `c = target − input` exactly. `output = input + amount·c`; `ratio = 2^((output − input)/12)` clamped to [0.5, 2]. Unvoiced ⇒ ratio 1; at a voiced onset `c = 0` and the target is set without glide.

- [ ] **Step 1: Write failing tests**

```cpp
TEST_CASE("hard tune")              { /* speed 0, steady A3 − 30 cents → |output − 57| < 0.001 */ }
TEST_CASE("hard tune flattens vibrato") { /* speed 0, ±40 cents 5.5 Hz → output std dev < 1 cent */ }
TEST_CASE("natural keeps vibrato")  { /* speed 80 ms, humanize 0 → output vibrato depth ≥ 0.8 × input; steady 30 cents flat converges within 5 cents after 400 ms */ }
TEST_CASE("transition time")        { /* target 60→62: glide reaches 63.2 % within transitionMs ± 10 % */ }
TEST_CASE("hysteresis holds")       { /* input 64.5 ± 0.1 for 2 s → target never changes */ }
TEST_CASE("disabled notes never targeted") { /* 10 000 seeded random inputs, E disabled → no target with pc 4 */ }
TEST_CASE("amount")                 { /* amount 0.5, steady 40 cents flat, speed 0 → output 20 cents flat ± 0.5 */ }
TEST_CASE("humanize relaxes long notes") { /* speed 0, humanize 1, 2 s note with vibrato: last-second depth ≥ 0.5 × input, first 100 ms flat */ }
TEST_CASE("midi target and scale")  { /* Target held 67, input 64.3 → target 67; Scale held {60,64,67}, input 62.2 → 64 */ }
TEST_CASE("unvoiced and onset")     { /* unvoiced → ratio 1; onset with speed 100 ms → first output within 1 cent of input */ }
TEST_CASE("key change mid-note glides") { /* C major → D major while singing 60.0, transition 50 ms: per-hop |Δoutput| < 0.1 semitone */ }
```
- [ ] **Step 2: Run** → FAIL.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** → PASS.
- [ ] **Step 5: Commit** `feat(perde): note logic (scale, speed, transition, humanize, MIDI)`

---

### Task 6: PSOLA shifter

**Files:**
- Create: `perde/core/include/perde/PsolaShifter.h`, `perde/core/src/PsolaShifter.cpp`
- Test: `perde/tests/test_psola.cpp`

**Interfaces:**
- Consumes: `AudioRing`, `PitchMarker`.
- Produces:
  - `class PsolaShifter { void prepare(double sr, int maxPeriod, int maxChannels); void reset(int64_t outputStart, int latency); void setMode(QualityMode m); void setFormantPreserve(bool on); void render(const AudioRing* const* in, int numCh, const PitchMarker& marks, float (*ratioAt)(const void* ctx, int64_t inputPos), const void* ctx, float* const* out, int n); };` output index `o` corresponds to input index `o − latency`.

Algorithm (spec §6.5): synthesis marks advance by `period(a)/ratio`. At ratio 1 synthesis marks lock to `analysis mark + latency` exactly (bit-exact passthrough). Mix grains: Hann over [a − T, a + T]. Tracking grains: [a − T, a + 0.25·T], raised-cosine rise over the first 0.25·T and fall over the last 0.25·T, flat between. Overlap-add into an output accumulator together with the window sum; divide by `max(windowSum, 0.05)`. Mark choice: nearest to the mapped input position (Mix); nearest among marks whose grain is fully inside the available input (Tracking). Formant off: grain is resampled by `ratio` (cubic interpolation) before placement.

- [ ] **Step 1: Write failing tests** — ratio 1 reproduces delayed input with error < −60 dB (both modes, jitter 0); shifts of ±1, ±3 semitones on vowels at 110/220/440 Hz: `measureF0` of the steady part within 5 cents of target (both modes); formant on at ±3 semitones: `envelopeDistanceDb` ≤ 2.0; formant off at +3: ≥ 3.0; RMS change < 0.5 dB over ±3 semitones; ratio steps 1 → 2^(1/12) → 1 every 200 ms: `countClicks == 0`; render in blocks of 1/13/4096 identical.
- [ ] **Step 2: Run** → FAIL.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** → PASS.
- [ ] **Step 5: Commit** `feat(perde): TD-PSOLA shifter with tracking and mix grains`

---

### Task 7: Engine

**Files:**
- Create: `perde/core/include/perde/SpscFifo.h`, `perde/core/include/perde/Engine.h`, `perde/core/src/Engine.cpp`, `perde/core/include/perde/Presets.h`, `perde/core/src/Presets.cpp`
- Test: `perde/tests/test_engine.cpp`, `perde/tests/bench_engine.cpp` (ctest target `perde_bench`)

**Interfaces:**
- Consumes: everything above.
- Produces:
  - `struct EngineParams { NoteLogicParams notes; VoiceType voice = VoiceType::Alto; QualityMode mode = QualityMode::Mix; bool formantPreserve = true; };`
  - `struct Telemetry { float inputMidi, targetMidi, outputMidi, confidence; bool voiced; };`
  - `template <typename T, int N> class SpscFifo { bool push(const T&); bool pop(T&); };` lock-free, single producer/consumer.
  - `class Engine { void prepare(double sr, int maxBlock, int numChannels); void reset(); void setParams(const EngineParams&); int latencySamples() const; void noteOn(int); void noteOff(int); void allNotesOff(); void process(const float* const* in, float* const* out, int numCh, int n); bool popTelemetry(Telemetry&); };` in-place allowed (`in == out`); a voice or mode change re-derives latency, resets state and fades in over 10 ms.
  - `struct Preset { const char* name; EngineParams params; }; const std::vector<Preset>& factoryPresets();` — "Doğal" (speed 60, transition 40, humanize 0.30, amount 1.0), "Hafif Dokunuş" (150, 80, 0.50, 0.70), "Pop Sıkı" (15, 20, 0.15, 1.0), "Robot" (0, 0, 0, 1.0). Values may be retuned in Task 8.

Wiring: mono sum → AudioRing → PitchDetector → PitchTrack + NoteLogic (one `step` per estimate; ratio and wet = smoothed confidence stored by estimate centre) → PitchMarker → PsolaShifter per channel with shared marks and ratio → crossfade with the latency-delayed dry signal by wet (5 ms smoothing). Latency: Tracking `ceil(1.25·T_max) + hop`, Mix `ceil(3.5·T_max) + hop`.

- [ ] **Step 1: Write failing tests**

```cpp
TEST_CASE("latency reported equals measured")  { /* every voice × mode × {44.1k,48k,88.2k,96k,192k}, amount 0: xcorr lag == latencySamples(); and within the Global bound */ }
TEST_CASE("end-to-end correction")             { /* vowel A3 +30 cents, C major, Robot preset: steady output within 5 cents of 220 Hz, both modes */ }
TEST_CASE("block-size invariance")             { /* seeded random blocks 0..4096 vs fixed 512: max |diff| < 1e-6 */ }
TEST_CASE("reset clears state")                { /* after reset(), output equals a freshly prepared engine on the same input */ }
TEST_CASE("silence, DC, full-scale noise")     { /* silence → exactly 0 after latency; DC 0.5 and noise ±1: all finite, |y| ≤ 4 */ }
TEST_CASE("quiet and clipped inputs")          { /* vowel at −45 dBFS corrected within 5 cents, level within 0.5 dB; vowel ×10 hard-clipped at 0.3: finite, level within 1 dB, no octave jump in output */ }
TEST_CASE("parameter automation sweep")        { /* key/scale/speed/amount randomised every 10 ms for 5 s: finite, countClicks == 0 */ }
TEST_CASE("stereo shares analysis")            { /* L == R → outL == outR; L = 0.5·R → outL == 0.5·outR within 1e-6 */ }
TEST_CASE("telemetry flows")                   { /* ≥ 1 entry per 2 ms of voiced input; push never blocks when full */ }
TEST_CASE("presets exist")                     { /* 4 presets, names as above, Robot speed 0 */ }
```
`bench_engine.cpp`: process 60 s of stereo vowel at 48 kHz, block 256, per mode; print real-time factor; REQUIRE CPU fraction < 0.02 (Tracking) and < 0.04 (Mix).
- [ ] **Step 2: Run** → FAIL.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** `ctest --test-dir build/linux --output-on-failure` → all PASS, bench prints within budget.
- [ ] **Step 5: Commit** `feat(perde): real-time engine, presets and benchmarks`

---

### Task 8: Offline renderer, real vocals, tuning report

**Files:**
- Create: `perde/tools/wav/WavIO.{h,cpp}`, `perde/tools/render/main.cpp`, `perde/scripts/fetch_test_vocals.py`, `perde/scripts/analyze_vocals.py`, `perde/docs/test-report.md`
- Test: `perde/tests/test_wavio.cpp`

**Interfaces:**
- Produces: `bool readWav(const std::string& path, std::vector<std::vector<float>>& channels, double& sr); bool writeWav(const std::string& path, const std::vector<std::vector<float>>& channels, double sr); /* 32-bit float */` (reads PCM 16/24/32 and float 32).
- CLI: `perde-render IN.wav OUT.wav [--preset NAME] [--key C..B] [--scale NAME] [--speed ms] [--transition ms] [--humanize 0..1] [--amount 0..1] [--voice soprano|alto|tenor|lowmale|instrument] [--mode tracking|mix] [--formant on|off] [--ref Hz] [--block N]`; output is latency-compensated (first `latencySamples()` dropped, tail flushed).

- [ ] **Step 1: Failing WavIO round-trip test** (16-bit, 24-bit, float, mono/stereo) → FAIL → implement → PASS.
- [ ] **Step 2: Build `perde-render`;** run on a synthetic vowel; `analyze_vocals.py` confirms output f0 on target.
- [ ] **Step 3: Fetch real dry vocals** — `fetch_test_vocals.py` (pip `yt-dlp`): YouTube search with the Creative-Commons filter for dry/acapella vocal stems, keep only items whose metadata licence is Creative Commons; fallback: a few files of VocalSet (Zenodo, CC BY 4.0) via HTTP range reads (`remotezip`). Target ≥ 4 clips covering low male, high male, female, breathy/fast passages, 48 kHz mono WAV in `testdata/`, sources in `testdata/SOURCES.md`.
- [ ] **Step 4: Independent analysis** — `analyze_vocals.py IN OUT --key --scale` (pip `librosa numpy matplotlib`): pYIN on input and output; reports octave glitches (voiced frames where |out − in| > 6 semitones), % output voiced frames within ±15 cents of an allowed note, click count (same rule as `countClicks`), RMS difference; saves a pitch plot + spectrogram PNG per clip.
- [ ] **Step 5: Render every clip with all 4 presets in both modes and tune** until: octave glitches = 0 on every clip; Robot ≥ 90 % of voiced frames within ±15 cents; Doğal keeps visible vibrato in the plot; clicks = 0; |RMS difference| < 0.5 dB. Inspect the PNGs for warble on consonants/breaths. Any constant change re-runs the full ctest suite.
- [ ] **Step 6: Write `docs/test-report.md`** (tables of every metric from Tasks 3–8 with measured numbers).
- [ ] **Step 7: Commit** `feat(perde): offline renderer and real-vocal verification`

---

### Task 9: JUCE plugin processor (Linux VST3 + Standalone)

**Files:**
- Create: `perde/plugin/CMakeLists.txt`, `perde/plugin/Source/Parameters.{h,cpp}`, `perde/plugin/Source/PluginProcessor.{h,cpp}`, `perde/scripts/run_pluginval.sh`
- Test: `perde/tests/test_plugin.cpp` (links the plugin's shared code)

**Interfaces:**
- Consumes: `Engine`, `EngineParams`, `factoryPresets()`.
- Produces:
  - Parameter IDs: `key`, `scale`, `disable_0` … `disable_11`, `speed`, `transition`, `humanize`, `amount`, `formant`, `voice`, `mode`, `reference`, `midiMode`. Defaults = "Doğal".
  - `EngineParams toEngineParams(const juce::AudioProcessorValueTreeState&);`
  - `class PerdeAudioProcessor : public juce::AudioProcessor` with `apvts`, `Engine& engine()`; buses mono→mono and stereo→stereo; `acceptsMidi() == true`; programs = factory presets; state = APVTS XML; latency set in `prepareToPlay` and, after a voice/mode change, from a 30 Hz message-thread timer that compares `engine.latencySamples()` with the reported value.

`juce_add_plugin`: FORMATS VST3 Standalone, `VST3_AUTO_MANIFEST FALSE` when cross-compiling, `JUCE_WEB_BROWSER=0`, `JUCE_USE_CURL=0`, `JUCE_VST3_CAN_REPLACE_VST2=0`, `NEEDS_MIDI_INPUT TRUE`, `IS_SYNTH FALSE`.

- [ ] **Step 1: Failing tests** — state round-trip restores every parameter; `toEngineParams` maps each parameter (incl. disable bits); after `prepareToPlay(48000, 512)` reported latency == `engine().latencySamples()`; changing `voice` updates reported latency within 100 ms of message-loop time; random-block processing finite; `getNumPrograms() == 4` and `setCurrentProgram(3)` sets speed 0.
- [ ] **Step 2: Run** → FAIL → **implement** → PASS.
- [ ] **Step 3: pluginval** — `run_pluginval.sh` downloads pluginval (Linux) and runs `xvfb-run pluginval --strictness-level 10 --validate build/linux/.../Perde.vst3`. Expected: "SUCCESS".
- [ ] **Step 4: Commit** `feat(perde): JUCE plugin processor, parameters and presets`

---

### Task 10: Editor UI

**Files:**
- Create: `perde/plugin/Source/PluginEditor.{h,cpp}`, `perde/plugin/Source/ui/PerdeLookAndFeel.{h,cpp}`, `perde/plugin/Source/ui/PitchGraph.{h,cpp}`, `perde/plugin/Source/ui/NoteKeyboard.{h,cpp}`, `perde/tools/screenshot/main.cpp`
- Evidence: `perde/docs/screenshots/editor.png`, `editor-small.png`

**Interfaces:**
- Consumes: `PerdeAudioProcessor::apvts`, `Engine::popTelemetry`.
- Produces: `PerdeAudioProcessorEditor` (default 900×520, resizable 720×416 – 1440×832, fixed aspect), `PitchGraph::push(const Telemetry&)` (5 s scroll, input grey, output accent, note grid lines for allowed notes), `NoteKeyboard` (12 keys bound to `disable_*`; notes outside the current scale drawn dim and not clickable), header combos (preset, voice, mode), key/scale combos, 4 rotary knobs, formant toggle, A4 slider, MIDI mode combo, readout (detected note, ±50 cent meter, target note). Layout per spec §6.7, dark theme, original look.

- [ ] **Step 1: Build the screenshot tool** — headless GUI app that creates the processor + editor, feeds 5 s of synthetic telemetry (vibrato around A3, a note change), and writes PNG snapshots at both sizes (`xvfb-run`).
- [ ] **Step 2: Implement the editor**; view both PNGs; fix overlap, clipping, unreadable text.
- [ ] **Step 3: pluginval again with GUI tests** → SUCCESS.
- [ ] **Step 4: Commit** `feat(perde): editor UI` with screenshots.

---

### Task 11: Windows cross-build and Wine verification

**Files:**
- Create: `perde/cmake/toolchain-windows-clangcl.cmake`, `perde/scripts/setup_xwin.sh`, `perde/scripts/build_windows.sh`, `perde/tools/winsmoke/main.cpp`

**Interfaces:**
- Produces: `build/windows/` containing `Perde.vst3/Contents/x86_64-win/Perde.vst3`, `Perde.exe`, `perde_core_tests.exe`, `perde-winsmoke.exe`.
- `perde-winsmoke PLUGIN.vst3 IN.wav OUT.wav --preset NAME` — JUCE console host (`JUCE_PLUGINHOST_VST3=1`) that loads the VST3, sets the preset, processes in 512-sample blocks, writes output compensated by the reported latency.

- [ ] **Step 1: Toolchain** — `setup_xwin.sh` fetches the xwin release binary and runs `xwin --accept-license splat --output /opt/xwin`; the toolchain file sets `CMAKE_SYSTEM_NAME Windows`, `clang-cl-18`, `lld-link`, `llvm-rc`, `llvm-lib`, `/imsvc` + `/libpath` for xwin, `CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded`. JUCE's `juceaide` is built for the host (JUCE handles cross builds; if it does not, build juceaide natively and pass `JUCE_TOOL_INSTALL_DIR`).
- [ ] **Step 2: Build** `build_windows.sh` → all four binaries exist; `llvm-readobj --coff-imports` shows no `VCRUNTIME*.dll`/`MSVCP*.dll` imports.
- [ ] **Step 3: Wine** — apt-install `wine64`; `wine perde_core_tests.exe` → all tests pass.
- [ ] **Step 4: Smoke** — `wine perde-winsmoke.exe Perde.vst3 vowel.wav out.wav --preset Robot`; compare with Linux `perde-render` output: same f0 within 1 cent on the steady part, RMS within 0.1 dB.
- [ ] **Step 5: pluginval for Windows under Wine** (best effort): record the result verbatim in `test-report.md`, whether it runs or not.
- [ ] **Step 6: Commit** `build(perde): Windows cross-build and Wine verification`

---

### Task 12: Packaging and hand-off

**Files:**
- Create: `perde/docs/KURULUM.md`, `perde/.github/workflows/windows.yml`, `perde/scripts/package.sh`
- Modify: `perde/docs/test-report.md`

- [ ] **Step 1: `KURULUM.md` (Turkish)** — copy the `Perde.vst3` folder to `C:\Program Files\Common Files\VST3`; FL Studio: Options → Manage plugins → Find installed plugins (rescan), mark Perde as favourite; insert on the vocal mixer track before reverb/delay; choose Voice, Key, Scale; Kayıt (Tracking) mode while recording, Miks (Mix) mode for mixing; how to send MIDI from the FL piano roll to the effect; what each knob does; the four presets; the measured latencies per voice type.
- [ ] **Step 2: GitHub Actions workflow** — `windows-latest`, MSVC, configure + build + ctest + pluginval; header comment says it is untested and meant for a future owner repository.
- [ ] **Step 3: `package.sh`** → `dist/Perde-1.0.0-Windows-x64.zip` (Perde.vst3 folder, Perde.exe, KURULUM.md) and `dist/Perde-1.0.0-source.zip` (`git archive` of `perde/`). Unzip both into a temp dir and check the expected files are present.
- [ ] **Step 4: Final full run** — Linux ctest, bench, pluginval, Wine tests; update `test-report.md` with final numbers.
- [ ] **Step 5: Commit** `chore(perde): v1.0.0 packaging and Turkish install guide`; try `git push` once and report the result; send both zips to the owner.
