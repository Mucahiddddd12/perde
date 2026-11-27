#pragma once
// Minimal WAV reader/writer for the command-line tools and tests (no JUCE).
#include <string>
#include <vector>

namespace perde {

/** Reads PCM 16/24/32-bit and IEEE float 32/64-bit WAV (incl. WAVE_FORMAT_EXTENSIBLE). */
bool readWav(const std::string& path, std::vector<std::vector<float>>& channels, double& sampleRate);

/** Writes 32-bit float WAV. */
bool writeWav(const std::string& path, const std::vector<std::vector<float>>& channels, double sampleRate);

/** Writes PCM WAV with the given bit depth (16, 24 or 32); used by tests. */
bool writeWavPcm(const std::string& path, const std::vector<std::vector<float>>& channels, double sampleRate, int bits);

} // namespace perde
