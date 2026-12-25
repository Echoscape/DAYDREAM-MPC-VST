// Writes a few starter loops (chords + bass) into Content/MIDI so the Source knob has something on day one.
#include "../src/DreamEngine.h"
using namespace dream;
static void loop (const char* file, const char* name, std::vector<std::vector<int>> chords, std::vector<int> bass, int bpm)
{
    Part c; c.role = kChords; c.ch = 0; c.program = 5; c.name = std::string (name) + " Chords";
    Part b; b.role = kBass; b.ch = 1; b.program = 38; b.name = std::string (name) + " Bass";
    for (size_t i = 0; i < chords.size(); ++i)
    {
        for (int p : chords[i]) c.notes.push_back ({ (float) i * 4, 3.9f, p, 88, 0 });
        b.notes.push_back ({ (float) i * 4, 1.9f, bass[i], 100, 1 }); b.notes.push_back ({ (float) i * 4 + 2.5f, 1.4f, bass[i], 92, 1 });
    }
    const auto bytes = writeMidi ({ c, b }, bpm, name);
    std::FILE* f = std::fopen (file, "wb"); std::fwrite (bytes.data(), 1, bytes.size(), f); std::fclose (f);
}
int main()
{
    loop ("Content/MIDI/Starter - Am F C G.mid", "Starter Am F C G", { {57,60,64}, {53,57,60,64}, {55,60,64}, {55,59,62} }, { 45, 41, 36, 43 }, 120);
    loop ("Content/MIDI/Starter - Neo Soul Dm9 G13 Cmaj9 A7.mid", "Starter Neo Soul", { {53,57,60,64}, {53,57,59,64}, {52,55,59,62}, {55,59,61,64} }, { 38, 43, 36, 45 }, 86);
    loop ("Content/MIDI/Starter - Hyper Bb F Gm Eb.mid", "Starter Hyper", { {58,62,65,72}, {57,60,65,67}, {55,58,62,69}, {55,58,63,67} }, { 46, 41, 43, 39 }, 158);
}
