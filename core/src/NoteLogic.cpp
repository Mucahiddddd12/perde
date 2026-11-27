#include <perde/NoteLogic.h>

#include <algorithm>
#include <cmath>

namespace perde {
namespace {
constexpr float kHysteresis = 0.15f;      // semitones beyond the midpoint before switching notes
constexpr float kHumanizeMaxMs = 250.0f;  // extra retune time on fully sustained notes
constexpr double kHumanizeStart = 0.15, kHumanizeRamp = 0.5; // seconds
constexpr float kDecisionTauMs = 25.0f;   // note decisions use the input smoothed by this (tames vibrato)
constexpr float kFastSwitch = 1.1f;       // ...unless the input is this far (semitones) from the current note
} // namespace

void NoteLogic::prepare(double hopSeconds) {
    hop = hopSeconds > 0 ? hopSeconds : 0.0015;
    reset();
}

void NoteLogic::reset() {
    currentNote = -1;
    decisionMidi = 0;
    targetSmooth = 0;
    correction = 0;
    heldSeconds = 0;
    wasVoiced = false;
}

void NoteLogic::noteOn(int n) {
    if (n < 0 || n > 127) return;
    held.set(static_cast<size_t>(n));
    // move to the front of the recency list
    int k = 0;
    for (int i = 0; i < recentCount; ++i) if (recent[i] != n) recent[k++] = recent[i];
    recentCount = std::min(k, 15);
    for (int i = recentCount; i > 0; --i) recent[i] = recent[i - 1];
    recent[0] = n;
    ++recentCount;
}

void NoteLogic::noteOff(int n) {
    if (n < 0 || n > 127) return;
    held.reset(static_cast<size_t>(n));
    int k = 0;
    for (int i = 0; i < recentCount; ++i) if (recent[i] != n) recent[k++] = recent[i];
    recentCount = k;
}

void NoteLogic::allNotesOff() { held.reset(); recentCount = 0; }

uint16_t NoteLogic::allowedMask() const {
    if (params.midiMode == MidiMode::Scale && held.any()) {
        uint16_t m = 0;
        for (int n = 0; n < 128; ++n) if (held.test(static_cast<size_t>(n))) m = static_cast<uint16_t>(m | (1u << (n % 12)));
        return m;
    }
    if (params.midiMode == MidiMode::Target && recentCount > 0) return static_cast<uint16_t>(1u << (recent[0] % 12));
    return static_cast<uint16_t>(scaleMask(params.key, params.scale) & ~params.disabledMask & 0xFFF);
}

float NoteLogic::alpha(float tauMs) const {
    if (tauMs <= 0.0f) return 1.0f;
    return static_cast<float>(1.0 - std::exp(-hop * 1000.0 / tauMs));
}

NoteResult NoteLogic::step(const PitchEstimate& e) {
    NoteResult r;
    if (!e.voiced || !(e.hz > 0.0f) || !std::isfinite(e.hz)) {
        reset();
        r.voiced = false;
        r.ratio = 1.0f;
        return r;
    }
    const float ref = std::clamp(params.referenceHz, 400.0f, 480.0f);
    const float in = 69.0f + 12.0f * std::log2(e.hz / ref);
    r.inputMidi = in;
    r.voiced = true;

    const uint16_t mask = allowedMask();
    // Decide the note on a lightly smoothed pitch so vibrato around a note does not flip the target;
    // a clear jump (> kFastSwitch from the current note) is followed at once.
    if (!wasVoiced || currentNote < 0) decisionMidi = in;
    else decisionMidi += (in - decisionMidi) * alpha(kDecisionTauMs);
    const bool jump = currentNote >= 0 && std::fabs(in - static_cast<float>(currentNote)) > kFastSwitch;
    const int note = quantize(jump ? in : decisionMidi, mask, currentNote, kHysteresis);
    if (note < 0) {             // nothing allowed: pass through
        r.targetMidi = r.outputMidi = in;
        r.ratio = 1.0f;
        wasVoiced = true;
        return r;
    }

    if (!wasVoiced || currentNote < 0) {          // onset: no glide, no correction yet
        targetSmooth = static_cast<float>(note);
        correction = 0.0f;
        heldSeconds = 0.0;
    } else if (note != currentNote) {
        heldSeconds = 0.0;
    }
    currentNote = note;
    wasVoiced = true;

    targetSmooth += (static_cast<float>(note) - targetSmooth) * alpha(params.transitionMs);

    const double sustain = std::clamp((heldSeconds - kHumanizeStart) / kHumanizeRamp, 0.0, 1.0);
    const float tau = std::max(0.0f, params.speedMs) + std::clamp(params.humanize, 0.0f, 1.0f) * kHumanizeMaxMs * static_cast<float>(sustain);
    const float desired = targetSmooth - in;
    if (tau <= 0.0f) correction = desired;
    else correction += (desired - correction) * alpha(tau);
    heldSeconds += hop;

    const float amount = std::clamp(params.amount, 0.0f, 1.0f);
    r.targetMidi = targetSmooth;
    r.outputMidi = in + amount * correction;
    r.ratio = std::clamp(std::exp2((r.outputMidi - in) / 12.0f), 0.5f, 2.0f);
    return r;
}

} // namespace perde
