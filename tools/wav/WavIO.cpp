#include "WavIO.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>

namespace perde {
namespace {

uint32_t le32(const unsigned char* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24); }
uint16_t le16(const unsigned char* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
void put32(std::ofstream& f, uint32_t v) { const unsigned char b[4] = {uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)}; f.write(reinterpret_cast<const char*>(b), 4); }
void put16(std::ofstream& f, uint16_t v) { const unsigned char b[2] = {uint8_t(v), uint8_t(v >> 8)}; f.write(reinterpret_cast<const char*>(b), 2); }

bool writeImpl(const std::string& path, const std::vector<std::vector<float>>& ch, double sr, int bits, bool isFloat) {
    if (ch.empty()) return false;
    const size_t frames = ch[0].size();
    for (const auto& c : ch) if (c.size() != frames) return false;
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    const uint16_t nch = static_cast<uint16_t>(ch.size());
    const uint32_t bytesPer = static_cast<uint32_t>(bits / 8);
    const uint32_t dataBytes = static_cast<uint32_t>(frames * nch * bytesPer);
    f.write("RIFF", 4); put32(f, 36 + dataBytes); f.write("WAVE", 4);
    f.write("fmt ", 4); put32(f, 16); put16(f, isFloat ? 3 : 1); put16(f, nch);
    put32(f, static_cast<uint32_t>(sr)); put32(f, static_cast<uint32_t>(sr) * nch * bytesPer);
    put16(f, static_cast<uint16_t>(nch * bytesPer)); put16(f, static_cast<uint16_t>(bits));
    f.write("data", 4); put32(f, dataBytes);
    std::vector<unsigned char> buf(frames * nch * bytesPer);
    size_t o = 0;
    for (size_t i = 0; i < frames; ++i)
        for (uint16_t c = 0; c < nch; ++c) {
            const float x = ch[c][i];
            if (isFloat) { std::memcpy(&buf[o], &x, 4); o += 4; continue; }
            const double cl = std::fmax(-1.0, std::fmin(1.0, double(x)));
            const double scale = std::ldexp(1.0, bits - 1);
            int64_t v = static_cast<int64_t>(std::llround(cl * scale));
            const int64_t mx = static_cast<int64_t>(scale) - 1;
            if (v > mx) v = mx;
            for (uint32_t b = 0; b < bytesPer; ++b) buf[o++] = static_cast<unsigned char>((static_cast<uint64_t>(v) >> (8 * b)) & 0xFF);
        }
    f.write(reinterpret_cast<const char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
    return static_cast<bool>(f);
}
} // namespace

bool readWav(const std::string& path, std::vector<std::vector<float>>& out, double& sr) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::vector<unsigned char> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) != 0 || std::memcmp(d.data() + 8, "WAVE", 4) != 0) return false;
    size_t p = 12;
    uint16_t fmt = 0, nch = 0, bits = 0;
    uint32_t rate = 0;
    const unsigned char* data = nullptr;
    size_t dataLen = 0;
    while (p + 8 <= d.size()) {
        const uint32_t len = le32(&d[p + 4]);
        const unsigned char* body = &d[p + 8];
        const size_t avail = d.size() - (p + 8);
        if (std::memcmp(&d[p], "fmt ", 4) == 0 && len >= 16 && avail >= 16) {
            fmt = le16(body); nch = le16(body + 2); rate = le32(body + 4); bits = le16(body + 14);
            if (fmt == 0xFFFE && len >= 40 && avail >= 40) fmt = le16(body + 24);
        } else if (std::memcmp(&d[p], "data", 4) == 0) {
            data = body;
            dataLen = std::min<size_t>(len, avail);
        }
        p += 8 + len + (len & 1);
    }
    if (!data || nch == 0 || rate == 0) return false;
    const bool isFloat = fmt == 3;
    if (!(fmt == 1 || isFloat)) return false;
    if (!((fmt == 1 && (bits == 16 || bits == 24 || bits == 32)) || (isFloat && (bits == 32 || bits == 64)))) return false;
    const size_t bpsamp = bits / 8, frames = dataLen / (bpsamp * nch);
    out.assign(nch, std::vector<float>(frames));
    for (size_t i = 0; i < frames; ++i)
        for (uint16_t c = 0; c < nch; ++c) {
            const unsigned char* s = data + (i * nch + c) * bpsamp;
            float v = 0;
            if (isFloat && bits == 32) std::memcpy(&v, s, 4);
            else if (isFloat) { double dv; std::memcpy(&dv, s, 8); v = static_cast<float>(dv); }
            else if (bits == 16) v = static_cast<int16_t>(le16(s)) / 32768.0f;
            else if (bits == 24) { int32_t x = s[0] | (s[1] << 8) | (s[2] << 16); if (x & 0x800000) x -= 0x1000000; v = static_cast<float>(x / 8388608.0); }
            else v = static_cast<float>(static_cast<int32_t>(le32(s)) / 2147483648.0);
            out[c][i] = v;
        }
    sr = rate;
    return true;
}

bool writeWav(const std::string& path, const std::vector<std::vector<float>>& ch, double sr) { return writeImpl(path, ch, sr, 32, true); }
bool writeWavPcm(const std::string& path, const std::vector<std::vector<float>>& ch, double sr, int bits) {
    if (bits != 16 && bits != 24 && bits != 32) return false;
    return writeImpl(path, ch, sr, bits, false);
}

} // namespace perde
