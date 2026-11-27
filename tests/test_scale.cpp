#include <string>
#include <catch2/catch_test_macros.hpp>
#include <perde/Scale.h>
#include <perde/Types.h>

using namespace perde;

TEST_CASE("scale masks", "[scale]") {
    REQUIRE(scaleMask(0, ScaleType::Major) == 0xAB5);   // C D E F G A B
    REQUIRE(scaleMask(2, ScaleType::Major) == 0xAD6);   // D major
    REQUIRE(scaleMask(9, ScaleType::NaturalMinor) == scaleMask(0, ScaleType::Major));
    REQUIRE(scaleMask(0, ScaleType::Chromatic) == 0xFFF);
    REQUIRE(scaleMask(4, ScaleType::PhrygianDominant) == 0xB35); // E F G# A B C D
    REQUIRE(scaleMask(14, ScaleType::Major) == scaleMask(2, ScaleType::Major)); // key wraps
}

TEST_CASE("quantize with hysteresis", "[scale]") {
    const auto c = scaleMask(0, ScaleType::Major);
    REQUIRE(quantize(60.4f, c, -1, 0.15f) == 60);
    REQUIRE(quantize(61.0f, c, -1, 0.15f) == 60);   // tie -> lower
    REQUIRE(quantize(64.6f, c, 64, 0.15f) == 64);   // not past 64.65
    REQUIRE(quantize(64.7f, c, 64, 0.15f) == 65);
    REQUIRE(quantize(64.6f, c, -1, 0.15f) == 65);
    REQUIRE(quantize(70.0f, 0, -1, 0.15f) == -1);
}

TEST_CASE("scale names and voice ranges", "[scale]") {
    REQUIRE(std::string(scaleName(ScaleType::Major)) == "Major");
    REQUIRE(voiceRange(VoiceType::Alto).minHz == 110.0f);
    REQUIRE(voiceRange(VoiceType::LowMale).minHz == 55.0f);
    REQUIRE(voiceRange(VoiceType::Instrument).maxHz == 1500.0f);
}
