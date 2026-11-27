#pragma once
// Musical scales and note quantisation.
#include <cstdint>

namespace perde {

enum class ScaleType {
    Chromatic, Major, NaturalMinor, HarmonicMinor, MelodicMinor, MajorPentatonic, MinorPentatonic,
    Blues, Dorian, Phrygian, Lydian, Mixolydian, Locrian, PhrygianDominant, Count
};

/** Bit i set = pitch class i (0 = C) belongs to the scale rooted at `key` (0..11). */
uint16_t scaleMask(int key, ScaleType s);

/** Human-readable English name of a scale. */
const char* scaleName(ScaleType s);

/**
 * Nearest allowed MIDI note to fractional `midi`. Ties go to the lower note.
 * When `current` >= 0, switching away from it requires the input to be
 * `hysteresisSemitones` beyond the midpoint between `current` and the new note.
 * Returns -1 when `mask` is empty.
 */
int quantize(float midi, uint16_t mask, int current, float hysteresisSemitones);

} // namespace perde
