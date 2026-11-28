#pragma once
// Decides the target pitch and the correction ratio, one step per pitch estimate.
#include <perde/Scale.h>
#include <perde/Types.h>

#include <bitset>
#include <cstdint>

namespace perde {

struct NoteLogicParams {
    int key = 0;                          ///< 0 = C .. 11 = B
    ScaleType scale = ScaleType::Major;
    uint16_t disabledMask = 0;            ///< pitch classes the user switched off
    float speedMs = 60.0f;                ///< retune speed, 0 = instant (hard tune)
    float transitionMs = 40.0f;           ///< glide time of the corrected pitch when the target note switches
    float humanize = 0.3f;                ///< 0..1, relaxes correction on sustained notes
    float amount = 1.0f;                  ///< 0..1
    float referenceHz = 440.0f;           ///< A4
    MidiMode midiMode = MidiMode::Off;
};

struct NoteResult {
    float inputMidi = 0, targetMidi = 0, outputMidi = 0;
    float ratio = 1.0f;                   ///< output/input frequency ratio
    bool voiced = false;
};

class NoteLogic {
public:
    /** hopSeconds = time between successive step() calls. */
    void prepare(double hopSeconds);
    void reset();
    void setParams(const NoteLogicParams& p) { params = p; }
    const NoteLogicParams& getParams() const { return params; }
    void noteOn(int midiNote);
    void noteOff(int midiNote);
    void allNotesOff();
    /** Real-time safe. */
    NoteResult step(const PitchEstimate& e);

private:
    uint16_t allowedMask() const;
    float alpha(float tauMs) const;

    NoteLogicParams params;
    double hop = 0.0015;
    std::bitset<128> held;
    int recent[16] = {};
    int recentCount = 0;
    int currentNote = -1;
    float correction = 0, glide = 0;
    float lastIn = 0;                     ///< previous voiced input pitch (MIDI)
    float centre = 0;                     ///< input smoothed over ~a vibrato half-cycle (MIDI)
    double heldSeconds = 0;
    double unvoicedSeconds = 0;
    bool wasVoiced = false;
};

} // namespace perde
