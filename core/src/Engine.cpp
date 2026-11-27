#include <perde/Engine.h>

#include <algorithm>
#include <cmath>

#if defined(__SSE__) || defined(__x86_64__) || defined(_M_X64) || defined(_M_IX86)
#include <xmmintrin.h>
namespace {
struct DenormalGuard {
    unsigned int old;
    DenormalGuard() : old(_mm_getcsr()) { _mm_setcsr(old | 0x8040u); } // FTZ | DAZ
    ~DenormalGuard() { _mm_setcsr(old); }
};
} // namespace
#else
namespace { struct DenormalGuard {}; }
#endif

namespace perde {
namespace {
int64_t floorDiv(int64_t a, int64_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
constexpr double kWetRampSec = 0.005;
constexpr double kFadeSec = 0.010;
} // namespace

Engine::Engine() : telemetryPtr(new SpscFifo<Telemetry, 2048>()), telemetry(*telemetryPtr) {}
Engine::~Engine() = default;

int Engine::latencyFor(double sampleRate, VoiceType v, QualityMode m) {
    const float maxPer = static_cast<float>(sampleRate / voiceRange(v).minHz);
    return PsolaShifter::requiredLatency(m, maxPer, PitchDetector::hopFor(sampleRate));
}

void Engine::prepare(double sampleRate, int maxBlockSize, int numChannels) {
    sr = sampleRate;
    maxBlock = std::max(1, maxBlockSize);
    channels = std::max(1, numChannels);
    hop = PitchDetector::hopFor(sr);
    // Size everything for the worst case so later voice/mode changes never allocate.
    const VoiceType worst = VoiceType::Instrument;
    const float worstPer = static_cast<float>(sr / voiceRange(worst).minHz);
    const int worstL = latencyFor(sr, worst, QualityMode::Mix);
    const int cap = worstL + static_cast<int>(6 * worstPer) + hop + 8192;
    mono.prepare(cap);
    rings.assign(static_cast<size_t>(channels), AudioRing{});
    for (auto& r : rings) r.prepare(cap);
    ringPtr.assign(static_cast<size_t>(channels), nullptr);
    for (int c = 0; c < channels; ++c) ringPtr[static_cast<size_t>(c)] = &rings[static_cast<size_t>(c)];
    monoBuf.assign(static_cast<size_t>(hop), 0.0f);
    estBuf.assign(16, PitchEstimate{});
    wetBuf.assign(static_cast<size_t>(channels), std::vector<float>(static_cast<size_t>(hop), 0.0f));
    wetPtr.assign(static_cast<size_t>(channels), nullptr);
    for (int c = 0; c < channels; ++c) wetPtr[static_cast<size_t>(c)] = wetBuf[static_cast<size_t>(c)].data();
    corrCap = 4096;
    corrections.assign(static_cast<size_t>(corrCap), Correction{});
    detector.prepare(sr, voiceRange(worst), QualityMode::Mix);
    track.prepare(4096, sr);
    marker.prepare(sr, voiceRange(worst), QualityMode::Mix);
    shifter.prepare(sr, worstPer, channels, hop);
    configured = false;
    configure();
    configured = true;
    pendingConfig = false;
    fade = 1.0;
}

void Engine::configure() {
    const VoiceRange vr = voiceRange(current.voice);
    const float maxPer = static_cast<float>(sr / vr.minHz);
    detector.prepare(sr, vr, current.mode);       // fits the worst-case buffers: no allocation
    marker.prepare(sr, vr, current.mode);
    shifter.prepare(sr, maxPer, channels, hop);
    shifter.setMode(current.mode);
    shifter.setFormantPreserve(current.formantPreserve);
    notes.prepare(static_cast<double>(hop) / sr);
    notes.setParams(current.notes);
    latency = PsolaShifter::requiredLatency(current.mode, maxPer, hop);
    activeL = latency;
    reset();
}

void Engine::reset() {
    detector.reset();
    track.reset();
    marker.reset();
    shifter.reset(0, activeL);
    notes.reset();
    mono.reset(0);
    for (auto& r : rings) r.reset(0);
    corrHead = 0;
    corrCount = 0;
    inPos = 0;
    wetGain = 0;
}

void Engine::setParams(const EngineParams& p) {
    const bool structural = p.voice != current.voice || p.mode != current.mode;
    if (structural) {
        // Report the new latency at once; the switch itself happens after a short fade-out in process().
        pending = p;
        pendingConfig = true;
        latency = latencyFor(sr, p.voice, p.mode);
        return;
    }
    if (pendingConfig) { pending = p; return; }
    current = p;
    notes.setParams(p.notes);
    shifter.setFormantPreserve(p.formantPreserve);
}

int Engine::eligibleCount(int64_t availableEnd) const {
    int lo = 0, hi = corrCount;
    while (lo < hi) {
        const int mid = (lo + hi) / 2;
        if (corr(mid).emittedAt <= availableEnd) lo = mid + 1; else hi = mid;
    }
    return lo;
}

float Engine::ratioAt(int64_t pos, int64_t availableEnd) const {
    const int k = eligibleCount(availableEnd);
    if (k == 0) return 1.0f;
    int lo = 0, hi = k - 1, i = -1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        if (corr(mid).center <= pos) { i = mid; lo = mid + 1; } else hi = mid - 1;
    }
    auto val = [](const Correction& c) { return c.voiced ? c.ratio : 1.0f; };
    if (i < 0) return val(corr(0));
    if (i == k - 1) return val(corr(i));
    const Correction& a = corr(i);
    const Correction& b = corr(i + 1);
    if (a.voiced && b.voiced) {
        const double span = static_cast<double>(b.center - a.center);
        const double t = span > 0 ? (pos - a.center) / span : 0.0;
        return static_cast<float>(a.ratio + (b.ratio - a.ratio) * t);
    }
    return (pos - a.center) <= (b.center - pos) ? val(a) : val(b);
}

bool Engine::voicedAt(int64_t pos, int64_t availableEnd) const {
    const int k = eligibleCount(availableEnd);
    if (k == 0) return false;
    int lo = 0, hi = k - 1, i = -1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        if (corr(mid).center <= pos) { i = mid; lo = mid + 1; } else hi = mid - 1;
    }
    if (i < 0) return corr(0).voiced;
    if (i == k - 1) return corr(i).voiced;
    return (pos - corr(i).center) <= (corr(i + 1).center - pos) ? corr(i).voiced : corr(i + 1).voiced;
}

float Engine::ratioThunk(const void* ctx, int64_t pos, int64_t availableEnd) {
    return static_cast<const Engine*>(ctx)->ratioAt(pos, availableEnd);
}

void Engine::process(const float* const* in, float* const* out, int numCh, int n) {
    if (n <= 0 || numCh <= 0) return;
    DenormalGuard guard;
    numCh = std::min(numCh, channels);
    int done = 0;
    while (done < n) {
        const int toBoundary = hop - static_cast<int>(inPos % hop);
        const int m = std::min(n - done, toBoundary);
        const float* ip[64];
        float* op[64];
        const int nc = std::min(numCh, 64);
        for (int c = 0; c < nc; ++c) { ip[c] = in[c] + done; op[c] = out[c] + done; }
        processChunk(ip, op, nc, m);
        done += m;
    }
}

void Engine::processChunk(const float* const* in, float* const* out, int numCh, int n) {
    // 1. input -> rings (sanitised), mono analysis signal
    for (int i = 0; i < n; ++i) {
        float sum = 0.0f;
        for (int c = 0; c < numCh; ++c) {
            float x = in[c][i];
            if (!std::isfinite(x)) x = 0.0f;
            rings[static_cast<size_t>(c)].push(x);
            sum += x;
        }
        const float mx = sum / static_cast<float>(numCh);
        mono.push(mx);
        monoBuf[static_cast<size_t>(i)] = mx;
    }
    for (int c = numCh; c < channels; ++c) for (int i = 0; i < n; ++i) rings[static_cast<size_t>(c)].push(0.0f);

    // 2. analysis (estimates are emitted exactly at hop boundaries)
    const int k = detector.process(monoBuf.data(), n, estBuf.data(), static_cast<int>(estBuf.size()));
    for (int e = 0; e < k; ++e) {
        const PitchEstimate& est = estBuf[static_cast<size_t>(e)];
        track.push(est);
        const NoteResult r = notes.step(est);
        const Correction cr{est.center, r.ratio, r.voiced, mono.end()};
        if (corrCount < corrCap) {
            corrections[static_cast<size_t>((corrHead + corrCount) % corrCap)] = cr;
            ++corrCount;
        } else {
            corrections[static_cast<size_t>(corrHead)] = cr;
            corrHead = (corrHead + 1) % corrCap;
        }
        telemetry.push(Telemetry{r.inputMidi, r.targetMidi, r.outputMidi, est.confidence, r.voiced});
    }
    if (mono.end() % hop == 0) marker.update(mono, track);

    // 3. synthesis
    shifter.render(ringPtr.data(), numCh, marker, &Engine::ratioThunk, this, wetPtr.data(), n);

    // 4. dry/wet by voicing, fades
    const double aWet = 1.0 - std::exp(-1.0 / (kWetRampSec * sr));
    const double fadeStep = 1.0 / (kFadeSec * sr);
    const int L = activeLatency();
    for (int i = 0; i < n; ++i) {
        const int64_t o = inPos + i;
        const int64_t limit = floorDiv(o, hop) * hop;
        const double target = voicedAt(o - L, limit) ? 1.0 : 0.0;
        wetGain += (target - wetGain) * aWet;
        if (pendingConfig) fade = std::max(0.0, fade - fadeStep);
        else if (fade < 1.0) fade = std::min(1.0, fade + fadeStep);
        for (int c = 0; c < numCh; ++c) {
            const float dry = rings[static_cast<size_t>(c)].at(o - L);
            const float wet = wetBuf[static_cast<size_t>(c)][static_cast<size_t>(i)];
            out[c][i] = static_cast<float>((dry + (wet - dry) * wetGain) * fade);
        }
    }
    inPos += n;

    if (pendingConfig && fade <= 0.0) {
        current = pending;
        pendingConfig = false;
        configure();   // resets state; output fades back in from silence
    }
}

const std::vector<Preset>& factoryPresets() {
    static const std::vector<Preset> presets = [] {
        auto make = [](const char* name, float speed, float transition, float humanize, float amount) {
            Preset p{name, EngineParams{}};
            p.params.notes.speedMs = speed;
            p.params.notes.transitionMs = transition;
            p.params.notes.humanize = humanize;
            p.params.notes.amount = amount;
            return p;
        };
        return std::vector<Preset>{
            make("Do\xC4\x9F" "al", 60.0f, 40.0f, 0.30f, 1.0f),
            make("Hafif Dokunu\xC5\x9F", 150.0f, 80.0f, 0.50f, 0.70f),
            make("Pop S\xC4\xB1k\xC4\xB1", 15.0f, 20.0f, 0.15f, 1.0f),
            make("Robot", 0.0f, 0.0f, 0.0f, 1.0f),
        };
    }();
    return presets;
}

} // namespace perde
