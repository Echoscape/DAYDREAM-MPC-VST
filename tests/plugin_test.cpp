// Drives the plugin class directly: capture a chord loop from "MIDI in", check it becomes the source,
// switch variations with pads, export, save/restore state.
#define private public
#include "../src/Daydream.cpp"
#undef private
#include <cstdlib>

static void run (Daydream& d, double& ppq, int blocks, std::vector<mpc::MidiEvent> midi = {}, double bpm = 120)
{
    static float L[512], R[512]; float* outs[2] = { L, R };
    for (int b = 0; b < blocks; ++b)
    {
        mpc::ProcessContext c; c.outputs = outs; c.numOutputs = 2; c.numFrames = 256; c.sampleRate = 44100;
        c.transport.valid = true; c.transport.playing = true; c.transport.ppqValid = true; c.transport.tempoValid = true;
        c.transport.bpm = bpm; c.transport.ppqPos = ppq;
        std::vector<mpc::MidiEvent> now;
        const double bps = bpm / 60.0 / 44100.0;
        for (auto& m : midi) { double at = m.sampleOffset / 1e6; if (at >= ppq && at < ppq + 256 * bps) { mpc::MidiEvent e = m; e.sampleOffset = (int) ((at - ppq) / bps); now.push_back (e); } }
        c.midi = now.data(); c.numMidiEvents = (int) now.size();
        d.process (c);
        for (int i = 0; i < 256; ++i) if (! std::isfinite (L[i])) { std::puts ("NaN!"); std::exit (1); }
        ppq += 256 * bps;
    }
}
static mpc::MidiEvent note (double beat, int n, int v) { mpc::MidiEvent e; e.sampleOffset = (int) (beat * 1e6); e.size = 3; e.data[0] = v ? 0x90 : 0x80; e.data[1] = (uint8_t) n; e.data[2] = (uint8_t) v; return e; }

int main()
{
    setenv ("MPC_PLUGIN_FOLDER", "/tmp/dd_plugfolder", 1);
    std::system ("mkdir -p /tmp/dd_plugfolder && rm -rf /tmp/dd_plugfolder/Daydream");
    Daydream d; d.prepare (44100, 256); d.tapGapMs = 0;
    double ppq = 0;
    // capture keys: Am - F - C - G whole-note chords + a bass note each bar, over 4 bars starting at bar 2
    d.set (kBars, 1.0f);                  // 4 bars
    d.set (kInput, (float) kInputKeys);
    const int chords[4][3] = { {57,60,64}, {53,57,60}, {48,52,55}, {55,59,62} }, bass[4] = { 45, 41, 36, 43 };
    std::vector<mpc::MidiEvent> midi;
    for (int b = 0; b < 4; ++b)
    {
        const double t = 4.0 + b * 4;
        for (int k = 0; k < 3; ++k) { midi.push_back (note (t, chords[b][k], 90)); midi.push_back (note (t + 3.8, chords[b][k], 0)); }
        midi.push_back (note (t, bass[b], 100)); midi.push_back (note (t + 1.9, bass[b], 0));
    }
    run (d, ppq, 3000, midi);             // ~ 35 beats
    std::this_thread::sleep_for (std::chrono::milliseconds (200));
    { std::lock_guard<std::mutex> l (d.genMutex); for (int r = 0; r < 5; ++r) std::printf ("%s %zu ", dream::roleName (r), d.source.parts[(size_t) r].size());
      for (auto& n : d.source.parts[0]) std::printf ("[%d %.2f %.2f] ", n.p, n.t, n.d); std::printf ("| %s %s:", dream::noteName (d.source.key.tonic), d.source.key.minor ? "min" : "maj"); for (auto& c : d.source.chords) std::printf (" %s@%.1f", dream::chordName (c.root, c.iv).c_str(), c.start); std::puts (""); }
    std::string s; d.formatValue (kSource, d.get (kSource), s); std::printf ("source after capture: %s\n", s.c_str());
    d.formatValue (kChordLabel, 0, s); std::printf ("chord row: %s\n", s.c_str());
    d.formatValue (kStatus, 0, s); std::printf ("status: %s\n", s.c_str());
    int bad = 0; auto check = [&] (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); bad += ! ok; };
    check (d.getInt (kInput) == 0 && d.getInt (kStart) == kStartKeys, "1.0's Input = Capture Keys becomes Start From = My Keys");
    d.formatValue (kListen, d.get (kListen), s); check (s.rfind ("Got it", 0) == 0, "listening line says it is done");
    // pads: note 36+5 -> variation 6
    d.set (kInput, (float) kInputPads);
    std::vector<mpc::MidiEvent> pads { note (ppq + 0.1, 41, 100) };
    run (d, ppq, 10, pads);
    check (d.getInt (kVariation) == 6 && d.getBool (kPadsPick), "a pad picks a dream");
    std::printf ("variation after pad: %d\n", d.getInt (kVariation));
    // export all
    d.set (kExportAll, 1.0f); d.set (kExportAll, 0.0f);
    std::system ("ls /tmp/dd_plugfolder/Daydream/MIDI\\ Out | head -3; ls /tmp/dd_plugfolder/Daydream/MIDI\\ Out | wc -l");
    // state round trip into a fresh instance
    std::vector<uint8_t> st; d.saveExtraState (st);
    Daydream e; e.prepare (44100, 256); e.tapGapMs = 0;
    for (int i = 0; i < kNumParams; ++i) e.set (i, d.get (i));
    e.loadExtraState (st.data(), st.size());
    std::string a, b; d.formatValue (kChordLabel, 0, a); e.formatValue (kChordLabel, 0, b);
    std::printf ("restored chord row %s (%s)\n", b.c_str(), a == b ? "match" : "MISMATCH");
    // every genre x evolve x dream
    for (int g = 0; g < 10; ++g) { e.set (kGenre, (float) g); e.set (kEvolve, 1); e.set (kEvolve, 0); e.set (kDream, 1); e.set (kDream, 0); run (e, ppq, 50); }
    check (a == b, "restored chord row");
    check (e.getInt (kStart) == kStartDream, "More Like This sets Start From = A Dream");
    d.formatValue (kSaveNote, 0, s); check (d.getBool (kSaved) && s == "Saved all 8 dreams", "save note");
    d.set (kVariation, 2); check (! d.getBool (kSaved), "save note clears");
    // START: files
    { Daydream f; f.prepare (44100, 256); f.tapGapMs = 0; f.midiFiles = { "/nope/a.mid", "/nope/b.mid", "/nope/c.mid" };
      f.set (kStart, kStartFile); check (f.getInt (kSource) == 1, "A MIDI File picks the first file");
      f.set (kFilePrev, 1); f.set (kFilePrev, 0); check (f.getInt (kSource) == 3, "back wraps round");
      f.set (kFileNext, 1); f.set (kFileNext, 0); check (f.getInt (kSource) == 1 && f.getInt (kStart) == kStartFile, "next wraps round");
      f.set (kStart, kStartStyle); check (f.getInt (kSource) == 0 && ! f.source.valid, "The Style drops the file"); }
    // hearing yourself, and the state of a 1.0 project
    { Daydream f; f.prepare (44100, 256); f.tapGapMs = 0; double q = 0; f.set (kBars, 1); f.set (kStart, kStartKeys);
      std::vector<mpc::MidiEvent> m { note (4.0, 60, 100), note (15.0, 60, 0) };
      run (f, q, 420, m); f.formatValue (kListen, f.get (kListen), s); check (s == "Listening, bar 1 of 4" || s == "Listening, bar 2 of 4", s.c_str());
      auto held = [&] { for (auto& v : f.synth.voices) if (v.active && ! v.releasing && v.role == 0 && v.note == 60 && v.gate > 5 * 44100) return true; return false; };
      check (held(), "a held key sounds");
      bool others = false; for (auto& v : f.synth.voices) others |= v.active && ! v.releasing && v.role != 4 && ! (v.role == 0 && v.note == 60);
      check (! others, "only the dream's drums play along");
      run (f, q, 900, m); check (! held(), "and stops when lifted");
      run (f, q, 1200, m); std::this_thread::sleep_for (std::chrono::milliseconds (150)); check (f.source.valid, "captured");
      std::vector<uint8_t> x; f.saveExtraState (x);
      Daydream g; g.prepare (44100, 256); g.tapGapMs = 0; g.set (kInput, kInputKeys); g.set (kInput, 0); g.quiet (kStart, 0); g.loadExtraState (x.data(), x.size());
      check (g.getInt (kStart) == kStartKeys && g.captureState.load() == 0, "a restored capture isn't listening again");
      x.resize (x.size() - 12); Daydream h; h.prepare (44100, 256); h.tapGapMs = 0; h.loadExtraState (x.data(), x.size());
      check (h.getInt (kStart) == kStartKeys, "a 1.0 project lights the right START card"); }
    std::puts (bad ? "FAILED" : "ok");
    return bad ? 1 : 0;
}
