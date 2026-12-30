// DreamEngine.h - Daydream's variation engine (C++ port of the Daydream Engine web app).
// Reads and writes MIDI files, analyses a loop (key, chords, which notes are chords / bass /
// melody / arp / drums) and writes genre-flavoured variations of it.
//
// NOT realtime: allocates freely. Run it on the parameter thread or a worker, never in process().
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace dream
{
enum Role { kChords = 0, kBass, kMelody, kArp, kDrums, kNumRoles };
inline const char* roleName (int r) { static const char* n[] = { "Chords", "Bass", "Melody", "Arp", "Drums" }; return n[r]; }
inline const char* noteName (int pc) { static const char* n[] = { "C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B" }; return n[((pc % 12) + 12) % 12]; }
// spelling that suits a key: sharps for G D A E B F# major (and their minors), flats otherwise
inline const char* noteNameIn (int pc, int tonic, bool minor)
{
    static const char* sharp[] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
    static const char* flat[] = { "C","Db","D","Eb","E","F","Gb","G","Ab","A","Bb","B" };
    const int major = minor ? (tonic + 3) % 12 : tonic;
    const bool useSharps = major == 7 || major == 2 || major == 9 || major == 4 || major == 11 || major == 6;
    if (major == 0) return noteName (pc);
    return (useSharps ? sharp : flat)[((pc % 12) + 12) % 12];
}

struct Note { float t = 0, d = 0.25f; int p = 60; float v = 100; int ch = 0; };
struct Key { int tonic = 9; bool minor = true; };
struct Chord { float start = 0, len = 4; int root = 0; std::vector<int> iv; };

struct Source
{
    std::array<std::vector<Note>, kNumRoles> parts;
    std::vector<Chord> chords;
    Key key;
    int bars = 4;
    float bpm = 120;
    bool valid = false;
    std::string name;
};

struct Part { int role = 0; std::vector<Note> notes; int ch = 0, program = 0; std::string name; };
struct Variation { std::vector<Part> parts; std::vector<Chord> chords; std::string desc; uint32_t seed = 0; Key key; int bars = 4; int number = 1; };

enum Mode { kVary = 0, kKeep, kOff };
struct Options { int bars = 8; float wild = 0.45f, complexity = 0.5f, swing = 0, humanize = 0; Key key; std::array<int, kNumRoles> modes { 0, 0, 0, 0, 0 }; int variant = 0; };

inline int imod (int x, int n) { return ((x % n) + n) % n; }
template <typename T> T clampv (T x, T a, T b) { return std::max (a, std::min (b, x)); }

// mulberry32: same generator as the web version
struct Rng
{
    uint32_t a;
    explicit Rng (uint32_t seed) : a (seed) {}
    double operator()()
    {
        a += 0x6D2B79F5u;
        uint32_t t = a;
        t = (t ^ (t >> 15)) * (1u | t);
        t = (t + ((t ^ (t >> 7)) * (61u | t))) ^ t;
        return (double) (t ^ (t >> 14)) / 4294967296.0;
    }
    template <typename T> const T& pick (const std::vector<T>& v) { return v[(size_t) std::min ((double) v.size() - 1, std::floor ((*this)() * (double) v.size()))]; }
    int pickInt (std::initializer_list<int> l) { std::vector<int> v (l); return pick (v); }
};

// ---------------------------------------------------------------- genre presets
struct Hit { int s16, l16; char tone; };
struct Preset
{
    const char* name; int bpm; bool minor; std::vector<int> prog; const char* ext; const char* voicing; int chordCenter; bool anticipate;
    std::vector<std::vector<std::pair<int, int>>> chordRhythms;
    std::vector<std::vector<Hit>> bass; const char* bassStyle;
    struct { int center; float density, leap; int range; bool pentatonic, hook; } melody;
    struct { float rate; const char* type; int oct; float gate; int center; } arp;
    struct { std::vector<const char*> K; const char* S; const char* H; const char* O; const char* P; } drums;
    float swing, humanize; std::array<int, 4> programs;
};

inline const std::vector<Preset>& presets()
{
    using R = std::vector<std::vector<std::pair<int, int>>>;
    static const R eights { { {0,2},{2,2},{4,2},{6,2},{8,2},{10,2},{12,2},{14,2} } };
    static const std::vector<Preset> P {
        { "Hyperpop", 158, false, {0,4,5,3}, "add9", "power", 67, false,
          R { { {0,3},{3,3},{6,2},{10,3},{14,2} }, eights[0], { {0,6},{6,6},{12,4} } },
          { { {0,6,'R'},{6,4,'O'},{10,6,'R'} }, { {0,3,'R'},{3,3,'R'},{6,2,'O'},{8,8,'R'} } }, "808 glide",
          { 79, 0.75f, 0.35f, 14, false, false }, { 0.25f, "up", 2, 0.5f, 76 },
          { { "x.....x...x.....", "x.....x.x.....x.", "x...x.....x..x.." }, "....x.......x...", "16ths", "................", "..x.......x..x.." }, 0, 0.15f, { 81, 38, 80, 84 } },
        { "Slushwave", 76, false, {3,2,5,0}, "nine", "spread", 62, false,
          R { { {0,16} }, { {0,12},{12,4} }, { {0,8},{8,8} } },
          { { {0,16,'R'} }, { {0,12,'R'},{12,4,'5'} } }, "soft sub",
          { 74, 0.35f, 0.2f, 10, false, false }, { 1.0f / 3, "updown", 2, 0.9f, 72 },
          { { "x.........x.....", "x.......x.x....." }, "........x.......", "8ths", "................", "................" }, 0.35f, 0.6f, { 89, 33, 12, 11 } },
        { "PluggnB", 146, false, {3,4,2,5}, "seven", "close", 66, false,
          R { { {0,4},{6,2},{8,4},{14,2} }, { {2,2},{6,2},{10,2},{14,2} }, { {0,8},{8,8} } },
          { { {0,6,'R'},{6,2,'R'},{10,6,'O'} }, { {0,10,'R'},{10,6,'5'} } }, "808 glide",
          { 76, 0.45f, 0.15f, 9, true, false }, { 0.5f, "pinball", 1, 0.6f, 79 },
          { { "x.......x.x.....", "x..x......x.....", "x.....x...x....." }, "........x.......", "trap", "................", "....x.......x..." }, 0.1f, 0.25f, { 11, 38, 9, 10 } },
        { "Future R&B", 86, true, {5,3,0,4}, "eleven", "rootless", 64, true,
          R { { {0,6},{6,10} }, { {0,3},{3,5},{10,6} }, { {0,16} } },
          { { {0,3,'R'},{3,1,'R'},{6,2,'5'},{10,4,'O'},{14,2,'A'} }, { {0,6,'R'},{8,4,'3'},{14,2,'A'} } }, "syncopated",
          { 72, 0.55f, 0.2f, 12, false, false }, { 1.0f / 6, "random", 1, 0.7f, 72 },
          { { "x......x..x.....", "x.........xx...." }, "....x.......x...", "16ths", "..............x.", ".......x.....x.." }, 0.55f, 0.5f, { 5, 34, 73, 12 } },
        { "K-Pop", 122, false, {0,4,5,3}, "sus", "close", 66, false,
          R { eights[0], { {0,3},{3,3},{6,4},{10,2},{12,4} }, { {2,2},{6,2},{10,2},{14,2} } },
          { { {0,2,'R'},{2,2,'O'},{4,2,'R'},{6,2,'O'},{8,2,'R'},{10,2,'O'},{12,2,'R'},{14,2,'O'} }, { {0,3,'R'},{3,3,'R'},{6,2,'O'},{8,3,'R'},{11,3,'R'},{14,2,'5'} } }, "octave bounce",
          { 76, 0.65f, 0.25f, 12, false, true }, { 0.25f, "up", 2, 0.55f, 76 },
          { { "x...x...x...x...", "x...x...x...x.x." }, "....x.......x...", "8ths", "..x...x...x...x.", "....x.......x..." }, 0, 0.15f, { 5, 39, 81, 82 } },
        { "Future Bass", 150, false, {3,4,2,5}, "seven", "spread", 65, false,
          R { { {0,3},{4,3},{8,2},{10,2},{12,3} }, { {0,2},{3,2},{6,2},{8,1},{10,2},{12,2},{14,2} }, { {0,7},{8,7} } },
          { { {0,6,'R'},{8,6,'R'} }, { {0,3,'R'},{4,3,'R'},{8,6,'O'} } }, "chopped",
          { 78, 0.6f, 0.3f, 12, false, false }, { 0.25f, "updown", 2, 0.5f, 79 },
          { { "x.........x.....", "x.......x.x...x." }, "........x.......", "trap", "................", "..............x." }, 0, 0.2f, { 90, 38, 80, 84 } },
        { "French Touch", 118, true, {0,5,2,6}, "seven", "close", 64, false,
          R { { {2,1},{6,1},{10,1},{14,1} }, { {0,1},{3,1},{6,1},{8,1},{11,1},{14,1} }, { {2,2},{6,2},{10,2},{14,2} } },
          { { {0,2,'R'},{2,2,'O'},{4,2,'R'},{6,2,'O'},{8,2,'R'},{10,2,'O'},{12,2,'5'},{14,2,'O'} }, { {0,1,'R'},{2,1,'O'},{3,1,'R'},{6,2,'O'},{8,1,'R'},{10,2,'O'},{13,3,'7'} } }, "disco octaves",
          { 74, 0.6f, 0.3f, 12, false, false }, { 0.25f, "pinball", 1, 0.45f, 72 },
          { { "x...x...x...x..." }, "....x.......x...", "offbeat", "..x...x...x...x.", ".x.....x.x......" }, 0.2f, 0.2f, { 6, 36, 62, 81 } },
        { "Euphoric EDM", 128, false, {5,3,0,4}, "add9", "spread", 65, false,
          R { { {0,16} }, { {0,4},{4,4},{8,4},{12,4} }, { {0,3},{3,3},{6,2},{8,3},{11,3},{14,2} } },
          { { {2,2,'R'},{6,2,'R'},{10,2,'R'},{14,2,'R'} }, { {0,4,'R'},{4,4,'R'},{8,4,'O'},{12,4,'R'} } }, "offbeat",
          { 77, 0.55f, 0.3f, 12, false, true }, { 0.25f, "up", 3, 0.5f, 72 },
          { { "x...x...x...x..." }, "....x.......x...", "offbeat", "..x...x...x...x.", "....x.......x..." }, 0, 0.1f, { 50, 38, 81, 84 } },
        { "Lo-fi", 82, true, {3,6,2,5}, "nine", "rootless", 62, false,
          R { { {0,16} }, { {0,10},{10,6} }, { {0,3},{3,13} } },
          { { {0,6,'R'},{8,4,'5'},{14,2,'A'} }, { {0,8,'R'},{10,6,'O'} } }, "upright",
          { 72, 0.4f, 0.15f, 10, true, false }, { 0.5f, "updown", 1, 0.85f, 70 },
          { { "x.........x.....", "x......x..x....." }, "....x.......x...", "8ths", "................", "...........x...." }, 0.6f, 0.7f, { 5, 33, 12, 11 } },
        { "Synthwave", 102, true, {0,5,2,6}, "triad", "spread", 62, false,
          R { { {0,16} }, { {0,8},{8,8} }, eights[0] },
          { { {0,2,'R'},{2,2,'R'},{4,2,'R'},{6,2,'R'},{8,2,'R'},{10,2,'R'},{12,2,'R'},{14,2,'O'} } }, "driving 8ths",
          { 74, 0.5f, 0.2f, 12, false, false }, { 0.25f, "up", 2, 0.6f, 67 },
          { { "x.......x.......", "x.......x...x..." }, "....x.......x...", "8ths", "................", "................" }, 0, 0.15f, { 90, 38, 81, 84 } },
    };
    return P;
}

// ---------------------------------------------------------------- MIDI files
struct MidiTrack { std::string name; int ch = 0; std::vector<Note> notes; };
struct MidiFile { float bpm = 120; std::vector<MidiTrack> tracks; };

inline bool parseMidi (const std::vector<uint8_t>& u8, MidiFile& out)
{
    out = {};
    const size_t N = u8.size();
    if (N < 14 || std::memcmp (u8.data(), "MThd", 4) != 0) return false;
    auto be32 = [&] (size_t p) { return p + 4 <= N ? (uint32_t) u8[p] << 24 | (uint32_t) u8[p + 1] << 16 | (uint32_t) u8[p + 2] << 8 | u8[p + 3] : 0u; };
    auto be16 = [&] (size_t p) { return p + 2 <= N ? (uint32_t) (u8[p] << 8 | u8[p + 1]) : 0u; };
    const uint32_t hlen = be32 (4), ntr = be16 (10), div = be16 (12);
    const double ppq = (div & 0x8000) ? 480.0 : (div ? (double) div : 480.0);
    size_t p = 8 + hlen;
    double bpm = 0;
    for (uint32_t t = 0; t < ntr && t < 256 && p + 8 <= N; ++t)
    {
        if (std::memcmp (&u8[p], "MTrk", 4) != 0) break;
        const size_t end = std::min (N, p + 8 + be32 (p + 4));
        p += 8;
        uint64_t tick = 0; uint8_t run = 0; std::string name;
        std::map<int, std::vector<std::pair<uint64_t, int>>> open;
        std::map<int, std::vector<Note>> byCh;
        auto vlq = [&]() { uint32_t v = 0; uint8_t b; int n = 0; do { if (p >= end) return v; b = u8[p++]; v = (v << 7) | (b & 0x7f); } while ((b & 0x80) && ++n < 4); return v; };
        while (p < end)
        {
            tick += vlq();
            if (p >= end) break;
            uint8_t st = u8[p];
            if (st & 0x80) { ++p; if (st < 0xf0) run = st; } else st = run;
            if (st == 0xff)
            {
                if (p >= end) break;
                const uint8_t type = u8[p++]; const uint32_t l = vlq();
                if (p + l > end) break;
                if (type == 0x51 && l == 3 && bpm == 0) { const uint32_t us = (uint32_t) u8[p] << 16 | u8[p + 1] << 8 | u8[p + 2]; if (us) bpm = 60000000.0 / us; }
                if (type == 0x03 && name.empty()) for (uint32_t i = 0; i < l; ++i) if (u8[p + i] >= 0x20 && u8[p + i] < 0x7f) name += (char) u8[p + i];
                p += l; continue;
            }
            if (st == 0xf0 || st == 0xf7) { p += vlq(); continue; }
            const int hi = st & 0xf0, ch = st & 0x0f;
            if (hi == 0xc0 || hi == 0xd0) { ++p; continue; }
            if (hi < 0x80 || p + 2 > end) break;
            const int a = u8[p], b = u8[p + 1]; p += 2;
            if (hi != 0x90 && hi != 0x80) continue;
            const int key = ch * 128 + a;
            if (hi == 0x90 && b > 0) open[key].push_back ({ tick, b });
            else
            {
                auto it = open.find (key);
                if (it != open.end() && ! it->second.empty())
                {
                    const auto on = it->second.front(); it->second.erase (it->second.begin());
                    Note n; n.t = (float) (on.first / ppq); n.d = (float) (std::max<uint64_t> (1, tick - on.first) / ppq); n.p = a; n.v = (float) on.second; n.ch = ch;
                    if (byCh[ch].size() < 20000) byCh[ch].push_back (n);
                }
            }
        }
        p = end;
        for (auto& kv : byCh)
        {
            if (kv.second.empty()) continue;
            MidiTrack tr;
            tr.name = (name.empty() ? "Track " + std::to_string (out.tracks.size() + 1) : name) + (byCh.size() > 1 ? " ch" + std::to_string (kv.first + 1) : "");
            tr.ch = kv.first; tr.notes = std::move (kv.second);
            std::sort (tr.notes.begin(), tr.notes.end(), [] (const Note& x, const Note& y) { return x.t < y.t || (x.t == y.t && x.p < y.p); });
            out.tracks.push_back (std::move (tr));
        }
    }
    out.bpm = (float) std::round (bpm > 0 ? bpm : 120.0);
    return ! out.tracks.empty();
}

inline std::vector<uint8_t> writeMidi (const std::vector<Part>& parts, double bpm, const std::string& title)
{
    const int ppq = 480;
    auto vlq = [] (std::vector<uint8_t>& o, uint32_t v) { uint8_t b[5]; int n = 0; b[n++] = v & 0x7f; while ((v >>= 7)) b[n++] = (uint8_t) ((v & 0x7f) | 0x80); while (n) o.push_back (b[--n]); };
    auto meta = [&] (std::vector<uint8_t>& o, uint8_t type, const std::vector<uint8_t>& d) { o.push_back (0); o.push_back (0xff); o.push_back (type); vlq (o, (uint32_t) d.size()); o.insert (o.end(), d.begin(), d.end()); };
    auto text = [] (const std::string& s) { std::vector<uint8_t> v; for (char c : s) v.push_back ((uint8_t) (c & 0x7f)); return v; };
    auto chunk = [] (std::vector<uint8_t>& o, const char* id, const std::vector<uint8_t>& b) { o.insert (o.end(), id, id + 4); const uint32_t n = (uint32_t) b.size(); o.push_back (n >> 24); o.push_back (n >> 16); o.push_back (n >> 8); o.push_back (n); o.insert (o.end(), b.begin(), b.end()); };
    std::vector<std::vector<uint8_t>> tracks;
    std::vector<uint8_t> tempo;
    const uint32_t us = (uint32_t) std::lround (60000000.0 / clampv (bpm, 20.0, 400.0));
    meta (tempo, 0x03, text (title.substr (0, 60)));
    meta (tempo, 0x51, { (uint8_t) (us >> 16), (uint8_t) (us >> 8), (uint8_t) us });
    meta (tempo, 0x58, { 4, 2, 24, 8 });
    tempo.insert (tempo.end(), { 0, 0xff, 0x2f, 0 });
    tracks.push_back (tempo);
    for (const auto& part : parts)
    {
        if (part.notes.empty()) continue;
        const int ch = part.role == kDrums ? 9 : part.ch & 15;
        struct Ev { uint32_t tick; int order; uint8_t a, b, c; };
        std::vector<Ev> ev;
        for (const auto& n : part.notes)
        {
            const uint32_t on = (uint32_t) std::max (0L, std::lround (n.t * ppq));
            const uint32_t off = std::max (on + 1, (uint32_t) std::max (0L, std::lround ((n.t + n.d) * ppq)));
            const uint8_t p = (uint8_t) clampv (n.p, 0, 127), v = (uint8_t) clampv ((int) std::lround (n.v), 1, 127);
            ev.push_back ({ on, 1, (uint8_t) (0x90 | ch), p, v });
            ev.push_back ({ off, 0, (uint8_t) (0x80 | ch), p, 0 });
        }
        std::stable_sort (ev.begin(), ev.end(), [] (const Ev& x, const Ev& y) { return x.tick < y.tick || (x.tick == y.tick && x.order < y.order); });
        std::vector<uint8_t> b;
        meta (b, 0x03, text (part.name));
        if (ch != 9) { b.push_back (0); b.push_back ((uint8_t) (0xc0 | ch)); b.push_back ((uint8_t) (part.program & 127)); }
        uint32_t last = 0;
        for (const auto& e : ev) { vlq (b, e.tick - last); b.push_back (e.a); b.push_back (e.b); b.push_back (e.c); last = e.tick; }
        b.insert (b.end(), { 0, 0xff, 0x2f, 0 });
        tracks.push_back (b);
    }
    std::vector<uint8_t> out;
    chunk (out, "MThd", { 0, 1, (uint8_t) (tracks.size() >> 8), (uint8_t) tracks.size(), (uint8_t) (ppq >> 8), (uint8_t) ppq });
    for (auto& t : tracks) chunk (out, "MTrk", t);
    return out;
}

// ---------------------------------------------------------------- analysis
inline const std::vector<int>& scaleSteps (bool minor) { static const std::vector<int> maj { 0,2,4,5,7,9,11 }, mn { 0,2,3,5,7,8,10 }; return minor ? mn : maj; }
inline std::vector<int> scaleOf (Key k) { std::vector<int> s; for (int x : scaleSteps (k.minor)) s.push_back (imod (x + k.tonic, 12)); return s; }
inline bool contains (const std::vector<int>& v, int x) { return std::find (v.begin(), v.end(), x) != v.end(); }

inline Key detectKey (const std::vector<Note>& notes)
{
    static const double MAJ[12] = { 6.35,2.23,3.48,2.33,4.38,4.09,2.52,5.19,2.39,3.66,2.29,2.88 };
    static const double MIN[12] = { 6.33,2.68,3.52,5.38,2.60,3.53,2.54,4.75,3.98,2.69,3.34,3.17 };
    double h[12] = {};
    for (const auto& n : notes) h[n.p % 12] += n.d;
    auto corr = [] (const double* a, const double* b) { double ma = 0, mb = 0; for (int i = 0; i < 12; ++i) { ma += a[i]; mb += b[i]; } ma /= 12; mb /= 12;
        double n = 0, da = 0, db = 0; for (int i = 0; i < 12; ++i) { n += (a[i] - ma) * (b[i] - mb); da += (a[i] - ma) * (a[i] - ma); db += (b[i] - mb) * (b[i] - mb); }
        return n / std::sqrt (da * db > 0 ? da * db : 1); };
    Key best; double bs = -2;
    for (int k = 0; k < 12; ++k)
        for (int m = 0; m < 2; ++m)
        {
            double rot[12]; const double* prof = m ? MIN : MAJ;
            for (int i = 0; i < 12; ++i) rot[i] = prof[imod (i - k, 12)];
            const double s = corr (h, rot);
            if (s > bs) { bs = s; best.tonic = k; best.minor = m == 1; }
        }
    return best;
}

inline std::string chordName (int root, const std::vector<int>& iv, int tonic = -1, bool minor = false)
{
    const char* rootName = tonic < 0 ? noteName (root) : noteNameIn (root, tonic, minor);
    std::set<int> s; for (int x : iv) s.insert (imod (x, 12));
    std::string key; for (int x : s) { if (! key.empty()) key += ','; key += std::to_string (x); }
    static const std::map<std::string, std::string> table {
        { "0,4,7", "" }, { "0,3,7", "m" }, { "0,3,6", "dim" }, { "0,4,8", "aug" }, { "0,5,7", "sus4" }, { "0,2,7", "sus2" }, { "0,4,7,11", "maj7" },
        { "0,3,7,10", "m7" }, { "0,4,7,10", "7" }, { "0,3,6,10", "m7b5" }, { "0,2,4,7", "add9" }, { "0,2,3,7", "madd9" }, { "0,2,4,7,11", "maj9" },
        { "0,2,3,7,10", "m9" }, { "0,2,4,7,10", "9" }, { "0,2,4,5,7,11", "maj11" }, { "0,2,3,5,7,10", "m11" }, { "0,7", "5" }, { "0,4,11", "maj7" },
        { "0,3,10", "m7" }, { "0,2,4,11", "maj9" }, { "0,2,3,10", "m9" }, { "0,2,5,7", "sus24" }, { "0,2,5,7,10", "9sus4" }, { "0,2,4,5,7", "add11" },
        { "0,2,3,5,10", "m11" }, { "0,2,4,5,11", "maj11" } };
    auto it = table.find (key);
    if (it != table.end()) return std::string (rootName) + it->second;
    auto has = [&] (int x) { return s.count (x) > 0; };
    return std::string (rootName) + (has (3) ? "m" : "") + (has (10) ? "7" : has (11) ? "maj7" : "") + (has (2) ? "(9)" : "");
}

struct ChordType { const char* q; std::vector<int> iv; };
inline const std::vector<ChordType>& chordTypes()
{
    static const std::vector<ChordType> t { { "", {0,4,7} }, { "m", {0,3,7} }, { "dim", {0,3,6} }, { "sus4", {0,5,7} }, { "sus2", {0,2,7} },
        { "maj7", {0,4,7,11} }, { "m7", {0,3,7,10} }, { "7", {0,4,7,10} }, { "m7b5", {0,3,6,10} } };
    return t;
}

inline std::vector<Chord> detectChords (const std::array<std::vector<Note>, kNumRoles>& parts, int bars, Key key)
{
    struct W { Note n; float w; };
    std::vector<W> harm;
    const int roles[] = { kChords, kBass, kArp, kMelody };
    for (int r : roles) for (const auto& n : parts[(size_t) r]) harm.push_back ({ n, r == kMelody ? 0.5f : r == kBass ? 1.4f : 1.0f });
    const auto scale = scaleOf (key);
    struct Fit { double sc, norm; int root; std::vector<int> iv; bool ok; };
    auto fit = [&] (double s0, double len) {
        double h[12] = {}; const Note* low = nullptr;
        for (const auto& w : harm) { const double ov = std::min ((double) w.n.t + w.n.d, s0 + len) - std::max ((double) w.n.t, s0); if (ov > 0) { h[w.n.p % 12] += ov * w.w; if (ov >= std::min (0.5, len * 0.25) && (! low || w.n.p < low->p)) low = &w.n; } }
        double tot = 0; for (double x : h) tot += x;
        Fit best { 0, 0, 0, {}, false };
        if (tot < 0.05) return best;
        for (int r = 0; r < 12; ++r)
            for (const auto& ct : chordTypes())
            {
                std::vector<int> pcs; for (int x : ct.iv) pcs.push_back (imod (r + x, 12));
                double sc = 0; for (int pc = 0; pc < 12; ++pc) sc += contains (pcs, pc) ? h[pc] : -0.6 * h[pc];
                if (low && low->p % 12 == r) sc += 0.3 * tot;
                bool diat = true; for (int pc : pcs) diat = diat && contains (scale, pc);
                if (diat) sc += 0.15 * tot;
                sc -= 0.04 * tot * ((double) ct.iv.size() - 3);
                if (std::strcmp (ct.q, "dim") == 0 || std::strncmp (ct.q, "sus", 3) == 0) sc -= 0.1 * tot;
                if (! best.ok || sc > best.sc) best = { sc, sc / tot, r, ct.iv, true };
            }
        return best;
    };
    std::vector<Chord> out;
    auto push = [&] (float s0, float len, const Fit& f) {
        if (f.ok) out.push_back ({ s0, len, f.root, f.iv });
        else if (! out.empty()) { Chord c = out.back(); c.start = s0; c.len = len; out.push_back (c); }
        else out.push_back ({ s0, len, key.tonic, key.minor ? std::vector<int> { 0,3,7 } : std::vector<int> { 0,4,7 } });
    };
    for (int b = 0; b < bars; ++b)
    {
        const float s0 = (float) b * 4;
        const Fit whole = fit (s0, 4), a = fit (s0, 2), c = fit (s0 + 2, 2);
        const bool differ = a.ok && c.ok && (a.root != c.root || a.iv != c.iv);
        if (whole.ok && differ && (a.norm + c.norm) / 2 > whole.norm + 0.15) { push (s0, 2, a); push (s0 + 2, 2, c); }
        else push (s0, 4, whole);
    }
    std::vector<Chord> merged;
    for (const auto& c : out) { if (! merged.empty() && merged.back().root == c.root && merged.back().iv == c.iv) merged.back().len += c.len; else merged.push_back (c); }
    return merged;
}

// Track roles for a multi-track file.
inline std::vector<int> assignRoles (const std::vector<MidiTrack>& tracks)
{
    struct Info { size_t i; double avg, poly; bool drum, arp; size_t n; };
    std::vector<Info> info;
    for (size_t i = 0; i < tracks.size(); ++i)
    {
        const auto& ns = tracks[i].notes;
        double avg = 0; for (auto& n : ns) avg += n.p; avg /= (double) ns.size();
        int poly = 0; for (size_t j = 1; j < ns.size(); ++j) if (std::fabs (ns[j].t - ns[j - 1].t) < 0.02f) ++poly;
        std::string lname; for (char c : tracks[i].name) lname += (char) std::tolower ((unsigned char) c);
        const bool drum = tracks[i].ch == 9 || lname.find ("drum") != std::string::npos || lname.find ("perc") != std::string::npos || lname.find ("kit") != std::string::npos;
        const double span = std::max (1.0, (double) ns.back().t + ns.back().d - ns.front().t);
        double md = 0; for (auto& n : ns) md += n.d; md /= (double) ns.size();
        double sd = 0; for (auto& n : ns) sd += (n.d - md) * (n.d - md); sd = std::sqrt (sd / (double) ns.size());
        const bool arp = lname.find ("arp") != std::string::npos || ((double) ns.size() / span > 1.8 && sd < md * 0.35 && md <= 0.5);
        info.push_back ({ i, avg, (double) poly / (double) ns.size(), drum, arp, ns.size() });
    }
    std::vector<int> roles (tracks.size(), -1);
    for (auto& x : info) if (x.drum) roles[x.i] = kDrums;
    const Info* bass = nullptr;
    for (auto& x : info) if (! x.drum && x.avg < 55 && (! bass || x.avg < bass->avg)) bass = &x;
    if (bass) roles[bass->i] = kBass;
    for (auto& x : info) if (roles[x.i] < 0 && ! x.drum && x.arp && x.poly <= 0.3) roles[x.i] = kArp;
    const Info* chordT = nullptr;
    for (auto& x : info) if (roles[x.i] < 0 && ! x.drum && x.poly > 0.3 && (! chordT || (double) x.n * x.poly > (double) chordT->n * chordT->poly)) chordT = &x;
    if (chordT) roles[chordT->i] = kChords;
    const Info* mel = nullptr;
    for (auto& x : info) if (roles[x.i] < 0 && ! x.drum && x.poly <= 0.3 && (! mel || x.avg > mel->avg)) mel = &x;
    if (mel) roles[mel->i] = kMelody;
    for (auto& x : info) if (roles[x.i] < 0 && ! x.drum) roles[x.i] = x.poly > 0.3 ? kChords : kMelody;
    return roles;
}

// Finish a Source whose parts are filled: trim to bars, key, chords.
inline void finishSource (Source& s, int maxBars = 16)
{
    float start = 1e9f, end = 0;
    for (auto& part : s.parts) for (auto& n : part) { start = std::min (start, n.t); end = std::max (end, n.t + n.d); }
    if (start > end) { s.valid = false; return; }
    start = std::floor (start / 4) * 4;
    for (auto& part : s.parts)
    {
        std::vector<Note> keep;
        for (auto n : part) { n.t -= start; if (n.t < maxBars * 4) keep.push_back (n); }
        std::sort (keep.begin(), keep.end(), [] (const Note& a, const Note& b) { return a.t < b.t; });
        part = std::move (keep);
    }
    s.bars = clampv ((int) std::ceil (std::min (end - start, (float) maxBars * 4) / 4 - 0.05f), 1, maxBars);
    std::vector<Note> harm;
    for (int r : { kChords, kBass, kMelody, kArp }) harm.insert (harm.end(), s.parts[(size_t) r].begin(), s.parts[(size_t) r].end());
    s.key = detectKey (harm);
    s.chords = detectChords (s.parts, s.bars, s.key);
    // relative major / minor share notes: let the first / last chords and the bass decide
    Key rel = s.key.minor ? Key { imod (s.key.tonic + 3, 12), false } : Key { imod (s.key.tonic + 9, 12), true };
    auto vote = [&] (Key k) {
        double v = 0;
        if (! s.chords.empty()) { if (s.chords.front().root == k.tonic) v += 2; if (s.chords.back().root == k.tonic) v += 1; }
        double bh[12] = {}; for (auto& n : s.parts[kBass]) bh[n.p % 12] += n.d;
        if (bh[k.tonic] > bh[(k.tonic + 7) % 12]) v += 0.5;
        for (auto& c : s.chords) if (c.root == k.tonic) v += 0.3 * c.len / 4;
        return v; };
    if (vote (rel) > vote (s.key)) { s.key = rel; s.chords = detectChords (s.parts, s.bars, s.key); }
    s.valid = true;
}

inline Source sourceFromMidi (const MidiFile& m, const std::string& name)
{
    Source s; s.name = name; s.bpm = m.bpm;
    const auto roles = assignRoles (m.tracks);
    for (size_t i = 0; i < m.tracks.size(); ++i) if (roles[i] >= 0) s.parts[(size_t) roles[i]].insert (s.parts[(size_t) roles[i]].end(), m.tracks[i].notes.begin(), m.tracks[i].notes.end());
    finishSource (s);
    return s;
}

// Notes played into the plugin on one MPC track: split into chords / bass / melody.
inline void splitKeys (const std::vector<Note>& notes, std::array<std::vector<Note>, kNumRoles>& parts)
{
    for (size_t i = 0; i < notes.size(); ++i)
    {
        const Note& n = notes[i];
        std::vector<int> group;                                  // pitches starting with this note
        for (const auto& m : notes) if (std::fabs (m.t - n.t) < 0.06f) group.push_back (m.p);
        std::sort (group.begin(), group.end());
        if (group.size() >= 3)
        {
            const bool lowest = n.p == group[0] && group[1] - group[0] >= 7 && n.p < 55;   // a bass note under a chord
            parts[lowest ? kBass : kChords].push_back (n);
        }
        else if (n.p < 50) parts[kBass].push_back (n);
        else parts[kMelody].push_back (n);
    }
}

// ---------------------------------------------------------------- harmony helpers
inline int extLevel (const char* ext) { return ! std::strcmp (ext, "seven") ? 4 : ! std::strcmp (ext, "nine") ? 5 : ! std::strcmp (ext, "eleven") ? 6 : 3; }
inline Chord degreeChord (Key key, int deg, int notesCount)
{
    const auto& sc = scaleSteps (key.minor);
    const int root = sc[(size_t) imod (deg, 7)];
    Chord c; c.root = imod (root + key.tonic, 12);
    for (int i = 0; i < notesCount; ++i) { const int k = deg + 2 * i; c.iv.push_back (sc[(size_t) imod (k, 7)] + 12 * (int) std::floor ((double) k / 7) - root); }
    return c;
}
inline int degreeOf (Key key, int root) { const auto s = scaleOf (key); auto it = std::find (s.begin(), s.end(), imod (root, 12)); return it == s.end() ? -1 : (int) (it - s.begin()); }

inline Chord enrich (Chord c, Key key, const char* ext, Rng& r, float complexity)
{
    const int deg = degreeOf (key, c.root);
    const bool isMinor = contains (c.iv, 3) && ! contains (c.iv, 4);
    if (deg >= 0 && c.iv.size() == 3 && (c.iv[1] == 3 || c.iv[1] == 4))
    {
        const int lvl = extLevel (ext);
        const int extra = complexity > 0.66f && r() < complexity ? 1 : complexity < 0.25f ? -1 : 0;
        const int n2 = clampv (lvl + extra, 3, 6);
        Chord d = degreeChord (key, deg, n2); d.start = c.start; d.len = c.len; c = d;
    }
    if (! std::strcmp (ext, "add9") && ! contains (c.iv, 14) && ! contains (c.iv, 2))
    { std::vector<int> v; for (int x : c.iv) if (x < 10 || x > 11) v.push_back (x); v.push_back (14); c.iv = v; }
    if (! std::strcmp (ext, "sus") && r() < 0.35 + 0.3 * complexity && ! isMinor)
        for (auto& x : c.iv) if (x == 4) x = r() < 0.5 ? 5 : 2;
    return c;
}

inline std::vector<Chord> reharm (const std::vector<Chord>& chords, Key key, float wild, Rng& r)
{
    std::vector<Chord> out;
    for (size_t i = 0; i < chords.size(); ++i)
    {
        Chord nc = chords[i];
        const int deg = degreeOf (key, nc.root);
        if (deg >= 0 && r() < wild * 0.55)
        {
            std::vector<int> opts { imod (deg + 5, 7), imod (deg + 2, 7) };
            if (deg == 4) opts.push_back (6);
            const Chord d = degreeChord (key, r.pick (opts), 3); nc.root = d.root; nc.iv = d.iv;
        }
        else if (! key.minor && deg == 3 && r() < wild * 0.5) nc.iv = { 0, 3, 7 };
        else if (! key.minor && deg == 4 && r() < wild * 0.35) { nc.root = imod (key.tonic + 10, 12); nc.iv = { 0, 4, 7 }; }
        const Chord& next = chords[(i + 1) % chords.size()];
        if (wild > 0.45f && nc.len >= 4 && r() < (wild - 0.35) * 0.6)
        {
            const float half = nc.len / 2;
            Chord a = nc; a.len = half; out.push_back (a);
            out.push_back ({ nc.start + half, half, imod (next.root + 7, 12), { 0, 4, 7, 10 } });
            continue;
        }
        out.push_back (nc);
    }
    return out;
}

inline std::vector<int> voice (const Chord& chord, const std::string& style, int center, const std::vector<int>* prev)
{
    auto rootP = [&] (int c) { int p = chord.root + 12 * (int) std::floor (c / 12.0); while (p > c + 6) p -= 12; while (p < c - 6) p += 12; return p; };
    if (style == "power")
    {
        const int rp = rootP (center - 5);
        std::vector<int> set { rp, rp + 7, rp + 12 };
        for (int x : chord.iv) if (x == 3 || x == 4) { set.push_back (rp + 12 + x); break; }
        if (contains (chord.iv, 14) || contains (chord.iv, 2)) set.push_back (rp + 14);
        return set;
    }
    std::vector<int> tones = chord.iv;
    if (style == "rootless" && tones.size() >= 4)
    { std::vector<int> t; for (int x : tones) if (x != 0 && ! (x == 7 && tones.size() > 4)) t.push_back (x); tones = t; }
    std::vector<std::vector<int>> cands;
    for (size_t inv = 0; inv < tones.size(); ++inv)
    {
        std::vector<int> t; for (size_t i = 0; i < tones.size(); ++i) t.push_back (tones[i] + (i < inv ? 12 : 0));
        std::sort (t.begin(), t.end());
        for (int o = -2; o <= 2; ++o)
        {
            const int base = rootP (center) + o * 12;
            std::vector<int> set; double mid = 0; for (int x : t) { set.push_back (base + x); mid += base + x; } mid /= (double) set.size();
            if (std::fabs (mid - center) > 9) continue;
            cands.push_back (set);
        }
    }
    std::vector<int> best;
    if (cands.empty()) for (int x : tones) best.push_back (rootP (center) + x);
    else
    {
        double bc = 1e18;
        for (auto& set : cands)
        {
            double mid = 0; for (int x : set) mid += x; mid /= (double) set.size();
            double cost = std::fabs (mid - center) * 0.6;
            if (prev && ! prev->empty())
            { std::vector<int> sp = *prev; std::sort (sp.begin(), sp.end()); for (size_t i = 0; i < set.size(); ++i) cost += std::abs (set[i] - sp[std::min (i, sp.size() - 1)]) * 0.5; }
            if (cost < bc) { bc = cost; best = set; }
        }
    }
    std::sort (best.begin(), best.end());
    if (style == "spread" && best.size() >= 3)
    {
        std::vector<int> s = best; s[s.size() - 2] -= 12; const int low = rootP (center - 14);
        best = { low }; for (int x : s) if (x > low) best.push_back (x); std::sort (best.begin(), best.end());
    }
    if (style == "drop2" && best.size() >= 4) { best[best.size() - 2] -= 12; std::sort (best.begin(), best.end()); }
    best.erase (std::unique (best.begin(), best.end()), best.end());
    return best;
}

inline const Chord& chordAt (const std::vector<Chord>& chords, float t)
{
    for (const auto& c : chords) if (t >= c.start - 1e-4f && t < c.start + c.len - 1e-4f) return c;
    return chords.back();
}
inline std::vector<int> chordPcs (const Chord& c) { std::vector<int> v; for (int x : c.iv) v.push_back (imod (x + c.root, 12)); return v; }
inline int nearestIn (int p, const std::vector<int>& pcs) { int best = p, bd = 99; for (int o = -12; o <= 12; ++o) if (contains (pcs, imod (p + o, 12)) && std::abs (o) < bd) { bd = std::abs (o); best = p + o; } return best; }
inline int stepScale (int p, int steps, const std::vector<int>& scale)
{
    int q = p; const int dir = steps > 0 ? 1 : -1;
    for (int i = 0; i < std::abs (steps); ++i) { q += dir; int guard = 0; while (! contains (scale, imod (q, 12)) && ++guard < 12) q += dir; }
    return q;
}

struct Gen { std::vector<Note> notes; std::string desc; };

// ---------------------------------------------------------------- generators
inline Gen genChords (const std::vector<Chord>& chords, const Preset& P, const Options& o, Rng& r)
{
    const int nR = (int) P.chordRhythms.size();
    const int ri = (o.variant + (r() < 0.3 ? 1 : 0)) % nR;
    const auto& pat = P.chordRhythms[(size_t) ri];
    std::string style = P.voicing;
    if (o.wild > 0.7f && r() < 0.3) style = r.pick (std::vector<std::string> { "close", "spread", "drop2", "rootless" });
    Gen g; std::vector<int> prev; std::map<const Chord*, std::vector<int>> voiced;
    auto voicedFor = [&] (const Chord& c) -> const std::vector<int>& {
        auto it = voiced.find (&c);
        if (it == voiced.end()) { prev = voice (c, style, P.chordCenter, prev.empty() ? nullptr : &prev); it = voiced.emplace (&c, prev).first; }
        return it->second; };
    const float total = (float) o.bars * 4;
    for (int bar = 0; bar < o.bars; ++bar)
    {
        const auto& bpat = (o.wild > 0.5f && r() < (o.wild - 0.4) * 0.5) ? P.chordRhythms[(size_t) (r() * nR) % (size_t) nR] : pat;
        for (const auto& [s16, l16] : bpat)
        {
            const float t = (float) bar * 4 + (float) s16 / 4; float d = (float) l16 / 4;
            const Chord& c = chordAt (chords, t);
            const bool pushNext = P.anticipate && s16 + l16 >= 16;
            if (pushNext) { const Chord& nc = chordAt (chords, (float) bar * 4 + 4); if (&nc != &c && t + d >= (float) bar * 4 + 4 - 1e-4f) d -= 0.25f; }
            const float cEnd = c.start + c.len; if (t + d > cEnd + 1e-4f && cEnd > t) d = cEnd - t;
            for (int p : voicedFor (c)) g.notes.push_back ({ t, d * 0.96f, p, (float) (78 + (s16 % 4 == 0 ? 10 : 0)), 0 });
            if (pushNext)
            {
                const Chord& nc = chordAt (chords, (float) bar * 4 + 4);
                if (&nc != &c && (float) bar * 4 + 4 < total) for (int p : voicedFor (nc)) g.notes.push_back ({ (float) bar * 4 + 3.75f, 0.25f, p, 82, 0 });
            }
        }
    }
    static const char* grooves[] = { "groove A", "groove B", "groove C" };
    g.desc = style + ", " + grooves[ri % 3];
    return g;
}

inline Gen genBass (const std::vector<Chord>& chords, const Preset& P, const Options& o, Rng& r, const std::vector<int>& scale)
{
    const int nB = (int) P.bass.size();
    const auto& pat0 = P.bass[(size_t) ((o.variant + 1) % nB)];
    const int lowC = 33;
    auto rootLow = [&] (int pc) { int p = lowC + imod (pc - lowC % 12, 12); if (p > 45) p -= 12; return p; };
    Gen g;
    for (int bar = 0; bar < o.bars; ++bar)
    {
        const auto& pat = (o.wild > 0.4f && r() < o.wild * 0.4) ? P.bass[(size_t) (r() * nB) % (size_t) nB] : pat0;
        for (const auto& h : pat)
        {
            const float t = (float) bar * 4 + (float) h.s16 / 4; const Chord& c = chordAt (chords, t); const int rp = rootLow (c.root);
            int p = rp;
            if (h.tone == 'O') p = rp + 12; else if (h.tone == '5') p = rp + 7; else if (h.tone == '3') p = rp + (contains (c.iv, 3) ? 3 : 4);
            else if (h.tone == '7') p = rp + (contains (c.iv, 10) ? 10 : contains (c.iv, 11) ? 11 : 12);
            else if (h.tone == 'A')
            {
                const Chord& nc = chordAt (chords, std::min (t + 0.5f, (float) o.bars * 4 - 0.01f)); const int nr = rootLow (nc.root);
                p = r() < 0.5 ? nr - 1 : nr + 2; if (! contains (scale, imod (p, 12)) && r() < 0.5) p = nr - 2;
            }
            if (o.complexity > 0.6f && r() < (o.complexity - 0.5) * 0.5 && h.tone == 'R') p = rp + r.pickInt ({ 12, 7, 12 });
            float d = (float) h.l16 / 4 * 0.92f; const float cEnd = c.start + c.len; if (t + d > cEnd && cEnd > t) d = std::max (0.2f, cEnd - t);
            g.notes.push_back ({ t, d, p, (float) (96 + (h.s16 % 4 == 0 ? 8 : -6)), 1 });
            if (! std::strcmp (P.bassStyle, "808 glide") && r() < 0.15 + 0.35 * o.wild && d >= 1)
                g.notes.push_back ({ t + d * 0.6f, d * 0.4f, p + r.pickInt ({ 12, -5, 7, 12 }), 92, 1 });
        }
    }
    g.desc = P.bassStyle;
    return g;
}

inline Gen genMelody (const std::vector<Chord>& chords, const Preset& P, const Options& o, Rng& r, const std::vector<int>& scale)
{
    const auto& M = P.melody;
    std::vector<int> pent; for (size_t i = 0; i < scale.size(); ++i) if (! M.pentatonic || (i != 3 && i != 6)) pent.push_back (scale[i]);
    auto motif = [&]() { std::vector<int> ev; const double dens = clampv (M.density * (0.7 + o.complexity * 0.6), 0.15, 0.95);
        for (int s = 0; s < 16; ++s) { const double strong = s % 4 == 0 ? 0.9 : s % 2 == 0 ? 0.55 : 0.3; if (r() < dens * strong) ev.push_back (s); }
        if (ev.empty()) { ev.push_back (0); }
        return ev; };
    const auto A = motif(), B = motif();
    Gen g;
    int p = nearestIn (M.center, chordPcs (chordAt (chords, 0)));
    const char* form = M.hook ? "AABA" : "ABAC";
    std::vector<int> shapeA; bool haveA = false;
    for (int bar = 0; bar < o.bars; ++bar)
    {
        const char tag = form[bar % 4];
        const std::vector<int> steps = tag == 'B' ? B : tag == 'C' ? motif() : A;
        const bool reuse = tag == 'A' && haveA && r() > o.wild * 0.6;
        std::vector<int> pitches;
        for (size_t i = 0; i < steps.size(); ++i)
        {
            const int s = steps[i];
            const float t = (float) bar * 4 + (float) s / 4; const auto ct = chordPcs (chordAt (chords, t));
            const int nextS = i + 1 < steps.size() ? steps[i + 1] : 16;
            const float d = (float) (nextS - s) / 4 * (r() < 0.8 ? 0.9f : 0.5f);
            if (reuse && i < shapeA.size())
            {
                int q = shapeA[i]; if (s % 4 == 0 && ! contains (ct, imod (q, 12))) q = nearestIn (q, ct);
                pitches.push_back (q); g.notes.push_back ({ t, d, q, (float) (90 + (s % 4 ? -8 : 6)), 2 }); continue;
            }
            if (s % 4 == 0) p = nearestIn (p + (r() < M.leap ? r.pickInt ({ -5, 5, 7, -7 }) : r.pickInt ({ -2, -1, 1, 2 })), ct);
            else p = stepScale (p, r() < M.leap ? r.pickInt ({ -3, 3 }) : r.pickInt ({ -1, 1, -1, 1, 2, -2 }), pent);
            if (p > M.center + M.range / 2) { p = stepScale (p, -3, pent); }
            if (p < M.center - M.range / 2) { p = stepScale (p, 3, pent); }
            pitches.push_back (p); g.notes.push_back ({ t, d, p, (float) (90 + (s % 4 ? -8 : 6)), 2 });
        }
        if (tag == 'A' && ! haveA) { shapeA = pitches; haveA = true; }
    }
    g.desc = M.hook ? "hook melody" : "new melody";
    return g;
}

inline Gen varyMelody (const std::vector<Note>& src, const std::vector<Chord>& chords, const Options& o, Rng& r, const std::vector<int>& scale)
{
    std::vector<Note> sorted = src;
    std::sort (sorted.begin(), sorted.end(), [] (const Note& a, const Note& b) { return a.t < b.t; });
    double center = 0; for (auto& n : sorted) center += n.p; center /= std::max<size_t> (1, sorted.size());
    std::vector<std::string> ops; auto op = [&] (const char* s) { if (std::find (ops.begin(), ops.end(), s) == ops.end()) ops.push_back (s); };
    const bool invert = o.wild > 0.75f && r() < 0.35; if (invert) op ("contour flip");
    Gen g;
    for (size_t i = 0; i < sorted.size(); ++i)
    {
        Note n = sorted[i]; const auto ct = chordPcs (chordAt (chords, n.t));
        if (invert) n.p = nearestIn ((int) std::lround (2 * center - n.p), scale);
        if (r() < o.wild * 0.45) { n.p = stepScale (n.p, r.pickInt ({ -1, 1, -2, 2 }), scale); op ("new notes"); }
        const float s16 = n.t * 4;
        if (std::fabs (s16 - std::round (s16)) < 0.05f && (int) std::lround (s16) % 4 == 0 && ! contains (ct, imod (n.p, 12)) && r() < 0.6) n.p = nearestIn (n.p, ct);
        if (r() < o.wild * 0.15) { n.p += n.p > center ? -12 : 12; op ("octave jumps"); }
        if (r() < o.wild * 0.2 && n.t > 0.25f) { n.t += r() < 0.5 ? -0.25f : 0.25f; op ("displaced rhythm"); }
        if (n.d >= 0.5f && r() < o.complexity * 0.35)
        {
            const float h = n.d / 2; Note a = n; a.d = h * 0.95f; Note b = n; b.t = n.t + h; b.d = h * 0.95f; b.p = stepScale (n.p, r.pickInt ({ 1, -1, 2 }), scale);
            g.notes.push_back (a); g.notes.push_back (b); op ("split notes"); continue;
        }
        if (i + 1 < sorted.size() && r() < (1 - o.complexity) * 0.18) { n.d = sorted[i + 1].t + sorted[i + 1].d - n.t; ++i; op ("merged notes"); }
        g.notes.push_back (n);
    }
    for (size_t i = 0; i < ops.size() && i < 2; ++i) g.desc += (i ? " + " : "") + ops[i];
    if (g.desc.empty()) g.desc = "subtle melody";
    return g;
}

inline Gen varyBassFromSource (const std::vector<Note>& src, const std::vector<Chord>& chords, const Options& o, Rng& r, const std::vector<int>& scale)
{
    Gen g; g.notes = src;
    for (auto& n : g.notes)
    {
        const Chord& c = chordAt (chords, n.t);
        if (r() < o.wild * 0.3) n.p += r.pickInt ({ 12, 7, 0 });
        if (! contains (scale, imod (n.p, 12)) && imod (n.p - c.root, 12) != 0) n.p = nearestIn (n.p, scale);
    }
    g.desc = "source bass, varied";
    return g;
}

inline Gen genArp (const std::vector<Chord>& chords, const Preset& P, const Options& o, Rng& r)
{
    const auto& A = P.arp;
    const float rate = (o.wild > 0.6f && r() < 0.4) ? r.pick (std::vector<float> { 0.25f, 1.0f / 6, 0.5f }) : A.rate;
    static const std::vector<std::string> types { "up", "down", "updown", "random", "pinball" };
    const int base = (int) (std::find (types.begin(), types.end(), std::string (A.type)) - types.begin());
    const std::string type = (o.variant % 2 == 1 || (o.wild > 0.5f && r() < 0.5)) ? types[(size_t) ((o.variant + base + 1) % 5)] : std::string (A.type);
    Gen g; std::vector<int> prev; std::map<const Chord*, std::vector<int>> cache;
    const float total = (float) o.bars * 4; int i = 0;
    for (float t = 0; t < total - 1e-4f; t += rate, ++i)
    {
        const Chord& c = chordAt (chords, t);
        auto it = cache.find (&c);
        if (it == cache.end())
        {
            Chord cc; cc.root = c.root; for (int x : c.iv) if (x < 12) cc.iv.push_back (x);
            const auto v = voice (cc, "close", A.center, prev.empty() ? nullptr : &prev); prev = v;
            std::vector<int> set; for (int oc = 0; oc < A.oct; ++oc) for (int p : v) set.push_back (p + 12 * oc);
            it = cache.emplace (&c, set).first;
        }
        const auto& set = it->second; const int n = (int) set.size(); int idx;
        if (type == "up") idx = i % n; else if (type == "down") idx = n - 1 - (i % n);
        else if (type == "updown") { const int k = i % std::max (1, 2 * n - 2); idx = k < n ? k : 2 * n - 2 - k; }
        else if (type == "pinball") idx = i % 2 == 0 ? 0 : 1 + (i / 2) % std::max (1, n - 1);
        else idx = (int) (r() * n);
        if (o.complexity < 0.3f && i % 4 == 3 && r() < 0.5) continue;
        const bool onBeat = std::fabs (t - std::round (t)) < 1e-4f;
        g.notes.push_back ({ t, rate * A.gate, set[(size_t) clampv (idx, 0, n - 1)], (float) ((onBeat ? 96 : 76) + (int) (r() * 8)), 3 });
    }
    const char* rn = rate == 0.25f ? "1/16" : rate == 0.5f ? "1/8" : std::fabs (rate - 1.0f / 6) < 1e-4f ? "1/16T" : "1/8T";
    g.desc = type + " arp " + rn;
    return g;
}

enum Gm { kKick = 36, kSnare = 38, kClap = 39, kHat = 42, kOpenHat = 46, kPerc = 37, kTom = 45, kCrash = 49 };
inline Gen genDrums (const Preset& P, const Options& o, Rng& r)
{
    const auto& D = P.drums; Gen g;
    const char* kpat = r.pick (D.K);
    std::string hat = D.H;
    if (o.wild > 0.6f && r() < 0.3) hat = r.pick (std::vector<std::string> { "8ths", "16ths", "trap", "offbeat" });
    const bool clapOnSnare = ! std::strcmp (P.name, "K-Pop") || ! std::strcmp (P.name, "Hyperpop");
    for (int bar = 0; bar < o.bars; ++bar)
    {
        const char* k = (o.wild > 0.3f && r() < o.wild * 0.5) ? r.pick (D.K) : kpat;
        auto add = [&] (int note, float s16, float v, float d = 0.2f) { g.notes.push_back ({ (float) bar * 4 + s16 / 4, d, note, v, 9 }); };
        for (int s = 0; s < 16; ++s)
        {
            if (k[s] == 'x') add (kKick, (float) s, 110);
            if (D.S[s] == 'x') { add (kSnare, (float) s, 108); if (clapOnSnare) add (kClap, (float) s, 96); }
            if (D.O[s] == 'x') add (kOpenHat, (float) s, 82);
            if (D.P[s] == 'x' && o.complexity > 0.25f) add (kPerc, (float) s, 70);
            if (hat == "16ths") add (kHat, (float) s, (float) (s % 4 == 0 ? 84 : s % 2 == 0 ? 70 : 56));
            else if ((hat == "8ths" || hat == "trap") && s % 2 == 0) add (kHat, (float) s, (float) (s % 4 == 0 ? 86 : 70));
            else if (hat == "offbeat" && s % 4 == 2) add (kHat, (float) s, 80);
            if (o.complexity > 0.5f && D.S[s] != 'x' && s % 2 == 1 && r() < (o.complexity - 0.5) * 0.25) add (kSnare, (float) s, 42);
        }
        if (hat == "trap")
        {
            const int rolls = 1 + (int) (r() * (1 + o.wild * 2));
            for (int j = 0; j < rolls; ++j)
            {
                const int s = r.pickInt ({ 6, 10, 14, 15, 7 }), div = r.pickInt ({ 3, 4, 6 });
                for (int q = 0; q < div; ++q) g.notes.push_back ({ (float) bar * 4 + (float) s / 4 + (float) q * (0.25f / (float) div) * (div == 3 ? 2 : 1), 0.05f, kHat, (float) (60 + q * 8), 9 });
            }
        }
        if (bar == o.bars - 1 && o.bars > 1 && r() < 0.5 + o.wild * 0.4)
            for (int s = 12; s < 16; ++s) if (r() < 0.6 + o.complexity * 0.3) add (r() < 0.7 ? kSnare : kTom, (float) s, (float) (70 + (s - 12) * 10), 0.1f);
        if (bar == 0) add (kCrash, 0, 92, 1);
    }
    g.desc = hat + " hats";
    return g;
}

inline Gen varyDrumsFromSource (const std::vector<Note>& src, const Options& o, Rng& r)
{
    Gen g;
    for (const auto& n : src)
    {
        if (r() < o.wild * 0.15 && n.p != kKick) continue;
        Note m = n; m.v = clampv (n.v + (float) ((r() - 0.5) * 20), 30.0f, 127.0f); g.notes.push_back (m);
        if ((n.p == 42 || n.p == 44) && r() < o.wild * 0.15) { Note e = n; e.t += 0.125f; e.v = n.v * 0.7f; g.notes.push_back (e); }
    }
    g.desc = "source groove, varied";
    return g;
}

inline void feel (std::vector<Note>& notes, float swing, float hum, Rng& r, bool drum)
{
    for (auto& n : notes)
    {
        const float s16 = n.t * 4; const long nearI = std::lround (s16);
        if (swing > 0 && std::fabs (s16 - (float) nearI) < 0.05f && (nearI & 1)) n.t += swing * 0.0833f;
        if (hum > 0) { if (n.t > 0.02f) n.t += (float) ((r() - 0.5) * hum * (drum ? 0.02 : 0.03)); n.v = clampv (n.v + (float) ((r() - 0.5) * hum * 28), 20.0f, 127.0f); }
        n.t = std::max (0.0f, n.t);
    }
}

// Repeat a shorter source so it fills `bars`.
inline Source loopSource (const Source& s, int bars)
{
    if (! s.valid || bars <= s.bars) return s;
    Source o = s; o.bars = bars; o.chords.clear();
    const float len = (float) s.bars * 4; const int reps = (bars + s.bars - 1) / s.bars;
    for (int r = 0; r < kNumRoles; ++r)
    {
        o.parts[(size_t) r].clear();
        for (int k = 0; k < reps; ++k) for (auto n : s.parts[(size_t) r]) { n.t += (float) k * len; if (n.t < bars * 4) o.parts[(size_t) r].push_back (n); }
    }
    for (int k = 0; k < reps; ++k) for (auto c : s.chords) { c.start += (float) k * len; if (c.start < bars * 4) o.chords.push_back (c); }
    return o;
}

inline Variation makeVariation (const Source* src, const Preset& P, const Options& o, uint32_t seed)
{
    Rng r (seed);
    const Key key = o.key; const auto scale = scaleOf (key);
    std::vector<Chord> base;
    if (src && src->valid && ! src->chords.empty()) base = src->chords;
    else for (int i = 0; i < o.bars; ++i) { Chord d = degreeChord (key, P.prog[(size_t) i % P.prog.size()], 3); d.start = (float) i * 4; d.len = 4; base.push_back (d); }
    base.erase (std::remove_if (base.begin(), base.end(), [&] (const Chord& c) { return c.start >= o.bars * 4; }), base.end());
    if (base.empty()) { Chord d = degreeChord (key, 0, 3); d.start = 0; d.len = (float) o.bars * 4; base.push_back (d); }
    if (! (src && src->valid) && o.bars > (int) P.prog.size() && r() < o.wild)
    {
        const size_t i = (size_t) (r() * (double) base.size()) % base.size();
        const Chord d = degreeChord (key, r.pickInt ({ 1, 2, 3, 5 }), 3); base[i].root = d.root; base[i].iv = d.iv;
    }
    std::vector<Chord> chords = o.modes[kChords] == kVary ? reharm (base, key, o.wild, r) : base;
    for (auto& c : chords) c = enrich (c, key, P.ext, r, o.complexity);

    Variation v; v.chords = chords; v.seed = seed; v.key = key; v.bars = o.bars;
    std::vector<std::string> descs;
    auto has = [&] (int role) { return src && src->valid && ! src->parts[(size_t) role].empty(); };
    auto add = [&] (int role, Gen g, int ch) {
        std::vector<Note> ns; for (auto& n : g.notes) if (n.t < o.bars * 4 && n.d > 0) ns.push_back (n);
        if (ns.empty()) return;
        feel (ns, o.swing, o.humanize, r, role == kDrums);
        Part p; p.role = role; p.ch = ch; p.program = role < 4 ? P.programs[(size_t) role] : 0; p.notes = std::move (ns);
        p.name = std::string (P.name) + " " + roleName (role);
        v.parts.push_back (std::move (p));
        if (! g.desc.empty()) descs.push_back (g.desc); };
    auto keep = [&] (int role) { Gen g; g.notes = src->parts[(size_t) role]; return g; };
    auto mode = [&] (int role) { return o.modes[(size_t) role]; };
    if (mode (kChords) != kOff) add (kChords, mode (kChords) == kKeep && has (kChords) ? keep (kChords) : genChords (chords, P, o, r), 0);
    if (mode (kBass) != kOff) add (kBass, mode (kBass) == kKeep && has (kBass) ? keep (kBass) : (has (kBass) && o.wild < 0.35f ? varyBassFromSource (src->parts[kBass], chords, o, r, scale) : genBass (chords, P, o, r, scale)), 1);
    if (mode (kMelody) != kOff) add (kMelody, mode (kMelody) == kKeep && has (kMelody) ? keep (kMelody) : has (kMelody) ? varyMelody (src->parts[kMelody], chords, o, r, scale) : genMelody (chords, P, o, r, scale), 2);
    if (mode (kArp) != kOff) add (kArp, mode (kArp) == kKeep && has (kArp) ? keep (kArp) : genArp (chords, P, o, r), 3);
    if (mode (kDrums) != kOff) add (kDrums, mode (kDrums) == kKeep && has (kDrums) ? keep (kDrums) : (has (kDrums) && o.wild < 0.4f ? varyDrumsFromSource (src->parts[kDrums], o, r) : genDrums (P, o, r)), 9);
    for (size_t i = 0; i < descs.size() && i < 4; ++i) v.desc += (i ? " | " : "") + descs[i];
    return v;
}

// ---------------------------------------------------------------- the same dream, thinner or fuller (pad corners)
// Both keep the dream recognisable: the same chords, key and groove. Parts set to Keep are left as they were given.
inline bool onGrid (float t, float grid) { const float x = t / grid; return std::fabs (x - std::round (x)) * grid < 0.09f; }   // allows for swing and looseness

inline Variation thinner (Variation v, const std::array<int, kNumRoles>& modes)
{
    for (auto& part : v.parts)
    {
        if (modes[(size_t) part.role] == kKeep) continue;
        std::vector<Note> ns = part.notes, out;
        std::sort (ns.begin(), ns.end(), [] (const Note& a, const Note& b) { return a.t < b.t; });
        if (part.role == kChords)                                // one chord a bar (or where the chord changes), held
        {
            int bar = -1; const Chord* last = nullptr; float at = -9;
            for (auto n : ns)
            {
                const Chord& c = chordAt (v.chords, n.t + 0.05f); const int b = (int) ((n.t + 0.05f) / 4);
                if (n.t - at > 0.06f) { if (b == bar && &c == last) continue; bar = b; last = &c; at = n.t; }
                n.d = std::max (n.d, std::min (c.start + c.len, (float) (b + 1) * 4) - n.t - 0.08f);
                out.push_back (n);
            }
        }
        else if (part.role == kArp) { for (size_t i = 0; i < ns.size(); i += 2) out.push_back (ns[i]); }
        else if (part.role == kDrums)
        {
            for (auto& n : ns)
            {
                const bool hat = n.p == kHat || n.p == kOpenHat || n.p == 44;
                if (n.p == kPerc || (n.p == kSnare && n.v < 60) || (hat && ! onGrid (n.t, 1) && ! (n.p == kOpenHat))) continue;
                out.push_back (n);
            }
        }
        else                                                     // bass and melody: the first note of each bar and the ones on the beat
        {
            int bar = -1; const float grid = part.role == kBass ? 2.0f : 1.0f;
            for (auto& n : ns) { const int b = (int) ((n.t + 0.05f) / 4); if (b == bar && ! onGrid (n.t, grid)) continue; bar = b; out.push_back (n); }
        }
        if (! out.empty()) part.notes = std::move (out);
    }
    return v;
}

inline Variation fuller (Variation v, const std::array<int, kNumRoles>& modes)
{
    const auto scale = scaleOf (v.key); const float total = (float) v.bars * 4;
    for (auto& part : v.parts)
    {
        if (modes[(size_t) part.role] == kKeep) continue;
        std::vector<Note>& ns = part.notes;
        std::sort (ns.begin(), ns.end(), [] (const Note& a, const Note& b) { return a.t < b.t; });
        std::vector<Note> more; const size_t count = ns.size();
        for (size_t i = 0; i < count; ++i)
        {
            Note& n = ns[i];
            const float gap = (i + 1 < count ? ns[i + 1].t : total) - n.t;
            if (part.role == kChords && n.d >= 0.9f)             // hit long chords again halfway
            { const float h = std::round (n.d * 2) / 4; Note b = n; b.t += h; b.d = (n.d - h) * 0.95f; b.v *= 0.8f; n.d = h * 0.95f; if (b.d > 0.1f) more.push_back (b); }
            else if (part.role == kBass && n.d >= 0.45f)         // octave bounce
            { Note b = n; b.t += n.d / 2; b.d = n.d * 0.45f; b.p += 12; b.v *= 0.85f; n.d *= 0.47f; more.push_back (b); }
            else if (part.role == kMelody && gap >= 0.45f)       // a step on the way to the next note
            {
                Note b = n; b.t = n.t + std::max (0.25f, std::round (gap * 2) / 4); b.d = 0.2f; b.v *= 0.82f;
                const int to = i + 1 < count ? ns[i + 1].p : n.p; b.p = stepScale (n.p, to < n.p ? -1 : 1, scale);
                if (onGrid (b.t, 1)) b.p = nearestIn (b.p, chordPcs (chordAt (v.chords, b.t)));
                n.d = std::min (n.d, (b.t - n.t) * 0.95f); if (b.t < total) more.push_back (b);
            }
            else if (part.role == kArp && gap >= 0.16f && (gap > 0.3f || i % 4 == 3))
            { Note b = n; b.t += gap / 2; b.d = std::min (n.d, gap * 0.4f); b.p += 12; b.v *= 0.75f; n.d = std::min (n.d, gap * 0.45f); if (b.p < 108) more.push_back (b); }
        }
        if (part.role == kDrums)
        {
            auto has = [&] (float t) { for (auto& n : ns) if ((n.p == kHat || n.p == kOpenHat || n.p == 44) && std::fabs (n.t - t) < 0.1f) return true; return false; };
            for (int s = 0; s < v.bars * 16; ++s) if (! has ((float) s / 4)) more.push_back ({ (float) s / 4, 0.1f, kHat, (float) (s % 2 ? 50 : 62), 9 });
            for (int b = 0; b < v.bars; ++b)
            {
                more.push_back ({ (float) b * 4 + 2.75f, 0.1f, kSnare, 44, 9 });
                for (int q = 0; q < 3; ++q) more.push_back ({ (float) b * 4 + 3.75f + (float) (q + 1) / 16, 0.05f, kHat, (float) (54 + q * 9), 9 });
            }
        }
        ns.insert (ns.end(), more.begin(), more.end());
        std::sort (ns.begin(), ns.end(), [] (const Note& a, const Note& b) { return a.t < b.t; });
    }
    return v;
}
} // namespace dream
