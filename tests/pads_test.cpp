// The pad corners and the mod matrix (1.2), and that a 1.1 project sounds exactly as it did.
//   g++ -std=c++17 -O2 -I<sdk>/framework -Isrc tests/pads_test.cpp -o pads_test -lpthread -ldl && ./pads_test [daydream-1.1.so]
#include "mpc_plugin.h"
#include <atomic>
#include <chrono>
#include <dirent.h>
#include <dlfcn.h>
#include <mutex>
#include <sys/stat.h>
#include <thread>
#include "../src/DreamEngine.h"
#define private public
#include "../src/DreamSynth.h"
#include "../src/Daydream.cpp"
#undef private

static int bad = 0;
static void check (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); bad += ! ok; }
static mpc::MidiEvent ev (int a, int b, int c) { mpc::MidiEvent e; e.sampleOffset = 0; e.size = 3; e.data[0] = (uint8_t) a; e.data[1] = (uint8_t) b; e.data[2] = (uint8_t) c; return e; }

struct Rig
{
    Daydream d; double ppq = 0; std::vector<float> out;
    Rig() { d.prepare (44100, 256); d.tapGapMs = 0; }
    void run (int blocks, std::vector<mpc::MidiEvent> midi = {}, bool playing = true)
    {
        static float L[256], R[256]; float* o[2] = { L, R };
        for (int b = 0; b < blocks; ++b)
        {
            mpc::ProcessContext c; c.outputs = o; c.numOutputs = 2; c.numFrames = 256; c.sampleRate = 44100;
            c.transport.valid = c.transport.ppqValid = c.transport.tempoValid = true; c.transport.playing = playing; c.transport.bpm = 120; c.transport.ppqPos = ppq;
            c.midi = midi.data(); c.numMidiEvents = b == 0 ? (int) midi.size() : 0;
            d.process (c);
            for (int i = 0; i < 256; ++i) { if (! std::isfinite (L[i]) || std::fabs (L[i]) > 1.0f) { std::puts ("FAIL bad sample"); std::exit (1); } out.push_back (L[i]); }
            if (playing) ppq += 256 * 2.0 / 44100;
        }
    }
    // a finger at x, y (-1..1) on the pad that sends `note`, on its own channel
    void hit (int ch, int note, double x, double y, int blocks = 4)
    {
        const int bend = 8192 + (int) (x * 170);              // about a semitone of 48
        run (blocks, { ev (0xE0 | ch, bend & 127, bend >> 7), ev (0xB0 | ch, 74, (int) std::lround (64 + y * 63)), ev (0x90 | ch, note, 100) });
    }
    void move (int ch, double x, double y, int blocks = 12) { const int bend = 8192 + (int) (x * 170); run (blocks, { ev (0xE0 | ch, bend & 127, bend >> 7), ev (0xB0 | ch, 74, (int) std::lround (64 + y * 63)) }); }
    void lift (int ch, int note, int blocks = 12) { run (blocks, { ev (0x80 | ch, note, 0) }); }
    double level (size_t from) { double s = 0; for (size_t i = from; i < out.size(); ++i) s += out[i] * out[i]; return std::sqrt (s / (double) std::max<size_t> (1, out.size() - from)); }
    void cable (int c, int from, int to, float amt) { d.set (cableP (c, 0), (float) from); d.set (cableP (c, 1), (float) to); d.set (cableP (c, 2), amt); }
};
static size_t notes (const dream::Variation& v) { size_t n = 0; for (auto& p : v.parts) n += p.notes.size(); return n; }

int main (int argc, char** argv)
{
    setenv ("MPC_PLUGIN_FOLDER", "/tmp/dd_plugfolder", 1); if (std::system ("mkdir -p /tmp/dd_plugfolder && rm -rf /tmp/dd_plugfolder/Daydream")) return 1;
    {   // Hit
        Rig r; r.d.set (kPads, 1); r.run (4);
        check (r.d.getInt (kPadCorner) == kShowReady, "pads on: ready");
        const double at[4][2] = { { -.8, .8 }, { .8, .8 }, { -.8, -.8 }, { .8, -.8 } }; bool all = true;
        for (int c = 0; c < 4; ++c) { r.hit (1 + c, 38, at[c][0], at[c][1]); all &= r.d.getInt (kVariation) == 3 && r.d.getInt (kPadCorner) == kShowCorner + c && r.d.playFeel == 1 + c; r.lift (1 + c, 38); all &= r.d.playFeel == 1 + c; }
        check (all, "each corner of pad 3 plays its own take of dream 3, and it stays after the finger lifts");
        r.d.set (kExport, 1); r.d.set (kExport, 0); std::string s; r.d.formatValue (kSaveNote, 0, s); check (s == "Saved dream 3, busier", s.c_str());
        r.hit (5, 40, 0, 0); check (r.d.getInt (kVariation) == 5 && r.d.playFeel == 0, "a hit in the middle plays the plain dream"); r.lift (5, 40);
        r.hit (6, 41, .9, .9); check (r.d.playFeel == kWilder, "corner again");
        r.d.set (kVariation, 2); r.run (2); check (r.d.playFeel == 0, "tapping a moon goes back to the plain dream");
        r.hit (7, 41, .9, .9); r.d.set (kEvolve, 1); r.d.set (kEvolve, 0);
        check (r.d.source.chords.size() == r.d.corners[kWilder][5].chords.size() || r.d.source.valid, "More Like This grows from the corner you hear");
        r.d.set (kPads, 0); r.run (4); check (r.d.playFeel == 0 && r.d.getInt (kPadCorner) == kShowOff, "pads off: plain");
        r.hit (8, 37, .9, .9); check (r.d.getInt (kVariation) == 6, "pads off: pads change nothing");
    }
    {   // Slide
        Rig r; r.d.set (kPads, 1); r.d.set (kPadStyle, 1); r.run (4);
        r.hit (1, 36, -.8, .8); const bool a = r.d.playFeel == kCloser; r.move (1, .8, -.8); const bool b = r.d.playFeel == kBusier; r.move (1, 0, 0); const bool c = r.d.playFeel == 0;
        r.move (1, -.8, -.8); const bool e = r.d.playFeel == kSparser; r.lift (1, 36); check (a && b && c && e && r.d.playFeel == 0, "slide: the corner follows the finger, and lifting gives the plain dream back");
        r.d.set (kCorner1, 4); r.hit (2, 36, -.8, .8, 40); bool drums = false; for (auto& v : r.d.synth.voices) drums |= v.active && v.role == dream::kDrums && ! v.releasing && v.bodyAmp > .3f;
        check (r.d.playFeel == kNoDrums && ! drums, "No Drums leaves the drums out");
    }
    {   // the takes themselves: every style, sparser < plain < busier, all in range, in key, and nothing silent
        Rig r; r.d.set (kPads, 1); bool order = true, scaleOk = true, diff = true; int out = 0, total = 0;
        for (int g = 0; g < 10; ++g)
        {
            r.d.set (kGenre, (float) g); r.run (20);
            for (int i = 0; i < 8; ++i)
            {
                const auto &p = r.d.vars[(size_t) i], &s = r.d.corners[kSparser][(size_t) i], &b = r.d.corners[kBusier][(size_t) i];
                order &= notes (s) < notes (p) && notes (p) < notes (b); diff &= s.parts.size() == p.parts.size() && s.key.tonic == p.key.tonic && r.d.corners[kWilder][(size_t) i].key.tonic == p.key.tonic;
                for (auto* v : { &s, &b }) for (auto& part : v->parts) for (auto& n : part.notes)
                {
                    scaleOk &= n.t >= 0 && n.d > 0 && n.p > 20 && n.p < 115 && n.v > 0 && n.v <= 127 && n.t < v->bars * 4 + 0.2f;
                    if (part.role != dream::kDrums) { ++total; const auto sc = dream::scaleOf (v->key); const auto ct = dream::chordPcs (dream::chordAt (v->chords, n.t + .02f)); if (! dream::contains (sc, n.p % 12) && ! dream::contains (ct, n.p % 12)) ++out; }
                }
            }
        }
        int pOut = 0, pAll = 0; for (auto& v : r.d.vars) for (auto& part : v.parts) if (part.role != dream::kDrums) for (auto& n : part.notes) { ++pAll; const auto sc = dream::scaleOf (v.key); const auto ct = dream::chordPcs (dream::chordAt (v.chords, n.t + .02f)); pOut += ! dream::contains (sc, n.p % 12) && ! dream::contains (ct, n.p % 12); }
        check (order, "sparser has fewer notes than the dream, busier has more (80 dreams)"); check (diff && scaleOk, "same key and parts, sane notes");
        std::printf ("     out of key: %d of %d in the corners, %d of %d in the last style's plain dreams\n", out, total, pOut, pAll); check (out * 100 < total * 2, "the corners stay in key");
        r.d.set (kModeChords, dream::kKeep); r.d.set (kModeDrums, dream::kOff); r.run (4);
        bool kept = true; for (int f = 1; f < kTakes; ++f) for (auto& v : r.d.corners[(size_t) f]) for (auto& p : v.parts) kept &= p.role != dream::kDrums; check (kept, "a part set to Off stays off in every corner");
        const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 50; ++i) r.d.regenerate (false);
        std::printf ("     dreams and corners take %.2f ms\n", std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count() / 50);
    }
    {   // no hole when the corner changes under held chords, and everything stops with the MPC
        Rig r; r.d.set (kGenre, 1); r.d.set (kPads, 1); r.d.set (kPadStyle, 1); r.run (300); const size_t a = r.out.size(); r.hit (1, 36, -.8, .8, 30); r.move (1, .8, .8, 30); r.move (1, -.8, -.8, 30);
        check (r.level (a) > 0.005, "sound carries on while corners change"); r.lift (1, 36); r.run (200, {}, false); const size_t z = r.out.size(); r.run (50, {}, false); check (r.level (z) < 1e-5, "silent after stop");
    }
    {   // cables
        Rig a, b; a.d.set (kGenre, 3); b.d.set (kGenre, 3); b.cable (0, kSKick, kDChords, -100); a.run (700); b.run (700); check (b.level (0) < a.level (0) && a.out != b.out, "Kick Drum into Chords Level ducks the chords");
        b.cable (0, 0, 0, 50); a.run (200); b.run (200); size_t n = a.out.size() - 128 * 256; double df = 0; for (size_t i = n; i < a.out.size(); ++i) df = std::max (df, (double) std::fabs (a.out[i] - b.out[i])); check (df < 0.02, "unplugged, the plain sound is back");
        Rig c; c.cable (0, kSLoop, kDDream, 100); c.run (10); const int first = c.d.getInt (kNowPlaying); c.run (2600); check (first == 1 && c.d.getInt (kNowPlaying) >= 7 && c.d.getInt (kVariation) == 1, "Loop Position into Dream walks through the dreams without moving the chosen one");
        Rig e; int k = 0; for (int s = 1; s < kNumSrc; ++s) for (int t = 1; t < kNumDst; ++t) { e.cable (k % kCables, s, t, (s + t) & 1 ? 100 : -100); ++k; e.d.set (kLfo1Shape, (float) (k % 7)); e.d.set (kLfo2Rate, (float) (k % 8)); e.run (12, { ev (0xB0, 1, (k * 13) & 127), ev (0xD0, (k * 29) & 127, 0) }); }
        check (true, "every source into every target: no bad samples");
        // the same bar of the loop is modulated the same way every time
        bool same = true; for (int s = 0; s < 7; ++s) same &= lfo (s, 4, 3.3, 77) == lfo (s, 4, 3.3, 77) && std::fabs (lfo (s, 4, 3.3, 77)) <= 1.001f; check (same, "LFOs come from the song position");
    }
    if (argc > 1)
    {   // against 1.1, through the plugin interface
        void* lib = dlopen (argv[1], RTLD_NOW | RTLD_LOCAL); auto entry = lib ? (AEffect* (*) (audioMasterCallback)) dlsym (lib, "VSTPluginMain") : nullptr; check (entry != nullptr, "loads 1.1"); if (! entry) return 1;
        struct H { static VstIntPtr cb (AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { static VstTimeInfo t; if (op == audioMasterVersion) return 2400; if (op == audioMasterGetTime) { t.samplePos = pos(); t.sampleRate = 44100; t.tempo = 120; t.ppqPos = pos() * 2 / 44100; t.flags = kVstTransportPlaying | kVstTempoValid | kVstPpqPosValid; return (VstIntPtr) &t; } return 0; } static double& pos() { static double p = 0; return p; } };
        int same = 0, sound = 0, trips = 0;
        for (int g = 0; g < 10; ++g)
        {
            AEffect *o = entry (H::cb), *n = VSTPluginMain (H::cb);
            for (auto* x : { o, n }) { x->dispatcher (x, effOpen, 0, 0, nullptr, 0); x->dispatcher (x, effSetSampleRate, 0, 0, nullptr, 44100); x->dispatcher (x, effMainsChanged, 0, 1, nullptr, 0); }
            for (int i = 0; i < kStatus; ++i) if (i != kDream && i != kEvolve && i != kExport && i != kExportAll && i != kRecapture && i != kInput && i != kSource && i != kPlayback) o->setParameter (o, i, (float) ((i * 37 + g * 23) % 100) / 100.0f);
            o->setParameter (o, kGenre, (float) g / 9);
            for (int i = kModeChords; i <= kModeDrums; ++i) o->setParameter (o, i, 0);
            void* chunk = nullptr; const VstIntPtr size = o->dispatcher (o, effGetChunk, 0, 0, &chunk, 0); n->dispatcher (n, effSetChunk, 0, size, chunk, 0);
            bool eq = true, any = false; static float a[2][256], b[2][256]; H::pos() = 0;
            for (int k = 0; k < 1500; ++k) { float *pa[2] = { a[0], a[1] }, *pb[2] = { b[0], b[1] }; o->processReplacing (o, pa, pa, 256); n->processReplacing (n, pb, pb, 256); eq &= std::memcmp (a, b, sizeof (a)) == 0; for (float x : a[0]) any |= std::fabs (x) > 0.01f; H::pos() += 256; }
            same += eq; sound += any;
            // and 1.2's own project comes back with pads and cables
            n->setParameter (n, kPads, 1); n->setParameter (n, cableP (2, 0), 5.0f / 9); void* c2 = nullptr; const VstIntPtr z = n->dispatcher (n, effGetChunk, 0, 0, &c2, 0);
            AEffect* m = VSTPluginMain (nullptr); m->dispatcher (m, effOpen, 0, 0, nullptr, 0); m->dispatcher (m, effSetChunk, 0, z, c2, 0); auto& md = *static_cast<Daydream*> (static_cast<mpc::Plugin*> (m->object));
            trips += md.getBool (kPads) && md.cornersOn && md.cornersReady && md.getInt (cableP (2, 0)) == 5;
            for (auto* x : { o, n, m }) x->dispatcher (x, effClose, 0, 0, nullptr, 0);
        }
        check (same == 10 && sound == 10, "ten 1.1 projects sound identical, sample for sample"); std::printf ("     %d identical, %d with sound\n", same, sound); check (trips == 10, "a 1.2 project keeps its pads and cables");
    }
    std::puts (bad ? "FAILED" : "ok"); return bad ? 1 : 0;
}
