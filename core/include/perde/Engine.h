#pragma once
// Real-time pitch-correction engine: detector -> note logic -> pitch marks -> PSOLA, per channel.
#include <perde/AudioRing.h>
#include <perde/NoteLogic.h>
#include <perde/PitchDetector.h>
#include <perde/PitchMarker.h>
#include <perde/PitchTrack.h>
#include <perde/PsolaShifter.h>
#include <perde/SpscFifo.h>
#include <perde/Types.h>

#include <memory>
#include <vector>

namespace perde {

struct EngineParams {
    NoteLogicParams notes;
    VoiceType voice = VoiceType::Alto;
    QualityMode mode = QualityMode::Mix;
    bool formantPreserve = true;   ///< Mix only; Tracking resamples each period
};

struct Telemetry {
    float inputMidi = 0, targetMidi = 0, outputMidi = 0, confidence = 0;
    bool voiced = false;
};

class Engine {
public:
    Engine();
    ~Engine();
    /** Allocates everything for the worst case (any voice/mode). Not real-time safe. */
    void prepare(double sampleRate, int maxBlock, int numChannels);
    /** Clears all state (e.g. transport jump). Real-time safe. */
    void reset();
    /** Real-time safe. A voice or mode change re-derives latency, resets and fades in over 10 ms. */
    void setParams(const EngineParams& p);
    const EngineParams& params() const { return current; }
    /** Total input-to-output delay in samples for the current voice and mode. */
    int latencySamples() const { return latency; }
    void noteOn(int midiNote) { notes.noteOn(midiNote); }
    void noteOff(int midiNote) { notes.noteOff(midiNote); }
    void allNotesOff() { notes.allNotesOff(); }
    /** Processes n samples per channel; in == out is allowed. Real-time safe. */
    void process(const float* const* in, float* const* out, int numCh, int n);
    /** GUI thread: next analysis frame, if any. */
    bool popTelemetry(Telemetry& t) { return telemetry.pop(t); }

    /** Latency formula used by the engine (exposed for hosts and tests). */
    static int latencyFor(double sampleRate, VoiceType v, QualityMode m);

private:
    struct Correction { int64_t center; float ratio; bool voiced; int64_t emittedAt; };
    void configure();
    int activeLatency() const { return activeL; }
    void processChunk(const float* const* in, float* const* out, int numCh, int n);
    static float ratioThunk(const void* ctx, int64_t pos, int64_t availableEnd);
    float ratioAt(int64_t pos, int64_t availableEnd) const;
    bool voicedAt(int64_t pos, int64_t availableEnd) const;
    int eligibleCount(int64_t availableEnd) const;
    const Correction& corr(int i) const { return corrections[static_cast<size_t>((corrHead + i) % corrCap)]; }

    double sr = 48000;
    int maxBlock = 512, channels = 2;
    EngineParams current;
    bool configured = false;
    int latency = 0;
    int hop = 72;

    PitchDetector detector;
    PitchTrack track;
    PitchMarker marker;
    PsolaShifter shifter;
    NoteLogic notes;
    AudioRing mono;
    std::vector<AudioRing> rings;
    std::vector<float> monoBuf;
    std::vector<PitchEstimate> estBuf;
    std::vector<std::vector<float>> wetBuf;
    std::vector<float*> wetPtr;
    std::vector<const AudioRing*> ringPtr;

    std::vector<Correction> corrections;
    int corrCap = 1, corrHead = 0, corrCount = 0;

    int64_t inPos = 0;          // absolute index of the next input sample
    double wetGain = 0;         // smoothed voiced flag (dry <-> wet)
    double fade = 1;            // output fade for voice/mode switches
    bool pendingConfig = false;
    EngineParams pending;
    int activeL = 0;            // latency of the running configuration
    std::unique_ptr<SpscFifo<Telemetry, 2048>> telemetryPtr;
    SpscFifo<Telemetry, 2048>& telemetry;
};

/** A factory preset. */
struct Preset {
    const char* name;   ///< UTF-8
    EngineParams params;
};

/** "Doğal", "Hafif Dokunuş", "Pop Sıkı", "Robot". */
const std::vector<Preset>& factoryPresets();

} // namespace perde
