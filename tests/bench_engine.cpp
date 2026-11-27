// CPU benchmark: 60 s of stereo vocal at 48 kHz, block 256, per mode.
#include <perde/Engine.h>

#include <chrono>
#include <cstdio>
#include <vector>

#include "support/SignalGen.h"

int main() {
    using namespace perde;
    const double sr = 48000;
    test::VowelSpec s = test::steadyVowel(220.0, 10.0);
    s.vibratoHz = 5.5; s.vibratoCents = 50; s.jitter = 0.004; s.shimmer = 0.03;
    const auto x = test::vowel(sr, s);
    int failures = 0;
    for (QualityMode m : {QualityMode::Tracking, QualityMode::Mix}) {
        Engine e;
        e.prepare(sr, 256, 2);
        EngineParams p = factoryPresets()[0].params;
        p.mode = m;
        e.setParams(p);
        std::vector<float> l(256), r(256);
        const auto t0 = std::chrono::steady_clock::now();
        double processed = 0;
        for (int rep = 0; rep < 6; ++rep)
            for (size_t pos = 0; pos + 256 <= x.size(); pos += 256) {
                const float* ip[2] = {x.data() + pos, x.data() + pos};
                float* op[2] = {l.data(), r.data()};
                e.process(ip, op, 2, 256);
                processed += 256;
            }
        const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const double cpu = secs / (processed / sr);
        const double budget = m == QualityMode::Tracking ? 0.02 : 0.04;
        std::printf("%s: %.2f%% of one core (budget %.0f%%)\n", m == QualityMode::Tracking ? "Tracking" : "Mix", cpu * 100, budget * 100);
        if (cpu >= budget) ++failures;
    }
    return failures;
}
