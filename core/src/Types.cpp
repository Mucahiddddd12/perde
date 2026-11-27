#include <perde/Types.h>

namespace perde {

VoiceRange voiceRange(VoiceType v) {
    switch (v) {
        case VoiceType::Soprano:    return {150.0f, 1100.0f};
        case VoiceType::Alto:       return {110.0f, 900.0f};
        case VoiceType::Tenor:      return {80.0f, 700.0f};
        case VoiceType::LowMale:    return {55.0f, 400.0f};
        case VoiceType::Instrument: return {40.0f, 1500.0f};
    }
    return {110.0f, 900.0f};
}

} // namespace perde
