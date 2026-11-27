#pragma once
// Shared value types of the Perde DSP core (no JUCE dependency).
#include <cstdint>

namespace perde {

/** Singer's voice type; narrows the pitch search range. */
enum class VoiceType { Soprano, Alto, Tenor, LowMale, Instrument };

/** Tracking = lowest latency for recording; Mix = highest quality (latency compensated by the host). */
enum class QualityMode { Tracking, Mix };

/** How incoming MIDI notes affect the target. */
enum class MidiMode { Off, Target, Scale };

/** Pitch search range in Hz. */
struct VoiceRange { float minHz, maxHz; };

/** Search range for a voice type: Soprano 150-1100, Alto 110-900, Tenor 80-700, LowMale 55-400, Instrument 40-1500 Hz. */
VoiceRange voiceRange(VoiceType v);

/** One pitch-detector output. hz == 0 when unvoiced. center = absolute full-rate sample index described. */
struct PitchEstimate {
    int64_t center = 0;
    float hz = 0.0f;
    float confidence = 0.0f;
    bool voiced = false;
};

} // namespace perde
