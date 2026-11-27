#pragma once
// Pitch-synchronous analysis marks (one per period), aligned by cross-correlation.
#include <perde/AudioRing.h>
#include <perde/PitchTrack.h>
#include <perde/Types.h>

#include <vector>

namespace perde {

struct Mark {
    int64_t pos = 0;
    float period = 0;   ///< local period in samples
    bool voiced = false;
    int64_t readyAt = 0; ///< input end at which this mark could first be decided (for deterministic use)
};

class PitchMarker {
public:
    /** Allocates the mark ring. Not real-time safe. */
    void prepare(double sampleRate, VoiceRange range, QualityMode mode);
    void reset();
    /** Extends the mark list as far as the available audio allows. Real-time safe. */
    void update(const AudioRing& mono, const PitchTrack& track);
    int count() const { return n; }
    /** i = 0 is the oldest retained mark. */
    const Mark& mark(int i) const { return marks[static_cast<size_t>((head + i) % cap)]; }
    /** Index of the mark nearest to pos, or -1 if none. */
    int nearest(int64_t pos) const;
    /** Newest mark whose grain right edge (Tracking 0.25 T, Mix 1.0 T) lies before availableEnd, or -1. */
    int latestUsable(int64_t availableEnd) const;
    /** How far past a mark audio must exist before the mark can be placed (in periods). */
    float lookaheadPeriods() const { return mode == QualityMode::Tracking ? 0.125f : 0.75f; }
    float grainRightPeriods() const { return mode == QualityMode::Tracking ? 0.25f : 1.0f; }

private:
    void pushMark(const Mark& m);
    double sr = 48000;
    VoiceRange range{110, 900};
    QualityMode mode = QualityMode::Mix;
    float maxPeriod = 437, pseudoPeriod = 240;
    std::vector<Mark> marks{1};
    int cap = 1, head = 0, n = 0;
};

} // namespace perde
