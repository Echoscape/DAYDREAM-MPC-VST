// Drives Daydream the way an MPC's screen does: every tap arrives as two presses, and every value the plugin reports
// is written straight back. Optional argument: a 1.0 build of the plugin, whose saved project is then loaded into this one.
//   g++ -std=c++17 -I<sdk>/framework -Isrc tests/touch_test.cpp -o touch_test -lpthread -ldl && ./touch_test [old.so]
#include "mpc_plugin.h"
#include "../src/DreamEngine.h"
#include "../src/DreamSynth.h"
#include <atomic>
#include <chrono>
#include <dirent.h>
#include <dlfcn.h>
#include <mutex>
#include <sys/stat.h>
#include <thread>
#define private public
#include "../src/Daydream.cpp"
#undef private

static std::atomic<int> reports[kNumParams];
static VstIntPtr host (AEffect* e, VstInt32 op, VstInt32 i, VstIntPtr, void*, float v)
{
    if (op == audioMasterVersion) return 2400;
    if (op == audioMasterAutomate && i >= 0 && i < kNumParams) { ++reports[i]; e->setParameter (e, i, v); }
    return 0;
}
static int bad = 0;
static void check (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what); bad += ! ok; }
static void wait (int ms) { std::this_thread::sleep_for (std::chrono::milliseconds (ms)); }
static void press (AEffect* e, int i) { e->setParameter (e, i, 1); e->setParameter (e, i, 0); }
static void tap (AEffect* e, int i) { press (e, i); wait (90); press (e, i); wait (300); }
static void audio (AEffect* e) { static float l[128], r[128]; float* o[2] = { l, r }; e->processReplacing (e, o, o, 128); }
static int files (const std::string& dir) { int n = 0; if (DIR* d = opendir (dir.c_str())) { while (dirent* f = readdir (d)) n += f->d_name[0] != '.'; closedir (d); } return n; }

int main (int argc, char** argv)
{
    AEffect* e = VSTPluginMain (host);
    auto& d = *static_cast<Daydream*> (static_cast<mpc::Plugin*> (e->object));
    e->dispatcher (e, effOpen, 0, 0, nullptr, 0); e->dispatcher (e, effSetSampleRate, 0, 0, nullptr, 44100); e->dispatcher (e, effMainsChanged, 0, 1, nullptr, 0);
    wait (100); check (reports[kStatus] == 0, "nothing is reported before the first audio block");
    audio (e);

    d.midiFiles = { "/nope/a.mid", "/nope/b.mid", "/nope/c.mid", "/nope/d.mid" };
    const float fileCard = d.param (kStart).toNormalised (kStartFile);
    e->setParameter (e, kStart, fileCard); wait (90); e->setParameter (e, kStart, fileCard); wait (100);
    check (d.getInt (kSource) == 1 && reports[kSource] > 0, "A MIDI File picks file 1 and tells the screen");
    tap (e, kFileNext); check (d.getInt (kSource) == 2, "one tap on next moves one file");
    tap (e, kFileNext); check (d.getInt (kSource) == 3, "and one more on the next tap");
    tap (e, kFilePrev); check (d.getInt (kSource) == 2, "one tap back moves one file");
    check (d.getInt (kStart) == kStartFile, "still on A MIDI File");

    uint32_t s0 = d.seed; press (e, kDream); uint32_t s1 = d.seed; wait (90); press (e, kDream); wait (300);
    check (s1 != s0 && d.seed == s1, "one tap on New Dreams dreams once");
    tap (e, kEvolve); check (d.getInt (kStart) == kStartDream && reports[kStart] > 0, "More Like This moves the START card and tells the screen");
    check (d.customSource.load(), "and the reported values coming back don't undo it");

    const std::string out = d.outFolder; const int before = files (out); reports[kSaved] = 0;
    tap (e, kExport); check (files (out) == before + 1, "one tap on Save writes one file");
    check (d.getBool (kSaved) && reports[kSaved] > 0, "the saved note shows");
    d.change (kVariation, 5); wait (100); check (reports[kVariation] > 0 && d.getInt (kVariation) == 5 && ! d.getBool (kSaved), "a pad moves the lit moon");

    e->setParameter (e, kStart, d.param (kStart).toNormalised (kStartKeys)); wait (100); audio (e); wait (100);
    check (d.getInt (kStart) == kStartKeys && d.captureState.load() == 1 && reports[kListen] > 0, "My Keys listens and says so");

    if (argc > 1)
    {
        void* lib = dlopen (argv[1], RTLD_NOW | RTLD_LOCAL);
        auto entry = lib ? (AEffect* (*) (audioMasterCallback)) dlsym (lib, "VSTPluginMain") : nullptr;
        check (entry != nullptr, "loads the old build"); if (! entry) return 1;
        AEffect* o = entry (nullptr); o->dispatcher (o, effOpen, 0, 0, nullptr, 0);
        for (int i = 0; i < o->numParams; ++i) if (i < kDream || i == kPadBase || (i >= kModeChords && i <= kMidiOut)) o->setParameter (o, i, i == kSource ? 0.0f : (float) ((i * 37) % 100) / 100.0f);
        o->setParameter (o, kInput, 1.0f / 3);                  // Pads
        void* chunk = nullptr; const VstIntPtr size = o->dispatcher (o, effGetChunk, 0, 0, &chunk, 0);
        e->dispatcher (e, effSetChunk, 0, size, chunk, 0); audio (e); wait (150);
        int same = 1; for (int i = 0; i < kStatus; ++i) if (i != kInput && std::fabs (o->getParameter (o, i) - e->getParameter (e, i)) > 1e-3f) { same = 0; std::printf ("     differs: %d\n", i); }
        check (size > 0 && same, "a 1.0 project keeps every setting");
        check (d.getBool (kPadsPick) && d.getInt (kInput) == 0, "its Pads mode becomes Pads Pick Dreams");
        check (d.getInt (kStart) == kStartStyle, "its START card is The Style");
        char a[256], b[256]; o->dispatcher (o, effGetParamDisplay, kChordLabel, 0, a, 0); e->dispatcher (e, effGetParamDisplay, kChordLabel, 0, b, 0);
        std::printf ("     1.0: %s\n     1.1: %s\n", a, b); check (std::strcmp (a, b) == 0, "and the same music");
        o->dispatcher (o, effClose, 0, 0, nullptr, 0);
    }
    e->dispatcher (e, effClose, 0, 0, nullptr, 0);
    std::puts (bad ? "FAILED" : "ok");
    return bad ? 1 : 0;
}
