// Daydream - an MPC instrument plugin by ECHOSCAPE: genre-flavoured MIDI variations, on the MPC.
//
// Put it on a plugin track. It writes 8 variations (chords, bass, melody, arp, drums) of
//   - a loop you capture from the track's own MIDI (Input = Capture Keys / Capture Drums),
//   - a .mid file from "<drive>/Daydream/MIDI In", or
//   - nothing at all: the genre's own progression,
// plays the selected one with its built-in sounds in sync with the MPC's transport, lets the
// pads switch variations live (Input = Pads), and exports .mid files to "<drive>/Daydream/MIDI Out"
// to drop onto MPC tracks. (The MPC ignores plugin MIDI output today; MIDI Out is there for
// hosts and firmware that pass it on.)
//
// MPCe PADS (1.2, MPC Live III and XL, off by default): pads 1 to 8 pick a dream and the corner you strike changes it:
//   closer to your idea, wilder, sparser or busier. The position arrives as MPE (bend and CC 74 on the note's own channel),
//   so the track's MPE must be on too. Without a position a pad plays the plain dream.
// CABLES (1.2): a mod matrix of six patch cables. With no cable plugged in and the pads off, 1.2 plays exactly like 1.1.
//
// Threads: variations are generated on the host's parameter thread (or a small worker for pad
// and capture requests) and handed to the audio thread through a lock-free slot ring.

#include "mpc_plugin.h"
#include "DreamEngine.h"
#include "DreamSynth.h"
#include "dsp/mpe.h"
#include "mpce_pads.h"

#include <atomic>
#include <chrono>
#include <dirent.h>
#include <mutex>
#include <sys/stat.h>
#include <thread>

namespace {

enum P
{
    kOutput = 0, kGenre, kSource, kKey, kBars, kWild, kComplexity, kSwing, kHumanize, kVariation,
    kDream, kEvolve, kExport, kExportAll, kInput, kPadBase, kRecapture,
    kModeChords, kModeBass, kModeMelody, kModeArp, kModeDrums,
    kLvlChords, kLvlBass, kLvlMelody, kLvlArp, kLvlDrums,
    kPlayback, kMidiOut, kStatus, kChordLabel, kVarLabel1,
    // added in 1.1 (new parameters go at the end, so older projects keep loading)
    kStart = kVarLabel1 + 8, kPadsPick, kFilePrev, kFileNext, kListen, kKeyLine, kSaveNote, kSaved,
    // added in 1.2 (the MPE parameters follow these)
    kPads, kPadStyle, kCorner1, kPadCorner = kCorner1 + 4, kPadX, kPadY, kPadPress,
    kLfo1Shape, kLfo1Rate, kLfo2Shape, kLfo2Rate, kCable1, kNowPlaying = kCable1 + 6 * 3, kNumParams
};
constexpr int kCables = 6;
inline int cableP (int c, int k) { return kCable1 + c * 3 + k; }          // k: 0 source, 1 target, 2 amount
// what a pad corner does to the dream. The first four are takes of their own, the last two leave parts out.
enum Feel { kPlain = 0, kCloser, kWilder, kSparser, kBusier, kTakes, kNoDrums = kTakes, kJustDrums };
const std::vector<std::string> kFeelNames { "Closer", "Wilder", "Sparser", "Busier", "No Drums", "Just Drums" };
enum CornerShown { kShowOff = 0, kShowReady, kShowCorner };                // Pad Corner readout: off, ready, then the four corners
enum Src { kSOff = 0, kSLfo1, kSLfo2, kSLoop, kSBar, kSKick, kSPress, kSPadX, kSPadY, kSWheel, kNumSrc };
const std::vector<std::string> kSrcNames { "Off", "LFO 1", "LFO 2", "Loop Position", "Each Bar", "Kick Drum", "Pad Press", "Pad Left-Right", "Pad Up-Down", "Mod Wheel" };
enum Dst { kDOff = 0, kDDream, kDChords, kDBass, kDMelody, kDArp, kDDrums, kDVolume, kDBright, kDPitch, kDLength, kNumDst };
const std::vector<std::string> kDstNames { "Off", "Dream", "Chords Level", "Bass Level", "Melody Level", "Arp Level", "Drums Level", "Volume", "Brightness", "Pitch", "Note Length" };
const std::vector<std::string> kLfoShapes { "Sine", "Triangle", "Ramp Up", "Ramp Down", "Square", "Random", "Drift" };
const std::vector<std::string> kLfoRates { "1/16", "1/8", "1/4", "1/2", "1 Bar", "2 Bars", "4 Bars", "8 Bars" };
constexpr double kLfoBeats[] { 0.25, 0.5, 1, 2, 4, 8, 16, 32 };

float hash01 (int64_t n, uint32_t salt) { uint32_t h = (uint32_t) (n * 2654435761LL) ^ salt; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16; return (float) (h >> 8) / 16777215.0f; }

// An LFO is worked out from the song position alone, so a loop sounds the same every time round. -1..1
float lfo (int shape, double beats, double ppq, uint32_t salt)
{
    const double at = ppq / beats; const int64_t n = (int64_t) std::floor (at); const float x = (float) (at - (double) n);
    switch (shape)
    {
        case 0: return dream::fastSin (x);
        case 1: return x < 0.25f ? 4 * x : x < 0.75f ? 2 - 4 * x : 4 * x - 4;
        case 2: return 2 * x - 1;
        case 3: return 1 - 2 * x;
        case 4: return x < 0.5f ? 1.0f : -1.0f;
        case 5: return hash01 (n, salt) * 2 - 1;
        default: { const float a = hash01 (n, salt), b = hash01 (n + 1, salt), e = x * x * (3 - 2 * x); return (a + (b - a) * e) * 2 - 1; }
    }
}
enum Input { kInputOff = 0, kInputPads, kInputKeys, kInputDrums };      // 1.0's Input knob: still accepted, passed on to Start From / Pads Pick
enum Start { kStartStyle = 0, kStartKeys, kStartDrums, kStartFile, kStartDream };
constexpr int kMaxFiles = 512;
constexpr int kSlots = 4;
constexpr int kMaxCapture = 2048;

std::string parentDir (const std::string& p) { const size_t i = p.find_last_of ('/'); return (i == std::string::npos || i == 0) ? std::string() : p.substr (0, i); }
std::string baseName (const std::string& p) { const size_t i = p.find_last_of ('/'); return i == std::string::npos ? p : p.substr (i + 1); }
std::string stem (const std::string& p) { std::string n = baseName (p); const size_t d = n.find_last_of ('.'); return d == std::string::npos ? n : n.substr (0, d); }
std::string lower (std::string s) { for (auto& c : s) c = (char) std::tolower ((unsigned char) c); return s; }

void findMidi (const std::string& dir, std::vector<std::string>& out, int depth = 0)
{
    if (depth > 3 || out.size() >= kMaxFiles) return;
    DIR* d = opendir (dir.c_str());
    if (! d) return;
    std::vector<std::string> files, dirs;
    while (dirent* e = readdir (d))
    {
        const std::string n = e->d_name;
        if (n.empty() || n[0] == '.') continue;
        const std::string full = dir + "/" + n;
        struct stat st {};
        if (stat (full.c_str(), &st) != 0) continue;
        if (S_ISDIR (st.st_mode)) dirs.push_back (full);
        else { const std::string l = lower (n); if (l.size() > 4 && (l.compare (l.size() - 4, 4, ".mid") == 0 || (l.size() > 5 && l.compare (l.size() - 5, 5, ".midi") == 0))) files.push_back (full); }
    }
    closedir (d);
    std::sort (files.begin(), files.end()); std::sort (dirs.begin(), dirs.end());
    for (auto& f : files) { if (out.size() >= kMaxFiles) return; out.push_back (f); }
    for (auto& s : dirs) findMidi (s, out, depth + 1);
}

bool readAll (const std::string& path, std::vector<uint8_t>& out)
{
    out.clear();
    std::FILE* f = std::fopen (path.c_str(), "rb");
    if (! f) return false;
    uint8_t buf[16384]; size_t n;
    while ((n = std::fread (buf, 1, sizeof (buf), f)) > 0 && out.size() < (4u << 20)) out.insert (out.end(), buf, buf + n);
    std::fclose (f);
    return ! out.empty();
}

uint32_t hashText (const std::string& s) { uint32_t h = 2166136261u; for (char c : s) h = (h ^ (uint8_t) c) * 16777619u; return h; }

// what the audio thread plays
struct Ev { float t, d; uint8_t p, v, role; };
struct PlaySet { std::array<std::array<std::vector<Ev>, 8>, kTakes> vars; float lengthBeats = 32; };

} // namespace

class Daydream : public mpc::Plugin
{
public:
    Daydream() : mpc::Plugin (makeInfo())
    {
        std::vector<std::string> genres; for (auto& p : dream::presets()) genres.push_back (p.name);
        std::vector<std::string> keys { "Auto" };
        for (int m = 0; m < 2; ++m) for (int k = 0; k < 12; ++k) keys.push_back (std::string (dream::noteName (k)) + (m ? " min" : " maj"));
        const std::vector<std::string> modes { "Change", "Keep", "Off" };

        addParam (mpc::floatParam ("output", "Volume", -24.0f, 12.0f, 0.0f, "dB", 1));
        addParam (mpc::choiceParam ("genre", "Style", genres, 0));
        addParam (mpc::intParam ("source", "MIDI File", 0, kMaxFiles, 0));
        addParam (mpc::choiceParam ("key", "Key", keys, 0));
        addParam (mpc::choiceParam ("bars", "Length", { "Auto", "4", "8", "16" }, 2));
        addParam (mpc::floatParam ("wild", "Wild", 0.0f, 100.0f, 45.0f, "%", 0));
        addParam (mpc::floatParam ("complexity", "Busy", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam (mpc::floatParam ("swing", "Swing", 0.0f, 100.0f, 0.0f, "%", 0));
        addParam (mpc::floatParam ("humanize", "Loose", 0.0f, 100.0f, 15.0f, "%", 0));
        addParam (mpc::intParam ("variation", "Dream", 1, 8, 1));
        addParam (mpc::boolParam ("dream", "New Dreams", false));
        addParam (mpc::boolParam ("evolve", "More Like This", false));
        addParam (mpc::boolParam ("export", "Save", false));
        addParam (mpc::boolParam ("export_all", "Save All", false));
        addParam (mpc::choiceParam ("input", "Input", { "Off", "Pads", "Capture Keys", "Capture Drums" }, 0));
        addParam (mpc::intParam ("pad_base", "First Pad", 0, 116, 36));
        addParam (mpc::boolParam ("recapture", "Start Over", false));
        for (int r = 0; r < dream::kNumRoles; ++r)
            addParam (mpc::choiceParam ((lower (dream::roleName (r)) + "_mode").c_str(), (std::string (dream::roleName (r)) + " Mode").c_str(), modes, 0));
        for (int r = 0; r < dream::kNumRoles; ++r)
            addParam (mpc::floatParam ((lower (dream::roleName (r)) + "_level").c_str(), (std::string (dream::roleName (r)) + " Level").c_str(), 0.0f, 100.0f, 80.0f, "%", 0));
        addParam (mpc::choiceParam ("playback", "Play Sound", { "With MPC", "Always", "Never" }, 0));
        addParam (mpc::boolParam ("midi_out", "MIDI Out", false));
        auto label = [&] (const char* id, const char* name) { mpc::Param p = mpc::intParam (id, name, 0, 999, 0); p.automatable = false; addParam (p); };
        label ("status", "Status");
        label ("chord_label", "Chord Row");
        for (int i = 0; i < 8; ++i) label (("var_label_" + std::to_string (i + 1)).c_str(), ("Var " + std::to_string (i + 1) + " Name").c_str());
        addParam (mpc::choiceParam ("start", "Start From", { "The Style", "My Keys", "My Drums", "A MIDI File", "A Dream" }, 0));
        addParam (mpc::boolParam ("pads_pick", "Pads Pick Dreams", false));
        addParam (mpc::boolParam ("file_prev", "File Back", false));
        addParam (mpc::boolParam ("file_next", "File Next", false));
        label ("listen", "Listening");
        label ("key_line", "Key And Length");
        label ("save_note", "Save Note");
        { mpc::Param p = mpc::boolParam ("saved", "Saved", false); p.automatable = false; addParam (p); }

        // 1.2
        addParam (mpc::boolParam ("pads", "MPCe Pads", false));
        addParam (mpc::choiceParam ("pad_style", "Pad Style", { "Hit", "Slide" }, 0));
        static const char* const cornerName[4] = { "Top Left", "Top Right", "Low Left", "Low Right" };
        for (int c = 0; c < 4; ++c) addParam (mpc::choiceParam (("corner_" + std::to_string (c + 1)).c_str(), cornerName[c], kFeelNames, c));
        auto show = [this] (mpc::Param p) { p.automatable = false; addParam (p); };
        show (mpc::choiceParam ("pad_corner", "Pad Corner", { "Off", "Ready", "Top Left", "Top Right", "Low Left", "Low Right" }, 0));
        show (mpc::floatParam ("pad_x", "Pad X", -100.0f, 100.0f, 0.0f, "", 0));
        show (mpc::floatParam ("pad_y", "Pad Y", -100.0f, 100.0f, 0.0f, "", 0));
        show (mpc::floatParam ("pad_press", "Pad Press", 0.0f, 100.0f, 0.0f, "%", 0));
        for (int l = 0; l < 2; ++l)
        {
            const std::string n = std::to_string (l + 1);
            addParam (mpc::choiceParam (("lfo" + n + "_shape").c_str(), ("LFO " + n + " Shape").c_str(), kLfoShapes, l ? 5 : 0));
            addParam (mpc::choiceParam (("lfo" + n + "_rate").c_str(), ("LFO " + n + " Rate").c_str(), kLfoRates, l ? 2 : 4));
        }
        for (int c = 0; c < kCables; ++c)
        {
            const std::string id = "cable" + std::to_string (c + 1), n = "Cable " + std::to_string (c + 1);
            addParam (mpc::choiceParam ((id + "_from").c_str(), (n + " From").c_str(), kSrcNames, 0));
            addParam (mpc::choiceParam ((id + "_to").c_str(), (n + " To").c_str(), kDstNames, 0));
            addParam (mpc::floatParam ((id + "_amount").c_str(), (n + " Amount").c_str(), -100.0f, 100.0f, 50.0f, "%", 0));
        }
        show (mpc::choiceParam ("now_playing", "Now Playing", { "-", "1", "2", "3", "4", "5", "6", "7", "8" }, 0));   // the dream a cable has moved to
        enableMpe();

        scanFolders();
        seed = 0xDA7D2EA3u;
        ready = true;
        regenerate (false);
        for (int i = 0; i < kNumParams; ++i) seen[i].store (getInt (i));
        worker = std::thread ([this] { workerLoop(); });
        screen = std::thread ([this] { screenLoop(); });
    }

    ~Daydream() override
    {
        quit.store (true);
        if (worker.joinable()) worker.join();
        if (screen.joinable()) screen.join();
    }

    void prepare (double sampleRate, int) override
    {
        sr = sampleRate;
        synth.prepare (sampleRate);
        outGain = std::pow (10.0f, get (kOutput) / 20.0f);
    }

    void reset() override { synth.reset(); pending = 0; lastPpq = -1; mpeIn.reset(); pads.reset(); hitCorner = playCorner = -1; kickEnv = 0; }

    // ------------------------------------------------------------------ audio
    void process (mpc::ProcessContext& ctx) override
    {
        const int n = ctx.numFrames;
        if (ctx.numOutputs < 2) return;
        float* L = ctx.outputs[0];
        float* R = ctx.outputs[1];
        std::fill (L, L + n, 0.0f); std::fill (R, R + n, 0.0f);
        running.store (true, std::memory_order_relaxed);

        const auto& t = ctx.transport;
        const double bpm = (t.valid && t.tempoValid) ? mpc::clamp (t.bpm, 20.0, 400.0) : 120.0;
        hostBpm.store ((float) bpm, std::memory_order_relaxed);
        const bool playing = t.valid && t.playing && t.ppqValid;
        const double bps = bpm / 60.0 / sr;                 // beats per sample
        const int playback = getInt (kPlayback);
        double ppq = playing ? t.ppqPos : freePpq;
        if (! playing) freePpq += n * bps;

        padsOn = getBool (kPads);
        {
            mpc::MpeSettings ms = mpe();
            if (padsOn) ms.enabled = true;                  // one switch: the corners need per-note input
            if (ms.enabled != mpeOn) { mpeOn = ms.enabled; pressure = 0; mpeIn.reset(); }
            mpeIn.setSettings (ms);
            const mpc::MpePerformance pf = mpePerformance(); pressOn = pf.pressOn; slideOn = pf.slideOn;
            pads.set (padsOn, getInt (kPadStyle) == 1);
            if (! padsOn) hitCorner = playCorner = -1;
        }
        handleMidiIn (ctx, ppq, bps, playing);
        const int feel = pickCorner (n);
        // While it records you, only the parts you are not playing stay on, so you can hear yourself.
        const bool recording = captureState.load (std::memory_order_relaxed) == 2;
        if (recording && ! lastRecording) { synth.allOff(); flushMidiOffs (0); for (int i = 0; i < ctx.numMidiEvents; ++i) hearKey (ctx.midi[i]); }
        lastRecording = recording;

        // grab the current set of variations (lock-free hand-off)
        int idx;
        do { idx = current.load (std::memory_order_acquire); inUse.store (idx, std::memory_order_seq_cst); } while (current.load (std::memory_order_seq_cst) != idx);
        const PlaySet& set = slots[(size_t) idx];
        const bool cables = readCables();
        const double Lb0 = set.lengthBeats > 0 ? set.lengthBeats : 4;
        int var = mpc::clamp (getInt (kVariation), 1, 8) - 1;
        if (cables && dreamCable)                            // a cable into Dream moves on sixteenth notes, not in between
        {
            const int64_t step = (int64_t) std::floor ((ppq + n * bps) * 4);
            if (step != dreamStep) { dreamStep = step; dreamBy = (int) std::lround (modAt (kDDream, std::max (ppq, (double) step / 4), Lb0) * 7); }
            var = mpc::clamp (var + dreamBy, 0, 7);
        }
        else { dreamStep = -1; dreamBy = 0; }
        quiet (kNowPlaying, cables && dreamCable ? (float) (var + 1) : 0.0f);
        const int take = feel > kPlain && feel < kTakes && ! set.vars[(size_t) feel][(size_t) var].empty() ? feel : 0;
        const auto& evs = set.vars[(size_t) take][(size_t) var];
        auto muted = [feel] (int role) { return (feel == kNoDrums && role == dream::kDrums) || (feel == kJustDrums && role != dream::kDrums); };

        float levels[5]; for (int r = 0; r < 5; ++r) levels[r] = get (kLvlChords + r) * 0.01f;
        if (! cables) { synth.clearMods(); synth.setLevels (levels); volMod = 1; kickEnv = 0; }

        const bool sounding = playback == 1 || (playback == 0 && playing);
        if (! sounding || idx != lastSlot || var != lastVar || (lastPpq >= 0 && std::fabs (ppq - lastPpq) > 0.5 + n * bps)) { if (lastSounding) { synth.allOff(); flushMidiOffs (0); } }
        // A corner or a cable has moved to another take while the MPC plays: chords, bass and melody that should already be
        // sounding come in at once, so there is no hole until their next note.
        const bool moved2 = sounding && lastSounding && idx == lastSlot && (feel != lastFeel || (var != lastVar && (padsOn || (cables && dreamCable))));
        if (moved2 && feel != lastFeel && var == lastVar) { synth.allOff(); flushMidiOffs (0); }
        lastSounding = sounding; lastSlot = idx; lastVar = var; lastFeel = feel; lastPpq = ppq + n * bps;

        // find this block's note starts
        struct Start { int off; const Ev* e; };
        Start starts[256]; int ns = 0;
        if (sounding && ! evs.empty() && set.lengthBeats > 0)
        {
            const double Lb = set.lengthBeats;
            double p0 = std::fmod (ppq, Lb); if (p0 < 0) p0 += Lb;
            const double span = n * bps;
            for (const auto& e : evs)
            {
                if ((recording && (e.role == dream::kDrums) == capDrums) || muted (e.role)) continue;
                double dt = e.t - p0;
                if (dt < 0) dt += Lb;                        // loop wrap
                if (dt >= 0 && dt < span && ns < 256) starts[ns++] = { mpc::clamp ((int) (dt / bps), 0, n - 1), &e };
            }
            std::sort (starts, starts + ns, [] (const Start& a, const Start& b) { return a.off < b.off; });
        }
        const bool midiOut = getBool (kMidiOut);
        const double spbeat = 1.0 / bps;
        float lengthMod = 1;
        // with cables plugged in, everything they move is worked out every 32 samples
        auto renderSpan = [&] (int from, int count)
        {
            if (! cables) { synth.render (L + from, R + from, count); return; }
            for (int c; count > 0; from += c, count -= c)
            {
                c = std::min (count, 32);
                const double at = ppq + from * bps;
                float lv[5]; for (int r = 0; r < 5; ++r) lv[r] = mpc::clamp (levels[r] + modAt (kDChords + r, at, Lb0), 0.0f, 1.2f);
                synth.setMods (lv, modAt (kDPitch, at, Lb0) * 2, mpc::clamp (modAt (kDBright, at, Lb0), -1.0f, 1.0f), c);
                synth.render (L + from, R + from, c);
                const float to = mpc::clamp (1 + modAt (kDVolume, at, Lb0), 0.0f, 1.5f), st = (to - volMod) / (float) c;
                for (int i = 0; i < c; ++i) { volMod += st; L[from + i] *= volMod; R[from + i] *= volMod; }
                volMod = to;
                kickEnv *= std::exp ((float) -c / (0.11f * (float) sr));
            }
        };
        if (moved2 && ! evs.empty())
        {
            double p0 = std::fmod (ppq, Lb0); if (p0 < 0) p0 += Lb0;
            for (const auto& e : evs)
            {
                if (e.t >= p0) break;
                const double left = e.t + e.d - p0;
                if (left < 0.12 || e.role == dream::kDrums || e.role == dream::kArp || muted (e.role) || (recording && ! capDrums)) continue;
                synth.noteOn (e.role, e.p, (float) e.v, left * spbeat);
                if (midiOut) sendNote (e, 0, left * spbeat);
            }
        }
        int pos = 0;
        for (int i = 0; i <= ns; ++i)
        {
            const int upTo = i < ns ? starts[i].off : n;
            if (upTo > pos) { renderSpan (pos, upTo - pos); tickMidiOffs (pos, upTo - pos); pos = upTo; }
            if (i < ns)
            {
                const Ev& e = *starts[i].e;
                if (cables)
                {
                    if (e.role == dream::kDrums && (e.p == 35 || e.p == 36)) kickEnv = 1;
                    lengthMod = std::pow (4.0f, mpc::clamp (modAt (kDLength, ppq + starts[i].off * bps, Lb0), -1.0f, 1.0f));
                }
                synth.noteOn (e.role, e.p, (float) e.v, e.d * spbeat * lengthMod);
                if (midiOut) sendNote (e, starts[i].off, e.d * spbeat * lengthMod);
            }
        }

        const float target = std::pow (10.0f, get (kOutput) / 20.0f);
        const float step = (target - outGain) / (float) (n > 0 ? n : 1);
        for (int i = 0; i < n; ++i)
        {
            outGain += step;
            L[i] = safety (L[i] * outGain);
            R[i] = safety (R[i] * outGain);
        }
        outGain = target;
    }

    // ------------------------------------------------------------------ parameters
    void parameterChanged (int index, float plain) override
    {
        if (! ready || applying || index >= kNumParams) return;      // past kNumParams: the MPC's own MPE settings
        const bool on = plain >= 0.5f;
        // The MPC can write a value again that we already have: the second half of a tap, or our own report coming back.
        // These three act when they change, so a repeat must do nothing.
        if (index == kStart || index == kSource || index == kVariation) { const int v = (int) std::lround (plain); if (seen[index].exchange (v) == v) return; }
        switch (index)
        {
            case kGenre: case kKey: case kBars: case kWild: case kComplexity: case kSwing: case kHumanize:
            case kModeChords: case kModeBass: case kModeMelody: case kModeArp: case kModeDrums:
                regenerate (false); break;
            case kSource: { const int v = (int) std::lround (plain); quiet (kStart, (float) (v > 0 ? kStartFile : kStartStyle)); captureState.store (0); selectSource (v); break; }
            case kStart: startFrom ((int) std::lround (plain)); break;
            case kFilePrev: if (tapped (5, on)) stepFile (-1); break;
            case kFileNext: if (tapped (6, on)) stepFile (1); break;
            case kVariation: quiet (kSaved, 0); dropCorner.store (true); bumpStatus(); break;
            case kPads: { const bool was = cornersOn.exchange (on); if (on != was) { quiet (kSaved, 0); if (on) buildCorners(); } break; }
            case kDream: if (tapped (0, on)) regenerate (true); break;
            case kEvolve: if (tapped (1, on)) evolve(); break;
            case kExport: if (tapped (2, on)) exportMidi (false); break;
            case kExportAll: if (tapped (3, on)) exportMidi (true); break;
            case kInput:                                            // projects and automation from 1.0
            {
                const int m = (int) std::lround (plain);
                if (m == kInputPads) quiet (kPadsPick, 1);
                else if (m == kInputKeys || m == kInputDrums) change (kStart, (float) (m == kInputKeys ? kStartKeys : kStartDrums));
                quiet (kInput, 0);
                break;
            }
            case kRecapture: if (tapped (4, on)) armCapture(); break;
            default: break;
        }
    }

    bool formatValue (int index, float plain, std::string& out) override
    {
        const int v = (int) std::lround (plain);
        if (index == kSource)
        {
            if (customSource.load()) { std::lock_guard<std::mutex> lock (genMutex); out = source.valid ? source.name : std::string ("Custom"); return true; }
            if (midiFiles.empty()) { out = "No MIDI files yet"; return true; }
            if (v <= 0) { out = "None"; return true; }
            out = v <= (int) midiFiles.size() ? std::to_string (v) + " " + stem (midiFiles[(size_t) v - 1]) : std::string ("-");
            return true;
        }
        if (index == kPadBase) { out = std::string (dream::noteName (v)) + std::to_string (v / 12 - 2) + " (" + std::to_string (v) + ")"; return true; }
        if (index == kListen) { out = listenText (v); return true; }
        if (index == kKeyLine) { std::lock_guard<std::mutex> lock (labelMutex); out = keyLine; return true; }
        if (index == kSaveNote) { std::lock_guard<std::mutex> lock (labelMutex); out = saveText.empty() ? std::string ("Saved in Daydream/MIDI Out") : saveText; return true; }
        if (index == kStatus || index == kChordLabel || (index >= kVarLabel1 && index < kVarLabel1 + 8))
        {
            std::lock_guard<std::mutex> lock (labelMutex);
            const int var = mpc::clamp (getInt (kVariation), 1, 8) - 1;
            if (index == kStatus) out = statusText (var);
            else if (index == kChordLabel) out = chordText[(size_t) var];
            else out = varText[(size_t) (index - kVarLabel1)];
            return true;
        }
        return false;
    }

    // State: seed + the source (file name, or the captured / evolved notes themselves)
    void saveExtraState (std::vector<uint8_t>& out) override
    {
        std::lock_guard<std::mutex> lock (genMutex);
        out.clear();
        auto u32 = [&] (uint32_t x) { for (int i = 0; i < 4; ++i) out.push_back ((uint8_t) (x >> (8 * i))); };
        auto f32 = [&] (float f) { uint32_t x; std::memcpy (&x, &f, 4); u32 (x); };
        auto str = [&] (const std::string& s) { u32 ((uint32_t) s.size()); out.insert (out.end(), s.begin(), s.end()); };
        out.insert (out.end(), { 'D', 'D', 'R', '1' });
        u32 (seed);
        str (sourceFile.empty() ? std::string() : relName (sourceFile));
        u32 (source.valid ? 1 : 0);
        str (source.name);
        u32 ((uint32_t) source.bars); f32 (source.bpm); u32 ((uint32_t) source.key.tonic); u32 (source.key.minor ? 1 : 0);
        for (const auto& part : source.parts) { u32 ((uint32_t) part.size()); for (const auto& nt : part) { f32 (nt.t); f32 (nt.d); u32 ((uint32_t) nt.p); f32 (nt.v); } }
        u32 ((uint32_t) source.chords.size());
        for (const auto& c : source.chords) { f32 (c.start); f32 (c.len); u32 ((uint32_t) c.root); u32 ((uint32_t) c.iv.size()); for (int x : c.iv) u32 ((uint32_t) (x + 64)); }
        for (int i : { (int) kStart, (int) kSource, (int) kSaved }) u32 ((uint32_t) getInt (i));      // since 1.1
    }

    void loadExtraState (const uint8_t* data, size_t size) override
    {
        if (size < 8 || std::memcmp (data, "DDR1", 4) != 0) return;
        size_t p = 4; bool ok = true;
        auto u32 = [&]() -> uint32_t { if (p + 4 > size) { ok = false; return 0; } uint32_t x = 0; for (int i = 0; i < 4; ++i) x |= (uint32_t) data[p + (size_t) i] << (8 * i); p += 4; return x; };
        auto f32 = [&]() { const uint32_t x = u32(); float f; std::memcpy (&f, &x, 4); return std::isfinite (f) ? f : 0.0f; };
        auto str = [&]() { const uint32_t n = u32(); if (! ok || n > 4096 || p + n > size) { ok = false; return std::string(); } std::string s ((const char*) data + p, n); p += n; return s; };
        const uint32_t sd = u32();
        const std::string file = str();
        dream::Source s;
        s.valid = u32() == 1;
        s.name = str();
        s.bars = (int) dream::clampv (u32(), 1u, 16u); s.bpm = f32(); s.key.tonic = (int) (u32() % 12); s.key.minor = u32() == 1;
        for (auto& part : s.parts)
        {
            const uint32_t cnt = u32(); if (! ok || cnt > 20000) { ok = false; break; }
            for (uint32_t i = 0; i < cnt && ok; ++i) { dream::Note nt; nt.t = f32(); nt.d = std::max (0.01f, f32()); nt.p = (int) (u32() & 127); nt.v = dream::clampv (f32(), 1.0f, 127.0f); part.push_back (nt); }
        }
        const uint32_t nc = ok ? u32() : 0;
        for (uint32_t i = 0; i < nc && ok && i < 1024; ++i)
        {
            dream::Chord c; c.start = f32(); c.len = std::max (0.25f, f32()); c.root = (int) (u32() % 12);
            const uint32_t ni = u32(); for (uint32_t k = 0; k < ni && k < 8 && ok; ++k) c.iv.push_back ((int) u32() - 64);
            if (! c.iv.empty()) s.chords.push_back (c);
        }
        if (! ok) return;
        const bool since11 = p + 12 <= size;
        const int start = since11 ? (int) (u32() % 5) : 0, sourceNo = since11 ? (int) std::min (u32(), (uint32_t) kMaxFiles) : getInt (kSource);
        const bool saved = since11 && u32() == 1;
        {
            std::lock_guard<std::mutex> lock (genMutex);
            seed = sd;
            source = s.valid ? s : dream::Source();
            sourceFile.clear();
            if (! file.empty()) for (auto& f : midiFiles) if (relName (f) == file) sourceFile = f;
            customSource.store (source.valid && file.empty());
            int at = sourceNo;
            for (size_t i = 0; i < midiFiles.size() && i < (size_t) kMaxFiles; ++i) if (! sourceFile.empty() && midiFiles[i] == sourceFile) at = (int) i + 1;
            quiet (kSource, (float) at);                           // the file's number moves when files are added
            // which START card this source belongs to (1.0 projects didn't store it)
            if (source.valid) captureState.store (0);              // already captured: don't listen again until asked
            if (since11) quiet (kStart, (float) start);
            else if (! source.valid) { if (getInt (kStart) >= kStartFile) quiet (kStart, kStartStyle); }
            else
            {
                quiet (kStart, (float) (! file.empty() ? kStartFile : source.name.compare (0, 14, "Captured drums") == 0 ? kStartDrums : source.name.compare (0, 8, "Captured") == 0 ? kStartKeys : kStartDream));
            }
        }
        regenerate (false);
        quiet (kSaved, saved ? 1.0f : 0.0f);
    }

private:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo info;
        info.name = "Daydream";
        info.vendor = "ECHOSCAPE";
        info.uniqueId = MPC_FOURCC ('E', 'd', 'D', 'r');
        info.version = 1200;
        info.isInstrument = true;
        info.numInputs = 0;
        info.numOutputs = 2;
        info.sendsMidi = true;
        info.tailSamples = 44100;
        return info;
    }

    static float safety (float x)
    {
        const float a = std::fabs (x), knee = 0.8f;
        if (a <= knee) return x;
        const float over = (a - knee) / (1.0f - knee);
        const float y = knee + (1.0f - knee) * (over / (1.0f + over));
        return x < 0 ? -y : y;
    }

    static std::string relName (const std::string& path)
    {
        const size_t a = path.find_last_of ('/');
        if (a == std::string::npos || a == 0) return path;
        const size_t b = path.find_last_of ('/', a - 1);
        return b == std::string::npos ? path : path.substr (b + 1);
    }

    // "<drive>/VST2 Plugins/ECHOSCAPE - VST - Daydream" -> "<drive>/Daydream/..."
    void scanFolders()
    {
        const std::string vstFolder = parentDir (mpc::pluginFolder());
        std::string root;
        if (baseName (vstFolder) == "VST2 Plugins") root = parentDir (vstFolder) + "/Daydream";
        else root = mpc::pluginFolder() + "/Daydream";
        inFolder = root + "/MIDI In";
        outFolder = root + "/MIDI Out";
        findMidi (mpc::contentPath ("MIDI"), midiFiles);
        findMidi (inFolder, midiFiles);
        mpc::log ("Daydream: %d MIDI files, exports go to %s", (int) midiFiles.size(), outFolder.c_str());
    }

    // ------------------------------------------------------------------ generation (never on the audio thread)
    dream::Options currentOptions (const dream::Source* src, uint32_t sd) const
    {
        dream::Options o;
        const int barsSel = getInt (kBars);
        o.bars = barsSel == 0 ? (src && src->valid ? src->bars : 8) : barsSel == 1 ? 4 : barsSel == 2 ? 8 : 16;
        o.wild = get (kWild) * 0.01f; o.complexity = get (kComplexity) * 0.01f;
        o.swing = get (kSwing) * 0.01f; o.humanize = get (kHumanize) * 0.01f;
        for (int r = 0; r < dream::kNumRoles; ++r) o.modes[(size_t) r] = getInt (kModeChords + r);
        const int k = getInt (kKey);
        const auto& P = dream::presets()[(size_t) mpc::clamp (getInt (kGenre), 0, (int) dream::presets().size() - 1)];
        if (k > 0) o.key = { (k - 1) % 12, k > 12 };
        else if (src && src->valid && ! src->chords.empty()) o.key = src->key;
        else { dream::Rng r (sd); o.key = { (int) (r() * 12) % 12, P.minor }; }
        return o;
    }

    void regenerate (bool newSeed)
    {
        std::lock_guard<std::mutex> lock (genMutex);
        if (newSeed) seed = seed * 1664525u + 1013904223u + (uint32_t) std::chrono::steady_clock::now().time_since_epoch().count();
        const auto& P = dream::presets()[(size_t) mpc::clamp (getInt (kGenre), 0, (int) dream::presets().size() - 1)];
        const dream::Options base = currentOptions (&source, seed);
        const dream::Source looped = dream::loopSource (source, base.bars);
        const dream::Source* src = source.valid ? &looped : nullptr;
        for (int i = 0; i < 8; ++i)
        {
            dream::Options o = base;
            o.variant = i;
            o.wild = dream::clampv (base.wild * (0.55f + (float) i * 0.13f), 0.0f, 1.0f);      // take 1 stays closest, later ones get wilder
            vars[(size_t) i] = dream::makeVariation (src, P, o, seed + (uint32_t) i * 7919u);
            vars[(size_t) i].number = i + 1;
        }
        genKey = base.key; genBars = base.bars; genPreset = P.name;
        if (cornersOn.load()) makeCorners (src, P, base);
        quiet (kSaved, 0);
        publish();
        updateLabels();
    }

    // The four takes behind the pad corners. Same seed, key and style as the dream itself. genMutex is held.
    void makeCorners (const dream::Source* src, const dream::Preset& P, const dream::Options& base)
    {
        for (int i = 0; i < 8; ++i)
        {
            dream::Options o = base;
            o.variant = i;
            const float wild = dream::clampv (base.wild * (0.55f + (float) i * 0.13f), 0.0f, 1.0f);
            const auto& plain = vars[(size_t) i];
            for (int f = kCloser; f < kTakes; ++f)
            {
                auto& v = corners[(size_t) f][(size_t) i];
                o.wild = f == kCloser ? wild * 0.2f : std::min (1.0f, wild + 0.45f);
                v = f == kSparser ? dream::thinner (plain, base.modes) : f == kBusier ? dream::fuller (plain, base.modes)
                                                                       : dream::makeVariation (src, P, o, seed + (uint32_t) i * 7919u);
                v.number = i + 1;
            }
        }
        cornersReady = true;
    }

    // The pads were switched on: the dreams stay, only their corners are added.
    void buildCorners()
    {
        std::lock_guard<std::mutex> lock (genMutex);
        const auto& P = dream::presets()[(size_t) mpc::clamp (getInt (kGenre), 0, (int) dream::presets().size() - 1)];
        const dream::Options base = currentOptions (&source, seed);
        const dream::Source looped = dream::loopSource (source, base.bars);
        makeCorners (source.valid ? &looped : nullptr, P, base);
        publish();
    }

    // What you hear: the chosen dream as the last pad corner left it. genMutex is held.
    dream::Variation heard (int var) const
    {
        const int feel = cornersOn.load() ? playFeel.load() : 0;
        if (feel > kPlain && feel < kTakes && cornersReady) return corners[(size_t) feel][(size_t) var];
        dream::Variation v = vars[(size_t) var];
        if (feel >= kTakes) v.parts.erase (std::remove_if (v.parts.begin(), v.parts.end(), [feel] (const dream::Part& p) { return (p.role == dream::kDrums) == (feel == kNoDrums); }), v.parts.end());
        return v;
    }

    void publish()
    {
        const int cur = current.load (std::memory_order_acquire), busy = inUse.load (std::memory_order_seq_cst);
        int slot = 0;
        for (int s = 0; s < kSlots; ++s) if (s != cur && s != busy) { slot = s; break; }
        PlaySet& ps = slots[(size_t) slot];
        ps.lengthBeats = (float) genBars * 4;
        for (int f = 0; f < kTakes; ++f) for (int i = 0; i < 8; ++i)
        {
            auto& ev = ps.vars[(size_t) f][(size_t) i]; ev.clear();
            if (f > 0 && ! cornersOn.load()) continue;
            for (const auto& part : (f == 0 ? vars : corners[(size_t) f])[(size_t) i].parts)
                for (const auto& nt : part.notes)
                    if (nt.t >= 0 && nt.t < ps.lengthBeats) ev.push_back ({ nt.t, std::max (0.02f, nt.d), (uint8_t) dream::clampv (nt.p, 0, 127), (uint8_t) dream::clampv ((int) nt.v, 1, 127), (uint8_t) part.role });
            std::sort (ev.begin(), ev.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t; });
        }
        current.store (slot, std::memory_order_release);
    }

    void updateLabels()
    {
        {
            std::lock_guard<std::mutex> lock (labelMutex);
            for (int i = 0; i < 8; ++i)
            {
                const auto& v = vars[(size_t) i];
                std::string chords;
                for (const auto& c : v.chords) { const std::string nm = dream::chordName (c.root, c.iv, v.key.tonic, v.key.minor); if (chords.size() + nm.size() + 1 > 31) break; chords += (chords.empty() ? "" : " ") + nm; }
                chordText[(size_t) i] = chords;
                // "3 groove B, pinball arp 1/8": the groove and the arp change from take to take
                std::vector<std::string> segs; size_t a = 0;
                while (a <= v.desc.size()) { const size_t b = v.desc.find (" | ", a); segs.push_back (v.desc.substr (a, b == std::string::npos ? std::string::npos : b - a)); if (b == std::string::npos) break; a = b + 3; }
                std::string groove = segs.empty() ? "" : segs[0].substr (segs[0].find (", ") == std::string::npos ? 0 : segs[0].find (", ") + 2);
                std::string t = std::to_string (i + 1) + " " + groove;
                if (segs.size() > 1) t += ", " + segs.back();
                varText[(size_t) i] = t.substr (0, 31);
            }
            keyText = std::string (dream::noteNameIn (genKey.tonic, genKey.tonic, genKey.minor)) + (genKey.minor ? "m" : "");
            keyLine = "Key of " + keyText + ", " + std::to_string (genBars) + " bars";
            sourceText = source.valid ? source.name : std::string ("genre");
        }
        uint32_t all = hashText (keyLine);
        for (int i = 0; i < 8; ++i) { const uint32_t h = hashText (varText[(size_t) i] + chordText[(size_t) i]); all = all * 31u + h; quiet (kVarLabel1 + i, (float) (hashText (varText[(size_t) i]) % 1000)); }
        labelHash.store (all, std::memory_order_relaxed);
        bumpStatus();
    }

    std::string statusText (int var) const
    {
        std::string s = "Var " + std::to_string (var + 1) + " " + genPreset + " " + keyText + " " + std::to_string (genBars) + "b";
        return s.substr (0, 31);
    }

    // Status / chord-row label values: a fingerprint of the generated set plus the selected take, so the
    // MPC redraws them when either changes (the text itself is built in formatValue).
    void bumpStatus()
    {
        const uint32_t h = labelHash.load (std::memory_order_relaxed), v = (uint32_t) getInt (kVariation);
        quiet (kStatus, (float) ((h + v * 131u) % 1000u));
        quiet (kChordLabel, (float) ((h + v * 257u + 7u) % 1000u));
        quiet (kKeyLine, (float) ((h + 13u) % 1000u));
    }

    // Set a parameter's value without running its action. The screen thread tells the MPC. Safe on the audio thread.
    void quiet (int i, float plain)
    {
        const float v = param (i).toNormalised (plain);
        seen[i].store ((int) std::lround (plain));
        if (values_[(size_t) i]->exchange (v) != v) moved[i].store (true);
    }
    // Set a parameter ourselves and run its action.
    void change (int i, float plain) { set (i, plain); moved[i].store (true); }

    // The MPC sends one tap on a button as two presses, 30-140 ms apart. A press counts only when the button has been
    // quiet for a moment, so SAVE writes one file and NEXT moves one file.
    bool tapped (int button, bool on)
    {
        const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds> (std::chrono::steady_clock::now().time_since_epoch()).count();
        const bool fresh = now - lastTouch[button].exchange (now) >= tapGapMs;
        return ! prevBtn[button].exchange (on) && on && fresh;
    }

    // The MPC redraws a value that the plugin changed itself only when it is told. Telling it can wait on its screen, so
    // this has its own thread: never the audio thread, and never while holding a lock.
    void screenLoop()
    {
        while (! quit.load())
        {
            std::this_thread::sleep_for (std::chrono::milliseconds (30));
            if (! running.load()) continue;                 // the MPC is still loading us
            for (int i = 0; i < kNumParams && ! quit.load(); ++i) if (moved[i].exchange (false)) notifyHostParameterChanged (i);
        }
    }

    // The START page: what the dreams are built from.
    void startFrom (int from)
    {
        if (from == kStartKeys || from == kStartDrums) { armCapture(); return; }
        captureState.store (0);
        if (from == kStartStyle) { quiet (kSource, 0); selectSource (0); }
        else if (from == kStartDream && ! customSource.load()) quiet (kStart, getInt (kSource) > 0 ? kStartFile : kStartStyle);      // only More Like This gets here
        else if (from == kStartFile) { if (getInt (kSource) < 1 && ! midiFiles.empty()) quiet (kSource, 1); selectSource (getInt (kSource)); }
    }

    void stepFile (int by)
    {
        const int n = (int) midiFiles.size();
        if (n == 0) return;
        const int v = getInt (kSource);
        change (kSource, (float) (v < 1 || v > n ? 1 : (v - 1 + by + n) % n + 1));
    }

    // kListen holds the capture state: 0 idle, 1 done, 100 armed, 200 + bars * 20 + current bar while recording.
    static std::string listenText (int v)
    {
        if (v >= 200) { const int k = v - 200; return "Listening, bar " + std::to_string (k % 20 + 1) + " of " + std::to_string (k / 20); }
        if (v >= 100) return "Ready to listen";
        return v > 0 ? "Got it. Your dreams are ready." : "Tap Start Over to listen";
    }

    void selectSource (int v)
    {
        customSource.store (false);
        {
            std::lock_guard<std::mutex> lock (genMutex);
            if (v <= 0 || v > (int) midiFiles.size()) { source = dream::Source(); sourceFile.clear(); }
            else
            {
                std::vector<uint8_t> bytes; dream::MidiFile mf;
                if (readAll (midiFiles[(size_t) v - 1], bytes) && dream::parseMidi (bytes, mf))
                { source = dream::sourceFromMidi (mf, stem (midiFiles[(size_t) v - 1])); sourceFile = midiFiles[(size_t) v - 1]; }
                else { mpc::log ("Daydream: could not read %s", midiFiles[(size_t) v - 1].c_str()); source = dream::Source(); sourceFile.clear(); }
            }
        }
        regenerate (false);
    }

    // A captured or evolved source isn't a file: the Source knob keeps its value and its text shows
    // the custom source's name until the knob is turned again.
    void setCustomSourceKnob() { customSource.store (true); }

    void evolve()
    {
        {
            std::lock_guard<std::mutex> lock (genMutex);
            const dream::Variation v = heard (mpc::clamp (getInt (kVariation), 1, 8) - 1);
            dream::Source s; s.valid = true; s.bars = v.bars; s.key = v.key; s.chords = v.chords; s.bpm = hostBpm.load();
            for (const auto& part : v.parts) s.parts[(size_t) part.role] = part.notes;
            s.name = "Evolved: Var " + std::to_string (v.number);
            source = s; sourceFile.clear();
            seed = seed * 1664525u + 1013904223u;
        }
        captureState.store (0);
        quiet (kStart, kStartDream);
        setCustomSourceKnob();
        regenerate (false);
    }

    void exportMidi (bool all)
    {
        std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
        const int feel = ! all && cornersOn.load() ? playFeel.load() : 0;
        {
            std::lock_guard<std::mutex> lock (genMutex);
            const float bpm = hostBpm.load();
            const int sel = mpc::clamp (getInt (kVariation), 1, 8) - 1;
            for (int i = 0; i < 8; ++i)
            {
                if (! all && i != sel) continue;
                char name[160];
                std::snprintf (name, sizeof (name), "Daydream %s Var%d%s%s %s%s %dbpm %08X.mid", genPreset.c_str(), i + 1, feel > 0 ? " " : "", feel > 0 ? kFeelNames[(size_t) feel - 1].c_str() : "", dream::noteNameIn (genKey.tonic, genKey.tonic, genKey.minor), genKey.minor ? "m" : "", (int) std::lround (bpm), seed);
                std::string fn; for (char c : std::string (name)) fn += (c == '/' || c == '&') ? '-' : c;
                files.push_back ({ fn, dream::writeMidi ((feel > 0 ? heard (i) : vars[(size_t) i]).parts, bpm, stem (fn)) });
            }
        }
        mkdirs (outFolder);
        int ok = 0;
        for (auto& f : files)
        {
            std::FILE* fp = std::fopen ((outFolder + "/" + f.first).c_str(), "wb");
            if (! fp) continue;
            ok += std::fwrite (f.second.data(), 1, f.second.size(), fp) == f.second.size();
            std::fclose (fp);
        }
        mpc::log ("Daydream: exported %d file(s) to %s", ok, outFolder.c_str());
        {
            std::lock_guard<std::mutex> lock (labelMutex);
            saveText = ok < (int) files.size() ? std::string ("Could not save here") : all ? std::string ("Saved all 8 dreams") : "Saved dream " + std::to_string (mpc::clamp (getInt (kVariation), 1, 8)) + (feel > 0 ? ", " + lower (kFeelNames[(size_t) feel - 1]) : "");
            quiet (kSaveNote, (float) (hashText (saveText) % 1000));
        }
        quiet (kSaved, 1);
    }

    static void mkdirs (const std::string& path)
    {
        std::string acc;
        for (size_t i = 0; i < path.size(); ++i) { acc += path[i]; if (path[i] == '/' && acc.size() > 1) ::mkdir (acc.c_str(), 0775); }
        ::mkdir (path.c_str(), 0775);
    }

    // ------------------------------------------------------------------ MIDI in: pads and capture (audio thread)
    void armCapture() { if (captureState.load() != 3) { capCount = 0; captureState.store (1); } }

    void handleMidiIn (mpc::ProcessContext& ctx, double ppq, double bps, bool playing)
    {
        const int from = getInt (kStart);
        const bool keys = from == kStartKeys, drums = from == kStartDrums;
        const bool pick = getBool (kPadsPick) || padsOn;
        for (int i = 0; i < ctx.numMidiEvents; ++i)
        {
            const auto& e = ctx.midi[i];
            if (mpeIn.handle (e))                               // where the finger is and how hard it presses
            {
                const int ch = e.channel();
                pads.move (ch, mpeIn.settings().isNoteChannel (ch) ? mpeIn.bend (ch) : 0.0f, mpeIn.slide (ch));
                continue;
            }
            if (e.isController() && e.controller() == 1) wheel = (float) e.controllerValue() / 127.0f;
            else if ((e.data[0] & 0xF0) == 0xD0) pressure = (float) e.data[1] / 127.0f;
            else if ((e.data[0] & 0xF0) == 0xA0) pressure = (float) e.data[2] / 127.0f;
            if (e.isNoteOn()) padCh = e.channel();
            else if (e.isNoteOff()) { if (e.channel() == pads.shownChannel() && e.data[1] == padNote) pads.noteOff (e.channel()); }
            else if (e.isAllNotesOff()) for (int c = 0; c < 16; ++c) pads.noteOff (c);
            const int listening = captureState.load (std::memory_order_acquire);
            const bool taking = (keys || drums) && (listening == 1 || listening == 2);
            if (keys || drums) hearKey (e);
            const double at = ppq + e.sampleOffset * bps;
            if (pick && ! taking && e.isNoteOn())
            {
                const int k = e.data[1] - getInt (kPadBase);
                if (k >= 0 && k < 8) { change (kVariation, (float) (k + 1)); bumpStatusRT(); dropCorner.store (false); if (padsOn) { pads.noteOn (e.channel()); padNote = e.data[1]; hitCorner = -1; newPad = true; } }
                else if (k == 8) dreamRequest.store (true);
                else if (k == 9) evolveRequest.store (true);
            }
            else if (taking && playing)
            {
                int st = captureState.load (std::memory_order_acquire);
                if (st == 1 && e.isNoteOn())
                {
                    capStart = std::floor ((at + 0.1) / 4.0) * 4.0;    // a note played a hair early still starts its bar
                    const int barsSel = getInt (kBars);
                    capLen = (barsSel == 0 ? 4.0 : barsSel == 1 ? 4.0 : barsSel == 2 ? 8.0 : 16.0) * 4.0;
                    capDrums = drums;
                    for (auto& o : openNote) o = -1;
                    capCount = 0; captureState.store (2); st = 2;
                }
                if (st != 2) continue;
                const int key = e.data[1] & 127;
                if (e.isNoteOn() && capCount < kMaxCapture)
                {
                    capNotes[capCount] = { (float) std::max (0.0, at - capStart), 0.25f, key, (float) e.data[2], e.channel() };
                    openNote[key] = capCount++;
                }
                else if (e.isNoteOff() && openNote[key] >= 0)
                {
                    capNotes[openNote[key]].d = std::max (0.03f, (float) (at - capStart) - capNotes[openNote[key]].t);
                    openNote[key] = -1;
                }
            }
        }
        if (captureState.load (std::memory_order_acquire) == 2 && playing && ppq >= capStart + capLen)
        {
            for (int k = 0; k < 128; ++k) if (openNote[k] >= 0) { capNotes[openNote[k]].d = std::max (0.03f, (float) capLen - capNotes[openNote[k]].t); openNote[k] = -1; }
            captureState.store (3, std::memory_order_release);   // the worker takes it from here
        }
        const int st = captureState.load (std::memory_order_relaxed);
        const int bars = (int) (capLen / 4.0);
        quiet (kListen, st == 1 ? 100.0f : st >= 2 ? (float) (200 + bars * 20 + mpc::clamp ((int) ((ppq - capStart) / 4.0), 0, bars - 1)) : customSource.load() ? 1.0f : 0.0f);
    }

    // Which corner the dream plays from, and what that corner does. Hit: the corner struck stays until the next pad.
    // Slide: the corner under the finger, and the plain dream again when it lifts.
    int pickCorner (int n)
    {
        if (! padsOn) { playFeel.store (0, std::memory_order_relaxed); quiet (kPadCorner, kShowOff); return 0; }
        if (dropCorner.exchange (false)) { pads.noteOff (pads.shownChannel()); hitCorner = -1; playCorner = -1; }      // a moon was tapped on the screen
        const int now = pads.shownCorner();
        if (getInt (kPadStyle) == 0) { if (now >= 0) hitCorner = now; playCorner = hitCorner; }
        else
        {
            hitCorner = -1;
            if (now == playCorner) cornerWait = 0;
            else if (newPad || now < 0 || (cornerWait += n) >= (int) (0.04 * sr)) { playCorner = now; cornerWait = 0; }   // no chatter on the lines between
        }
        newPad = false;
        const int feel = playCorner < 0 ? 0 : 1 + mpc::clamp (getInt (kCorner1 + playCorner), 0, (int) kFeelNames.size() - 1);
        playFeel.store (feel, std::memory_order_relaxed);
        quiet (kPadCorner, (float) (playCorner < 0 ? kShowReady : kShowCorner + playCorner));
        if ((showWait -= n) <= 0)                               // the finger's readouts, about 25 times a second
        {
            showWait = (int) (0.04 * sr);
            quiet (kPadX, std::round (pads.shownX() * 100)); quiet (kPadY, std::round (pads.shownY() * 100)); quiet (kPadPress, std::round (pressNow() * 100));
        }
        return feel;
    }
    float pressNow() const { return mpeOn ? ! pressOn ? 0.0f : std::max (mpeIn.pressure (padCh), mpeIn.masterPressure()) : pressure; }

    // ------------------------------------------------------------------ mod matrix (audio thread)
    bool readCables()
    {
        numPlugged = 0; dreamCable = false;
        for (int c = 0; c < kCables; ++c)
        {
            const int from = getInt (cableP (c, 0)), to = getInt (cableP (c, 1)); const float amt = get (cableP (c, 2)) * 0.01f;
            if (from <= kSOff || to <= kDOff || std::fabs (amt) < 0.005f) continue;
            plugged[numPlugged++] = { from, to, amt }; dreamCable |= to == kDDream;
        }
        for (int l = 0; l < 2; ++l) { lfoShape[l] = getInt (kLfo1Shape + l * 2); lfoBeats[l] = kLfoBeats[mpc::clamp (getInt (kLfo1Rate + l * 2), 0, 7)]; }
        return numPlugged > 0;
    }
    float sourceAt (int s, double ppq, double loopBeats) const
    {
        switch (s)
        {
            case kSLfo1: case kSLfo2: { const int l = s - kSLfo1; return lfo (lfoShape[l], lfoBeats[l], ppq, 77u + (uint32_t) l * 1000u); }
            case kSLoop: { const double x = ppq / loopBeats; return (float) (x - std::floor (x)); }
            case kSBar: return hash01 ((int64_t) std::floor (ppq / 4), 4242u) * 2 - 1;
            case kSKick: return kickEnv;
            case kSPress: return pressNow();
            case kSPadX: return mpeOn ? mpc::clamp (padsOn ? pads.shownX() : mpeIn.bend (padCh), -1.0f, 1.0f) : 0.0f;
            case kSPadY: return mpeOn && slideOn ? mpc::clamp (mpeIn.slide (padCh) * 2 - 2 * mpc::dsp::MpeInput::kSlideNeutral, -1.0f, 1.0f) : 0.0f;
            case kSWheel: return wheel;
            default: return 0;
        }
    }
    float modAt (int target, double ppq, double loopBeats) const
    {
        float m = 0;
        for (int c = 0; c < numPlugged; ++c) if (plugged[c].to == target) m += plugged[c].amount * sourceAt (plugged[c].from, ppq, loopBeats);
        return m;
    }

    // While START listens, the keys or pads you play sound through Daydream too.
    void hearKey (const mpc::MidiEvent& e)
    {
        const bool drums = getInt (kStart) == kStartDrums;
        const int st = captureState.load (std::memory_order_relaxed);
        if (e.isNoteOn() && (st == 1 || st == 2) && getInt (kPlayback) != 2) synth.noteOn (drums ? dream::kDrums : dream::kChords, e.data[1] & 127, (float) e.data[2], drums ? 0.25 * sr : 20.0 * sr);
        else if (e.isNoteOff() && ! drums) synth.release (dream::kChords, e.data[1] & 127);
    }

    void bumpStatusRT() { bumpStatus(); }      // only atomics: safe on the audio thread

    // ------------------------------------------------------------------ MIDI out (audio thread)
    struct Off { double left; uint8_t ch, note; };
    Off offs[256]; int pending = 0;
    void sendNote (const Ev& e, int offset, double durSamples)
    {
        static const uint8_t chans[5] = { 0, 1, 2, 3, 9 };
        mpc::MidiEvent m; m.sampleOffset = offset; m.size = 3;
        m.data[0] = (uint8_t) (0x90 | chans[e.role]); m.data[1] = e.p; m.data[2] = e.v;
        sendMidi (m);
        if (pending < 256) offs[pending++] = { durSamples, chans[e.role], e.p };
    }
    // offs[i].left = samples from the start of the next rendered segment until that note's off
    void tickMidiOffs (int start, int count)
    {
        for (int i = 0; i < pending;)
        {
            if (offs[i].left <= count)
            {
                mpc::MidiEvent m; m.sampleOffset = start + mpc::clamp ((int) offs[i].left, 0, count - 1); m.size = 3;
                m.data[0] = (uint8_t) (0x80 | offs[i].ch); m.data[1] = offs[i].note; m.data[2] = 0;
                sendMidi (m);
                offs[i] = offs[--pending];
            }
            else { offs[i].left -= count; ++i; }
        }
    }
    void flushMidiOffs (int offset)
    {
        for (int i = 0; i < pending; ++i)
        {
            mpc::MidiEvent m; m.sampleOffset = offset; m.size = 3;
            m.data[0] = (uint8_t) (0x80 | offs[i].ch); m.data[1] = offs[i].note; m.data[2] = 0;
            sendMidi (m);
        }
        pending = 0;
    }

    // ------------------------------------------------------------------ worker: capture + pad requests
    void workerLoop()
    {
        while (! quit.load())
        {
            std::this_thread::sleep_for (std::chrono::milliseconds (20));
            if (captureState.load (std::memory_order_acquire) == 3)
            {
                std::vector<dream::Note> notes (capNotes, capNotes + std::min (capCount, kMaxCapture));
                const bool drums = capDrums; const float lenBeats = (float) capLen;
                captureState.store (0, std::memory_order_release);
                takeCapture (notes, drums, lenBeats);
            }
            if (dreamRequest.exchange (false)) regenerate (true);
            if (evolveRequest.exchange (false)) evolve();
        }
    }

    void takeCapture (const std::vector<dream::Note>& notes, bool drums, float lenBeats)
    {
        if (notes.empty()) return;
        {
            std::lock_guard<std::mutex> lock (genMutex);
            dream::Source s = source;
            if (! s.valid) s = dream::Source();
            if (drums) s.parts[dream::kDrums] = notes;
            else { for (int r : { dream::kChords, dream::kBass, dream::kMelody, dream::kArp }) s.parts[(size_t) r].clear(); dream::splitKeys (notes, s.parts); }
            // keep the capture window (don't trim leading rests) by anchoring at 0
            s.bpm = hostBpm.load();
            const bool harmonic = ! s.parts[dream::kChords].empty() || ! s.parts[dream::kBass].empty() || ! s.parts[dream::kMelody].empty();
            dream::Key oldKey = s.key; auto oldChords = s.chords;
            dream::finishSource (s);
            s.bars = dream::clampv ((int) std::lround (lenBeats / 4), 1, 16);
            if (! harmonic) { s.chords = oldChords; s.key = oldKey; }
            s.valid = true;
            s.name = std::string (drums ? "Captured drums " : "Captured ") + std::to_string (s.bars) + " bars";
            source = s; sourceFile.clear();
        }
        setCustomSourceKnob();
        regenerate (false);
    }

    // ------------------------------------------------------------------ members
    double sr = 44100, freePpq = 0, lastPpq = -1;
    float outGain = 1;
    dream::Synth synth;
    bool lastSounding = false, lastRecording = false; int lastSlot = -1, lastVar = -1, lastFeel = 0;

    // pads and cables (audio thread)
    mpc::dsp::MpeInput mpeIn;
    MpcePads pads;
    bool padsOn = false, mpeOn = false, pressOn = true, slideOn = true, newPad = false, dreamCable = false;
    int padCh = 0, padNote = -1, hitCorner = -1, playCorner = -1, cornerWait = 0, showWait = 0, numPlugged = 0, dreamBy = 0, lfoShape[2] = {};
    int64_t dreamStep = -1;
    double lfoBeats[2] = { 4, 1 };
    float pressure = 0, wheel = 0, kickEnv = 0, volMod = 1;
    struct Cable { int from, to; float amount; } plugged[kCables] = {};
    std::atomic<bool> dropCorner { false }, cornersOn { false };
    std::atomic<int> playFeel { 0 };

    PlaySet slots[kSlots];
    std::atomic<int> current { 0 }, inUse { 0 };
    std::atomic<float> hostBpm { 120.0f };

    // generation state (genMutex)
    std::mutex genMutex;
    dream::Source source;
    std::string sourceFile;
    std::array<dream::Variation, 8> vars;
    std::array<std::array<dream::Variation, 8>, kTakes> corners;      // [Feel]: made only while MPCe Pads is on
    bool cornersReady = false;
    uint32_t seed = 1;
    dream::Key genKey; int genBars = 8; std::string genPreset = "Hyperpop";
    std::vector<std::string> midiFiles;
    std::string inFolder, outFolder;
    bool ready = false, applying = false;
    std::atomic<bool> prevBtn[7] = {};
    std::atomic<int64_t> lastTouch[7] = {};
    int64_t tapGapMs = 250;
    std::atomic<int> seen[kNumParams] = {};
    std::atomic<bool> moved[kNumParams] = {}, running { false };

    // labels (labelMutex)
    std::mutex labelMutex;
    std::array<std::string, 8> varText, chordText;
    std::string keyText, sourceText, saveText, keyLine;
    std::atomic<uint32_t> labelHash { 0 };

    // capture (audio thread writes, worker reads after state == 3)
    std::atomic<int> captureState { 0 };            // 0 idle, 1 armed, 2 recording, 3 ready for the worker
    dream::Note capNotes[kMaxCapture];
    int capCount = 0, openNote[128] {};
    double capStart = 0, capLen = 16;
    bool capDrums = false;

    std::atomic<bool> dreamRequest { false }, evolveRequest { false }, quit { false }, customSource { false };
    std::thread worker, screen;
};

MPC_PLUGIN_ENTRY (Daydream)
