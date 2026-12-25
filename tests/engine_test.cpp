// Generates variations for every preset (from scratch and from a round-tripped MIDI file) and checks them.
#include "../src/DreamEngine.h"
#include <chrono>
using namespace dream;
int main()
{
    int bad = 0; double ms = 0;
    for (size_t pi = 0; pi < presets().size(); ++pi)
    {
        const auto& P = presets()[pi];
        for (float w : { 0.0f, 0.5f, 1.0f })
        {
            Options o; o.bars = 8; o.wild = w; o.complexity = w; o.swing = P.swing; o.humanize = P.humanize; o.key = { 9, P.minor };
            for (int v = 0; v < 8; ++v)
            {
                o.variant = v;
                auto t0 = std::chrono::steady_clock::now();
                const Variation var = makeVariation (nullptr, P, o, 1234u + (uint32_t) v * 7919u);
                ms += std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
                for (auto& p : var.parts) for (auto& n : p.notes) if (! std::isfinite (n.t) || n.p < 0 || n.p > 127 || n.d <= 0 || n.t > o.bars * 4) ++bad;
                if (w == 0.5f && v == 2)
                {
                    std::string ch; for (auto& c : var.chords) ch += chordName (c.root, c.iv) + " ";
                    std::printf ("%-13s %zu parts | %s| %s\n", P.name, var.parts.size(), ch.c_str(), var.desc.c_str());
                }
            }
        }
    }
    // round trip through a MIDI file, analyse, vary
    const auto& P = presets()[3]; Options o; o.bars = 4; o.key = { 2, true }; o.wild = 0.3f;
    const Variation src = makeVariation (nullptr, P, o, 7);
    const auto bytes = writeMidi (src.parts, 92, "Test Loop");
    MidiFile mf; if (! parseMidi (bytes, mf)) { std::puts ("parse failed"); return 1; }
    Source s = sourceFromMidi (mf, "test");
    std::printf ("analysis: %s %s, %d bars, %.0f bpm, chords:", noteName (s.key.tonic), s.key.minor ? "minor" : "major", s.bars, s.bpm);
    for (auto& c : s.chords) std::printf (" %s", chordName (c.root, c.iv).c_str());
    std::printf ("\nsource:  "); for (auto& c : src.chords) std::printf (" %s", chordName (c.root, c.iv).c_str());
    o.bars = 8; o.key = s.key; o.wild = 0.6f;
    const Source looped = loopSource (s, 8);
    const Variation v = makeVariation (&looped, presets()[0], o, 99);
    std::printf ("\nhyperpop take: %s, %zu parts\n", v.desc.c_str(), v.parts.size());
    // fuzz the parser
    for (int i = 0; i < 2000; ++i) { auto b = bytes; for (int k = 0; k < 8; ++k) b[(size_t) ((i * 7919 + k * 104729) % b.size())] ^= (uint8_t) (i + k); b.resize (b.size() - (size_t) (i % 50)); MidiFile x; parseMidi (b, x); }
    std::printf ("%d bad notes, %.2f ms per variation\n", bad, ms / (presets().size() * 24));
    return bad != 0;
}
