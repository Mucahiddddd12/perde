#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "../tools/wav/WavIO.h"
#include "support/SignalGen.h"

using namespace perde;

TEST_CASE("wav: round trip", "[wav]") {
    const double sr = 44100;
    const auto a = perde::test::sine(sr, 440.0, 0.1, 0.7f);
    const auto b = perde::test::sine(sr, 220.0, 0.1, -0.4f);
    const std::string base = "perde_wavio_test";
    struct Case { int bits; bool fl; double tol; };
    for (const Case c : {Case{16, false, 1.0 / 16000}, Case{24, false, 1.0 / 4000000}, Case{32, false, 1e-7}, Case{32, true, 0.0}}) {
        for (int ch : {1, 2}) {
            std::vector<std::vector<float>> in = ch == 1 ? std::vector<std::vector<float>>{a} : std::vector<std::vector<float>>{a, b};
            const std::string path = base + std::to_string(c.bits) + (c.fl ? "f" : "i") + std::to_string(ch) + ".wav";
            REQUIRE((c.fl ? writeWav(path, in, sr) : writeWavPcm(path, in, sr, c.bits)));
            std::vector<std::vector<float>> out;
            double rate = 0;
            REQUIRE(readWav(path, out, rate));
            std::remove(path.c_str());
            REQUIRE(rate == sr);
            REQUIRE(out.size() == in.size());
            for (size_t k = 0; k < in.size(); ++k) {
                REQUIRE(out[k].size() == in[k].size());
                for (size_t i = 0; i < in[k].size(); ++i) REQUIRE(std::fabs(out[k][i] - in[k][i]) <= c.tol);
            }
        }
    }
    std::vector<std::vector<float>> dummy; double rate = 0;
    REQUIRE_FALSE(readWav("does_not_exist.wav", dummy, rate));
}
