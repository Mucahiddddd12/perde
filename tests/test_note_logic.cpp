#include <catch2/catch_test_macros.hpp>
#include <perde/NoteLogic.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

#include "support/SignalGen.h"

using namespace perde;

namespace {
constexpr double kHop = 0.0015;
constexpr double kPi = 3.14159265358979323846;

float hzOf(double midi) { return static_cast<float>(440.0 * std::pow(2.0, (midi - 69.0) / 12.0)); }

PitchEstimate voicedAt(double midi) { PitchEstimate e; e.voiced = true; e.hz = hzOf(midi); e.confidence = 1; return e; }

std::vector<NoteResult> run(NoteLogic& nl, double seconds, const std::function<double(double)>& midiAt) {
    std::vector<NoteResult> r;
    for (int i = 0; i * kHop < seconds; ++i) r.push_back(nl.step(voicedAt(midiAt(i * kHop))));
    return r;
}

NoteLogic make(float speed, float transition, float humanize, float amount = 1.0f) {
    NoteLogic nl; nl.prepare(kHop);
    NoteLogicParams p; p.speedMs = speed; p.transitionMs = transition; p.humanize = humanize; p.amount = amount;
    nl.setParams(p);
    return nl;
}

double depth(const std::vector<NoteResult>& r, double from, double to, bool output) {
    double lo = 1e9, hi = -1e9;
    for (size_t i = 0; i < r.size(); ++i) {
        const double t = i * kHop;
        if (t < from || t > to) continue;
        const double v = output ? r[i].outputMidi : r[i].inputMidi;
        lo = std::min(lo, v); hi = std::max(hi, v);
    }
    return hi - lo;
}

double stddev(const std::vector<NoteResult>& r, double from, double to) {
    double s = 0, s2 = 0; int n = 0;
    for (size_t i = 0; i < r.size(); ++i) {
        const double t = i * kHop;
        if (t < from || t > to) continue;
        s += r[i].outputMidi; s2 += double(r[i].outputMidi) * r[i].outputMidi; ++n;
    }
    const double m = s / n;
    return std::sqrt(std::max(0.0, s2 / n - m * m));
}
} // namespace

TEST_CASE("notes: hard tune", "[notes]") {
    auto nl = make(0, 0, 0);
    const auto r = run(nl, 0.2, [](double) { return 57.0 - 0.30; });
    for (const auto& x : r) REQUIRE(std::fabs(x.outputMidi - 57.0f) < 0.001f);
    REQUIRE(std::fabs(r.back().ratio - std::pow(2.0f, 0.30f / 12.0f)) < 1e-4f);
}

TEST_CASE("notes: hard tune flattens vibrato", "[notes]") {
    auto nl = make(0, 0, 0);
    const auto r = run(nl, 1.0, [](double t) { return 57.0 + 0.4 * std::sin(2 * kPi * 5.5 * t); });
    REQUIRE(stddev(r, 0.0, 1.0) < 0.01);
}

TEST_CASE("notes: natural keeps vibrato", "[notes]") {
    auto nl = make(80, 40, 0);
    const auto r = run(nl, 2.0, [](double t) { return 57.0 + 0.4 * std::sin(2 * kPi * 5.5 * t); });
    REQUIRE(depth(r, 1.0, 2.0, true) >= 0.8 * depth(r, 1.0, 2.0, false));
    auto nl2 = make(80, 40, 0);
    const auto s = run(nl2, 0.5, [](double) { return 57.0 - 0.30; });
    for (size_t i = 0; i < s.size(); ++i)
        if (i * kHop >= 0.4) REQUIRE(std::fabs(s[i].outputMidi - 57.0f) < 0.05f);
}

TEST_CASE("notes: transition time", "[notes]") {
    auto nl = make(0, 100, 0);
    const auto r = run(nl, 0.6, [](double t) { return t < 0.2 ? 60.0 : 62.0; });
    double reached = -1;
    for (size_t i = 0; i < r.size(); ++i)
        if (i * kHop > 0.2 && r[i].outputMidi >= 60.0f + 0.632f * 2.0f) { reached = i * kHop - 0.2; break; }
    INFO("reached after " << reached);
    REQUIRE(reached >= 0.090);
    REQUIRE(reached <= 0.110);
}

TEST_CASE("notes: hysteresis holds", "[notes]") {
    auto nl = make(0, 0, 0);
    const auto r = run(nl, 2.0, [](double t) { return 64.5 + 0.1 * std::sin(2 * kPi * 3.0 * t); });
    for (const auto& x : r) REQUIRE(x.targetMidi == r.front().targetMidi);
}

TEST_CASE("notes: disabled notes never targeted", "[notes]") {
    NoteLogic nl; nl.prepare(kHop);
    NoteLogicParams p; p.speedMs = 0; p.transitionMs = 0; p.humanize = 0; p.disabledMask = 1u << 4; // E off
    nl.setParams(p);
    perde::test::Rng rng(42);
    for (int i = 0; i < 10000; ++i) {
        const auto x = nl.step(voicedAt(40.0 + 40.0 * rng.uniform()));
        const int pc = ((int)std::lround(x.targetMidi) % 12 + 12) % 12;
        REQUIRE(pc != 4);
        REQUIRE(((scaleMask(0, ScaleType::Major) >> pc) & 1) == 1);
    }
}

TEST_CASE("notes: amount", "[notes]") {
    auto nl = make(0, 0, 0, 0.5f);
    const auto r = run(nl, 0.2, [](double) { return 57.0 - 0.40; });
    REQUIRE(std::fabs(r.back().outputMidi - (57.0f - 0.20f)) < 0.005f);
}

TEST_CASE("notes: humanize relaxes long notes", "[notes]") {
    auto nl = make(0, 0, 1.0f);
    const auto r = run(nl, 2.0, [](double t) { return 57.0 + 0.4 * std::sin(2 * kPi * 5.5 * t); });
    REQUIRE(depth(r, 1.0, 2.0, true) >= 0.5 * depth(r, 1.0, 2.0, false));
    REQUIRE(stddev(r, 0.0, 0.1) < 0.01);
}

TEST_CASE("notes: midi target and scale", "[notes]") {
    NoteLogic nl; nl.prepare(kHop);
    NoteLogicParams p; p.speedMs = 0; p.transitionMs = 0; p.humanize = 0; p.midiMode = MidiMode::Target;
    nl.setParams(p);
    nl.noteOn(67);
    REQUIRE(nl.step(voicedAt(64.3)).targetMidi == 67.0f);
    nl.allNotesOff();
    p.midiMode = MidiMode::Scale;
    nl.setParams(p);
    nl.noteOn(60); nl.noteOn(64); nl.noteOn(67);
    REQUIRE(nl.step(voicedAt(62.2)).targetMidi == 64.0f);
    nl.allNotesOff();   // falls back to the scale (C major): 62.2 -> D
    REQUIRE(nl.step(voicedAt(62.2)).targetMidi == 62.0f);
}

TEST_CASE("notes: unvoiced and onset", "[notes]") {
    auto nl = make(100, 40, 0);
    PitchEstimate u; u.voiced = false;
    REQUIRE(nl.step(u).ratio == 1.0f);
    const auto first = nl.step(voicedAt(57.3));
    REQUIRE(std::fabs(first.outputMidi - first.inputMidi) < 0.01f);
}

TEST_CASE("notes: key change mid-note glides", "[notes]") {
    NoteLogic nl; nl.prepare(kHop);
    NoteLogicParams p; p.speedMs = 0; p.transitionMs = 50; p.humanize = 0;
    nl.setParams(p);
    float prev = 0;
    for (int i = 0; i < 1000; ++i) {
        if (i == 400) { p.key = 2; nl.setParams(p); }       // C major -> D major
        const auto x = nl.step(voicedAt(60.0));
        if (i > 0) REQUIRE(std::fabs(x.outputMidi - prev) < 0.1f);
        prev = x.outputMidi;
    }
    REQUIRE(std::fabs(prev - 59.0f) < 0.01f);  // C is not in D major; tie B/C# -> B
}

TEST_CASE("notes: a fast sung jump is not dragged back to the old note", "[notes]") {
    // Natural settings: the singer leaps a fourth in 10 ms; the correction must never exceed the
    // distance to the nearest allowed note (found on a real pop vocal: 3-9 semitone drags).
    // (speed, transition): the natural presets, and a fast speed with no transition glide.
    // A transition longer than the speed is a deliberate glide between notes and is tested elsewhere.
    for (auto [speed, transition] : {std::pair{60.0f, 40.0f}, std::pair{150.0f, 80.0f}, std::pair{15.0f, 0.0f}}) {
        auto nl = make(speed, transition, 0.3f);
        const auto r = run(nl, 1.0, [](double t) { return t < 0.5 ? 60.0 : t < 0.51 ? 60.0 + 500.0 * (t - 0.5) : 65.0; });
        for (const auto& x : r) {
            INFO("speed " << speed << " in " << x.inputMidi << " out " << x.outputMidi);
            REQUIRE(std::fabs(x.outputMidi - x.inputMidi) <= 0.7f);
        }
    }
}

TEST_CASE("notes: a detector octave flip moves no correction", "[notes]") {
    // The detector briefly reports the octave below/above a held, slightly flat note. Relative to the
    // input, the correction must not change: no glide, no excursion (output - input stays put).
    for (const float speed : {0.0f, 15.0f, 60.0f})
        for (const float transition : {0.0f, 20.0f, 40.0f}) {
            NoteLogic nl = make(speed, transition, 0.0f);
            const auto r = run(nl, 1.0, [](double t) {
                const double flat = 57.3;                       // 30 cents sharp of A3
                if (t > 0.40 && t < 0.43) return flat - 12.0;   // flip down for 30 ms
                if (t > 0.60 && t < 0.62) return flat + 12.0;   // flip up for 20 ms
                return flat;
            });
            const size_t settle = static_cast<size_t>(0.3 / kHop);
            const float ref = r[settle].outputMidi - r[settle].inputMidi;
            float worst = 0;
            for (size_t i = settle; i < r.size(); ++i) worst = std::max(worst, std::fabs(r[i].outputMidi - r[i].inputMidi - ref));
            INFO("speed " << speed << " transition " << transition << " worst change " << worst << " st");
            REQUIRE(worst < 0.01f);
        }
}

TEST_CASE("notes: a semitone step that lands flat still reaches the new note", "[notes]") {
    // B3 -> C4 sung 25 cents flat (59 -> 59.75): the new note must win within 120 ms.
    auto nl = make(0, 0, 0);
    const auto r = run(nl, 0.8, [](double t) { return t < 0.3 ? 59.0 : 59.75; });
    double reached = -1;
    for (size_t i = 0; i < r.size(); ++i)
        if (i * kHop > 0.3 && r[i].targetMidi == 60.0f) { reached = i * kHop - 0.3; break; }
    INFO("reached after " << reached << " s");
    REQUIRE(reached >= 0.0);
    REQUIRE(reached <= 0.12);
    for (size_t i = static_cast<size_t>(0.45 / kHop); i < r.size(); ++i) REQUIRE(r[i].targetMidi == 60.0f);
}

TEST_CASE("notes: wide vibrato next to a semitone neighbour stays on its note", "[notes]") {
    // E4 with +-70 cent classical vibrato; F4 is a semitone above and in the scale.
    for (const float speed : {0.0f, 15.0f}) {
        auto nl = make(speed, 0, 0);
        const auto r = run(nl, 2.0, [](double t) { return 64.0 + 0.7 * std::sin(2 * kPi * 5.5 * t); });
        int other = 0;
        for (const auto& x : r) if (x.targetMidi != 64.0f) ++other;
        INFO("speed " << speed << " hops off E4: " << other);
        REQUIRE(other == 0);
    }
}

TEST_CASE("notes: a one-frame voicing dropout keeps the correction", "[notes]") {
    // A single unvoiced estimate inside a held note (breath noise, a consonant edge) must not restart
    // the retune from zero; a real pause (> 30 ms) does.
    auto nl = make(60, 40, 0);
    std::vector<NoteResult> r;
    for (int i = 0; i * kHop < 1.0; ++i) {
        PitchEstimate e = voicedAt(57.3);
        if (i == static_cast<int>(0.5 / kHop)) e.voiced = false;
        r.push_back(nl.step(e));
    }
    const size_t gap = static_cast<size_t>(0.5 / kHop);
    const float before = r[gap - 1].outputMidi - r[gap - 1].inputMidi;
    const float after = r[gap + 1].outputMidi - r[gap + 1].inputMidi;
    INFO("correction before " << before << " after " << after);
    REQUIRE(std::fabs(before) > 0.25f);
    REQUIRE(std::fabs(after - before) < 0.02f);
}
