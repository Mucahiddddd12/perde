#pragma once
// YIN-family monophonic pitch detector with voicing decision and octave guard.
#include <perde/AudioRing.h>
#include <perde/Types.h>

#include <vector>

namespace perde {

class PitchDetector {
public:
    /** Allocates all buffers. Not real-time safe. */
    void prepare(double sampleRate, VoiceRange range, QualityMode mode);
    /** Clears all state; the next sample pushed is absolute index 0. */
    void reset();
    /** Full-rate samples between estimates. */
    int hop() const { return hopFull; }
    /** The hop prepare() will choose for a sample rate. */
    static int hopFor(double sampleRate) {
        const int d = sampleRate >= 32000.0 ? static_cast<int>(sampleRate / 16000.0) : 1;
        return 24 * (d < 1 ? 1 : d);
    }
    /** Full-rate samples of history one estimate looks at (upper bound). */
    int analysisSpan() const { return spanFull; }
    /**
     * Feeds n full-rate mono samples. Writes one estimate per completed hop to `out`
     * (at most maxOut) and returns how many were written. Real-time safe.
     */
    int process(const float* mono, int n, PitchEstimate* out, int maxOut);

private:
    void analyse(PitchEstimate& e);

    double sr = 48000, srD = 16000;
    int decim = 3, hopD = 24, hopFull = 72, spanFull = 0;
    int tauMin = 2, tauMax = 100, window = 100;
    VoiceRange range{110, 900};
    QualityMode mode = QualityMode::Mix;

    std::vector<float> fir;        // decimation low-pass taps
    std::vector<float> firHist;    // last fir.size() full-rate samples (linear, doubled)
    int firPos = 0;
    int firDelay = 0;              // full-rate group delay
    int decimPhase = 0;
    int64_t fullCount = 0;         // full-rate samples consumed
    int64_t decCount = 0;          // decimated samples produced
    AudioRing dec;                 // decimated history
    int sinceHop = 0;

    std::vector<float> diff, cmnd, seg;
    std::vector<double> dAcc;      // running difference function d(tau) over the current window
    bool accValid = false;
    int hopsSinceFull = 0;
    // tracking state
    bool voiced = false;
    float trackedTau = 0;          // decimated period of the last accepted estimate
    int octaveHold = 0, holdHops = 27;
    float pendingTau = 0;
    PitchEstimate hist[3];
    int histCount = 0;
};

} // namespace perde
