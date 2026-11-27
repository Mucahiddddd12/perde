#pragma once
// Pitch-synchronous overlap-add (TD-PSOLA) pitch shifter, formant preserving.
#include <perde/AudioRing.h>
#include <perde/PitchMarker.h>
#include <perde/Types.h>

#include <cstdint>
#include <vector>

namespace perde {

class PsolaShifter {
public:
    /**
     * Ratio source: output/input frequency ratio at input position `inputPos`, using only
     * information that existed when the input reached `availableEnd` (keeps output block-size independent).
     */
    using RatioFn = float (*)(const void* ctx, int64_t inputPos, int64_t availableEnd);

    /** Allocates accumulators. maxPeriod = longest analysis period (samples); hop = analysis update quantum. */
    void prepare(double sampleRate, float maxPeriod, int maxChannels, int hop);
    /** Latency (samples) this shifter needs between input and output for the given mode. */
    static int requiredLatency(QualityMode m, float maxPeriod, int hop);
    /** Output index `outputStart` is the next sample render() produces; output o reads input near o - latency. */
    void reset(int64_t outputStart, int latency);
    void setMode(QualityMode m) { mode = m; }
    /** Formant preservation applies to Mix; Tracking always resamples each period (formants follow the ratio). */
    void setFormantPreserve(bool on) { formant = on; }
    /**
     * Renders n output samples per channel. Input rings must already hold input up to (next output index + n).
     * Real-time safe.
     */
    void render(const AudioRing* const* in, int numCh, const PitchMarker& marks, RatioFn ratioAt, const void* ctx,
                float* const* out, int n);
    int64_t nextOutput() const { return outPos; }

private:
    struct Grain { int64_t a; float T, Ts, r, k, outLeft, outRight, gain; };  // Mix grain: Hann halves outLeft / outRight
    bool makeGrain(const AudioRing& ref, const PitchMarker& marks, int i, int64_t avail, RatioFn ratioAt,
                   const void* ctx, Grain& g) const;
    void place(const AudioRing* const* in, int numCh, const Grain& g, double s);
    float window(const Grain& g, double u) const;

    double sr = 48000;
    float maxPer = 600;
    int hopQ = 72;
    int latency = 0;
    int maxCh = 2;
    QualityMode mode = QualityMode::Mix;
    bool formant = true;
    std::vector<std::vector<float>> acc;
    std::vector<float> wsum;
    int64_t accMask = 0;
    int64_t outPos = 0;
    double synthPos = 0;
    bool started = false;
    // Tracking: last placed grain (its end, its mark, ratio, span and fade)
    double lastS = 0;
    int64_t lastA = 0;
    float lastR = 1, lastT = 1;
    // output level matching (wet follows the dry level)
    double eIn = 0, eOut = 0, gainNow = 1;
    float lastC = 1;
    float lastHR = 0;   // Mix: right half-length of the previous grain (shared cross-fade)
    void renderTracking(const AudioRing* const* in, int numCh, const PitchMarker& marks, RatioFn ratioAt,
                        const void* ctx, int64_t outEnd);
    double leftEstimate() const;
};

} // namespace perde
