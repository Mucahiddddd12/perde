// perde-render: offline rendering through the Perde engine (latency compensated).
#include <perde/Engine.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "WavIO.h"

using namespace perde;

namespace {
void usage() {
    std::fprintf(stderr,
        "usage: perde-render IN.wav OUT.wav [options]\n"
        "  --preset dogal|hafif|pop|robot     --key C..B (e.g. F#, Bb)\n"
        "  --scale chromatic|major|minor|harmonic-minor|melodic-minor|major-pentatonic|minor-pentatonic|\n"
        "          blues|dorian|phrygian|lydian|mixolydian|locrian|hicaz\n"
        "  --speed MS  --transition MS  --humanize 0..1  --amount 0..1  --ref HZ\n"
        "  --voice soprano|alto|tenor|lowmale|instrument  --mode tracking|mix  --formant on|off\n"
        "  --block N  --telemetry OUT.csv\n");
}

int keyIndex(const std::string& k) {
    static const char* names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    static const char* flats[] = {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};
    for (int i = 0; i < 12; ++i) if (k == names[i] || k == flats[i]) return i;
    return -1;
}

bool parseScale(const std::string& s, ScaleType& out) {
    const char* names[] = {"chromatic", "major", "minor", "harmonic-minor", "melodic-minor", "major-pentatonic",
                           "minor-pentatonic", "blues", "dorian", "phrygian", "lydian", "mixolydian", "locrian", "hicaz"};
    for (int i = 0; i < static_cast<int>(ScaleType::Count); ++i)
        if (s == names[i]) { out = static_cast<ScaleType>(i); return true; }
    return false;
}
} // namespace

int main(int argc, char** argv) {
    if (argc < 3) { usage(); return 2; }
    const std::string inPath = argv[1], outPath = argv[2];
    EngineParams p = factoryPresets()[0].params;
    int block = 512;
    std::string telemetryPath;
    for (int i = 3; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) { usage(); std::exit(2); }
            return argv[++i];
        };
        if (a == "--preset") {
            const std::string v = next();
            const int idx = v == "dogal" ? 0 : v == "hafif" ? 1 : v == "pop" ? 2 : v == "robot" ? 3 : -1;
            if (idx < 0) { usage(); return 2; }
            const auto keep = p;
            p = factoryPresets()[static_cast<size_t>(idx)].params;
            p.notes.key = keep.notes.key; p.notes.scale = keep.notes.scale; p.voice = keep.voice; p.mode = keep.mode;
        } else if (a == "--key") { const int k = keyIndex(next()); if (k < 0) { usage(); return 2; } p.notes.key = k; }
        else if (a == "--scale") { if (!parseScale(next(), p.notes.scale)) { usage(); return 2; } }
        else if (a == "--speed") p.notes.speedMs = std::stof(next());
        else if (a == "--transition") p.notes.transitionMs = std::stof(next());
        else if (a == "--humanize") p.notes.humanize = std::stof(next());
        else if (a == "--amount") p.notes.amount = std::stof(next());
        else if (a == "--ref") p.notes.referenceHz = std::stof(next());
        else if (a == "--voice") {
            const std::string v = next();
            if (v == "soprano") p.voice = VoiceType::Soprano; else if (v == "alto") p.voice = VoiceType::Alto;
            else if (v == "tenor") p.voice = VoiceType::Tenor; else if (v == "lowmale") p.voice = VoiceType::LowMale;
            else if (v == "instrument") p.voice = VoiceType::Instrument; else { usage(); return 2; }
        } else if (a == "--mode") {
            const std::string v = next();
            if (v == "tracking") p.mode = QualityMode::Tracking; else if (v == "mix") p.mode = QualityMode::Mix; else { usage(); return 2; }
        } else if (a == "--formant") p.formantPreserve = next() != "off";
        else if (a == "--block") block = std::max(1, std::atoi(next().c_str()));
        else if (a == "--telemetry") telemetryPath = next();
        else { usage(); return 2; }
    }

    std::vector<std::vector<float>> in;
    double sr = 0;
    if (!readWav(inPath, in, sr)) { std::fprintf(stderr, "cannot read %s\n", inPath.c_str()); return 1; }
    const int ch = static_cast<int>(std::min<size_t>(in.size(), 2));
    in.resize(static_cast<size_t>(ch));
    Engine e;
    e.prepare(sr, block, ch);
    e.setParams(p);
    const int L = e.latencySamples();
    const size_t frames = in[0].size();
    for (auto& c : in) c.resize(frames + static_cast<size_t>(L), 0.0f);
    std::vector<std::vector<float>> out(static_cast<size_t>(ch), std::vector<float>(frames + static_cast<size_t>(L)));
    std::ofstream tel;
    if (!telemetryPath.empty()) { tel.open(telemetryPath); tel << "frame,input_midi,target_midi,output_midi,confidence,voiced\n"; }
    size_t frameNo = 0;
    for (size_t pos = 0; pos < frames + static_cast<size_t>(L); pos += static_cast<size_t>(block)) {
        const int n = static_cast<int>(std::min<size_t>(static_cast<size_t>(block), frames + L - pos));
        const float* ip[2];
        float* op[2];
        for (int c = 0; c < ch; ++c) { ip[c] = in[static_cast<size_t>(c)].data() + pos; op[c] = out[static_cast<size_t>(c)].data() + pos; }
        e.process(ip, op, ch, n);
        Telemetry t;
        while (e.popTelemetry(t))
            if (tel) tel << frameNo++ << ',' << t.inputMidi << ',' << t.targetMidi << ',' << t.outputMidi << ',' << t.confidence << ',' << (t.voiced ? 1 : 0) << '\n';
    }
    for (auto& c : out) c.erase(c.begin(), c.begin() + L);
    if (!writeWav(outPath, out, sr)) { std::fprintf(stderr, "cannot write %s\n", outPath.c_str()); return 1; }
    std::fprintf(stderr, "rendered %zu frames at %.0f Hz, latency %d samples (%.1f ms)\n", frames, sr, L, 1000.0 * L / sr);
    return 0;
}
