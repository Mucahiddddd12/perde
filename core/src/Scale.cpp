#include <perde/Scale.h>

#include <cmath>
#include <initializer_list>

namespace perde {
namespace {

uint16_t maskFromIntervals(int key, std::initializer_list<int> intervals) {
    uint16_t m = 0;
    const int k = ((key % 12) + 12) % 12;
    for (int i : intervals) m = static_cast<uint16_t>(m | (1u << ((k + i) % 12)));
    return m;
}

bool allowed(uint16_t mask, int note) { return (mask >> (((note % 12) + 12) % 12)) & 1u; }

} // namespace

uint16_t scaleMask(int key, ScaleType s) {
    switch (s) {
        case ScaleType::Chromatic:        return 0xFFF;
        case ScaleType::Major:            return maskFromIntervals(key, {0, 2, 4, 5, 7, 9, 11});
        case ScaleType::NaturalMinor:     return maskFromIntervals(key, {0, 2, 3, 5, 7, 8, 10});
        case ScaleType::HarmonicMinor:    return maskFromIntervals(key, {0, 2, 3, 5, 7, 8, 11});
        case ScaleType::MelodicMinor:     return maskFromIntervals(key, {0, 2, 3, 5, 7, 9, 11});
        case ScaleType::MajorPentatonic:  return maskFromIntervals(key, {0, 2, 4, 7, 9});
        case ScaleType::MinorPentatonic:  return maskFromIntervals(key, {0, 3, 5, 7, 10});
        case ScaleType::Blues:            return maskFromIntervals(key, {0, 3, 5, 6, 7, 10});
        case ScaleType::Dorian:           return maskFromIntervals(key, {0, 2, 3, 5, 7, 9, 10});
        case ScaleType::Phrygian:         return maskFromIntervals(key, {0, 1, 3, 5, 7, 8, 10});
        case ScaleType::Lydian:           return maskFromIntervals(key, {0, 2, 4, 6, 7, 9, 11});
        case ScaleType::Mixolydian:       return maskFromIntervals(key, {0, 2, 4, 5, 7, 9, 10});
        case ScaleType::Locrian:          return maskFromIntervals(key, {0, 1, 3, 5, 6, 8, 10});
        case ScaleType::PhrygianDominant: return maskFromIntervals(key, {0, 1, 4, 5, 7, 8, 10});
        case ScaleType::Count:            break;
    }
    return 0xFFF;
}

const char* scaleName(ScaleType s) {
    switch (s) {
        case ScaleType::Chromatic:        return "Chromatic";
        case ScaleType::Major:            return "Major";
        case ScaleType::NaturalMinor:     return "Natural Minor";
        case ScaleType::HarmonicMinor:    return "Harmonic Minor";
        case ScaleType::MelodicMinor:     return "Melodic Minor";
        case ScaleType::MajorPentatonic:  return "Major Pentatonic";
        case ScaleType::MinorPentatonic:  return "Minor Pentatonic";
        case ScaleType::Blues:            return "Blues";
        case ScaleType::Dorian:           return "Dorian";
        case ScaleType::Phrygian:         return "Phrygian";
        case ScaleType::Lydian:           return "Lydian";
        case ScaleType::Mixolydian:       return "Mixolydian";
        case ScaleType::Locrian:          return "Locrian";
        case ScaleType::PhrygianDominant: return "Phrygian Dominant (Hicaz)";
        case ScaleType::Count:            break;
    }
    return "?";
}

int quantize(float midi, uint16_t mask, int current, float hysteresisSemitones) {
    if ((mask & 0xFFF) == 0 || !std::isfinite(midi)) return -1;
    const int lo = static_cast<int>(std::floor(midi)) - 12;
    const int hi = static_cast<int>(std::ceil(midi)) + 12;
    int best = -1;
    float bestDist = 1e9f;
    for (int n = lo; n <= hi; ++n) {
        if (!allowed(mask, n)) continue;
        const float d = std::fabs(midi - static_cast<float>(n));
        if (d < bestDist) { bestDist = d; best = n; } // ascending scan: ties keep the lower note
    }
    if (current >= 0 && allowed(mask, current) && best != current) {
        const float mid = 0.5f * static_cast<float>(current + best);
        const bool crossed = best > current ? midi > mid + hysteresisSemitones
                                            : midi < mid - hysteresisSemitones;
        if (!crossed) return current;
    }
    return best;
}

} // namespace perde
