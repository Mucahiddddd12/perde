#pragma once
// Measurement helpers for tests. Independent of the Perde core.
#include <vector>

namespace perde::test {

/** f0 by long-window normalised autocorrelation + parabolic interpolation. */
double measureF0(const float* x, int len, double sr, double minHz, double maxHz);

/** Spectral envelope (dB) via the iterative "true envelope" cepstral method, 64 log bands 100-5000 Hz. */
std::vector<double> envelopeDb(const float* x, int len, double sr);

/** Mean absolute difference (dB) after removing the mean level difference. */
double envelopeDistanceDb(const std::vector<double>& a, const std::vector<double>& b);

/** Number of click events: |2nd difference| > 12x its local RMS (merged within 1 ms). */
int countClicks(const float* x, int len, double sr);

double rmsDb(const float* x, int len);

/** Interval from b to a in cents. */
double cents(double a, double b);

} // namespace perde::test
