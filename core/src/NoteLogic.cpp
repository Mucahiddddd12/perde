#include <perde/NoteLogic.h>

#include <algorithm>
#include <cmath>

namespace perde {
namespace {
constexpr float kHysteresis = 0.18f;      // semitones beyond the midpoint before switching notes
constexpr float kFarPast = 0.45f;         // this far past the midpoint, a switch is immediate (a sung step)
constexpr double kDropoutSeconds = 0.030; // unvoiced time that ends a note
constexpr float kCentreMs = 50.0f;        // vibrato-centre smoothing; a nearer switch waits for the centre
                                          // (keeps vibrato up to about +-0.75 semitone on one note)
constexpr float kHumanizeMaxMs = 250.0f;  // extra retune time on fully sustained notes
constexpr double kHumanizeStart = 0.15, kHumanizeRamp = 0.5; // seconds
} // namespace

void NoteLogic::prepare(double hopSeconds) {
    hop = hopSeconds > 0 ? hopSeconds : 0.0015;
    reset();
}

void NoteLogic::reset() {
    currentNote = -1;
    glide = 0;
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
        // Short dropouts inside a note keep the state; only a real pause starts the next note afresh.
        unvoicedSeconds += hop;
        if (unvoicedSeconds > kDropoutSeconds) reset();
        r.voiced = false;
        r.ratio = 1.0f;
        return r;
    }
    unvoicedSeconds = 0.0;
    const float ref = std::clamp(params.referenceHz, 400.0f, 480.0f);
    const float in = 69.0f + 12.0f * std::log2(e.hz / ref);
    r.inputMidi = in;
    r.voiced = true;

    // Octave re-referencing: an input step of a whole number of octaves (within a semitone) on a held
    // note is a detector octave flip or a sung octave leap. Either way the pitch class is unchanged, so
    // the note moves with it: correction (target - input) is octave-invariant and nothing glides.
    if (wasVoiced && currentNote >= 0) {
        const float step = in - lastIn;
        const int octaves = static_cast<int>(std::lround(step / 12.0f));
        if (octaves != 0 && std::fabs(step - 12.0f * static_cast<float>(octaves)) < 1.0f) {
            const int moved = currentNote + 12 * octaves;
            if (moved >= 0 && moved <= 127) { currentNote = moved; centre += 12.0f * static_cast<float>(octaves); }
        }
    }
    centre = (wasVoiced && currentNote >= 0) ? centre + (in - centre) * alpha(kCentreMs) : in;
    lastIn = in;

    const uint16_t mask = allowedMask();
    // Decide on the instantaneous pitch (no lag on leaps); the hysteresis keeps vibrato on one note.
    // A switch just past the midpoint must also be where the vibrato centre is heading, so a wide
    // vibrato swinging toward a semitone neighbour stays on its note; a clear step switches at once.
    int note = quantize(in, mask, currentNote, kHysteresis);
    if (note >= 0 && currentNote >= 0 && wasVoiced && note != currentNote &&
        quantize(in, mask, currentNote, kFarPast) == currentNote && quantize(centre, mask, currentNote, 0.0f) != note)
        note = currentNote;
    if (note < 0) {             // nothing allowed: pass through
        r.targetMidi = r.outputMidi = in;
        r.ratio = 1.0f;
        wasVoiced = true;
        return r;
    }

    const bool onset = !wasVoiced || currentNote < 0;
    const bool switched = !onset && note != currentNote;
    if (onset) {                                   // onset: no glide, no correction yet
        correction = 0.0f;
        glide = 0.0f;
        heldSeconds = 0.0;
    } else if (switched) {
        heldSeconds = 0.0;
    }

    const double sustain = std::clamp((heldSeconds - kHumanizeStart) / kHumanizeRamp, 0.0, 1.0);
    const float tau = std::max(0.0f, params.speedMs) + std::clamp(params.humanize, 0.0f, 1.0f) * kHumanizeMaxMs * static_cast<float>(sustain);
    // The correction always aims at the chosen note itself, so the singer's own leaps are never dragged
    // back toward the previous note. Note Transition only softens the step a note switch puts into the
    // correction (the hard-tune jump between notes): that step is absorbed by `glide`, which decays.
    auto follow = [&](float target) {
        const float desired = target - in;
        return tau <= 0.0f ? desired : correction + (desired - correction) * alpha(tau);
    };
    const float next = follow(static_cast<float>(note));
    if (switched && params.transitionMs > 0.0f) glide -= next - follow(static_cast<float>(currentNote));
    correction = next;
    glide *= 1.0f - alpha(params.transitionMs);
    currentNote = note;
    wasVoiced = true;
    heldSeconds += hop;

    const float amount = std::clamp(params.amount, 0.0f, 1.0f);
    r.targetMidi = static_cast<float>(note);
    r.outputMidi = in + amount * (correction + glide);
    r.ratio = std::clamp(std::exp2((r.outputMidi - in) / 12.0f), 0.5f, 2.0f);
    return r;
}

} // namespace perde
