// DreamSynth.h - the built-in sounds Daydream plays its variations with.
// Chords = two detuned saws, Bass = sine + triangle with 808-style glide (mono),
// Melody = soft square + sine octave, Arp = triangle pluck, Drums = synthesized kit.
// Realtime-safe: fixed voice pool, no allocation, no per-sample exp/pow (decays are multipliers).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace dream
{
inline float fastSin (double phase)            // sin(2*pi*phase), parabolic approximation
{
    double q = phase - std::floor (phase);
    float sign = 1.0f;
    if (q >= 0.5) { q -= 0.5; sign = -1.0f; }
    const float x = (float) (q * 2.0);
    float y = 4.0f * x * (1.0f - x);
    y += 0.225f * (y * y - y);
    return sign * y;
}

inline float polyBlep (double t, double dt)
{
    if (t < dt) { t /= dt; return (float) (t + t - t * t - 1.0); }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
    return 0.0f;
}

class Synth
{
public:
    static constexpr int kVoices = 40;

    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { for (auto& v : voices) v.active = false; bassVoice = -1; }
    void setLevels (const float* lv) { for (int i = 0; i < 5; ++i) { level[i] = lv[i]; levelStep[i] = 0; } }

    // Mod matrix, once per control step of n samples: levels glide to lv, pitch (semitones) and brightness (-1..1, in
    // steps of three octaves) act on everything but the drums. clearMods() gives back the plain sound.
    void setMods (const float* lv, float semitones, float bright, int n)
    {
        for (int i = 0; i < 5; ++i) { levelStep[i] = (lv[i] - level[i]) / (float) n; }
        pitchMod = std::pow (2.0, semitones / 12.0);
        const float k = std::pow (2.0f, 3.0f * bright);
        brightOn = std::fabs (bright) > 1e-4f;
        static const double hzOf[4] = { 2600, 1000, 3400, 3000 };
        if (brightOn) for (int i = 0; i < 4; ++i) roleLp[i] = std::min (0.98f, coef (hzOf[i] * k));
    }
    void clearMods() { pitchMod = 1; brightOn = false; }

    // role 0 chords, 1 bass, 2 melody, 3 arp, 4 drums. durSamples = gate length.
    void noteOn (int role, int note, float vel, double durSamples)
    {
        const float v = std::clamp (vel / 127.0f, 0.0f, 1.0f);
        if (role == 1 && bassVoice >= 0 && voices[bassVoice].active && voices[bassVoice].role == 1 && ! voices[bassVoice].releasing)
        {
            Voice& b = voices[bassVoice];                                   // legato: glide to the new note
            b.target = hz (note); b.glide = std::pow (b.target / b.freq, 1.0 / (0.06 * sr));
            b.gate = durSamples; b.vel = v; b.note = note;
            return;
        }
        Voice& w = grab();
        w = Voice();
        w.active = true; w.role = role; w.note = note; w.vel = v; w.gate = durSamples;
        w.freq = w.target = hz (note);
        switch (role)
        {
            case 0: w.att = 1.0f / (float) (0.02 * sr); w.rel = 1.0f / (float) (0.28 * sr); w.peak = 0.07f; w.lp = coef (2600); break;
            case 1: w.att = 1.0f / (float) (0.004 * sr); w.rel = 1.0f / (float) (0.09 * sr); w.peak = 0.42f; w.lp = coef (1000); bassVoice = (int) (&w - voices); break;
            case 2: w.att = 1.0f / (float) (0.008 * sr); w.rel = 1.0f / (float) (0.12 * sr); w.peak = 0.11f; w.lp = coef (3400); break;
            case 3: w.att = 1.0f / (float) (0.002 * sr); w.rel = 1.0f / (float) (0.06 * sr); w.peak = 0.10f; w.lp = coef (3000); w.decay = decayCoef (0.22); break;
            default: setupDrum (w, note); break;
        }
    }

    void allOff() { for (auto& v : voices) if (v.active) v.releasing = true; }

    // The key was lifted: only for notes played by hand (long gates), not the sequence's own.
    void release (int role, int note) { for (auto& v : voices) if (v.active && ! v.releasing && v.role == role && v.note == note && v.gate > 5.0 * sr) v.releasing = true; }

    void render (float* L, float* R, int n)
    {
        for (auto& v : voices)
        {
            if (! v.active) continue;
            const float lvl0 = level[v.role], dl = levelStep[v.role];
            for (int i = 0; i < n; ++i)
            {
                const float s = tick (v) * (lvl0 + dl * (float) i);
                L[i] += s * v.panL; R[i] += s * v.panR;
                if (! v.active) break;
            }
        }
        for (int i = 0; i < 5; ++i) level[i] += levelStep[i] * (float) n;
    }

private:
    struct Voice
    {
        bool active = false, releasing = false;
        int role = 0, note = 60, drum = 0;
        float vel = 1, peak = 0.1f, env = 0, att = 0.01f, rel = 0.001f, decay = 1, lp = 0.2f, lp2 = 0.2f, z1 = 0, z2 = 0, z3 = 0, panL = 0.707f, panR = 0.707f;
        double gate = 0, freq = 440, target = 440, glide = 1, ph1 = 0, ph2 = 0, pitchMul = 1, bodyFreq = 0;
        float noiseAmp = 0, bodyAmp = 0, bodyDecay = 1, hp = 0, hpz = 0;
        int bursts = 0; double burstLeft = 0;
    };

    double hz (int note) const { return 440.0 * std::pow (2.0, (note - 69) / 12.0); }
    float coef (double f) const { return (float) (1.0 - std::exp (-6.283185307 * f / sr)); }
    float decayCoef (double seconds) const { return (float) std::exp (-6.9 / (seconds * sr)); }   // -60 dB after `seconds`

    Voice& grab()
    {
        for (auto& v : voices) if (! v.active) return v;
        Voice* q = &voices[0];                                  // steal the quietest
        for (auto& v : voices) if (v.env < q->env) q = &v;
        if (q == &voices[bassVoice < 0 ? 0 : bassVoice]) bassVoice = -1;
        return *q;
    }

    float noise() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (float) (int32_t) seed * (1.0f / 2147483648.0f); }

    void setupDrum (Voice& w, int note)
    {
        w.drum = note; w.att = 1.0f; w.env = 1.0f;
        switch (note)
        {
            case 36: w.bodyFreq = 155; w.pitchMul = std::pow (42.0 / 155.0, 1.0 / (0.2 * sr)); w.bodyAmp = 1.0f; w.bodyDecay = decayCoef (0.38); w.peak = 0.95f; break;     // kick
            case 38: case 40: w.bodyFreq = 190; w.pitchMul = 1; w.bodyAmp = 0.45f; w.bodyDecay = decayCoef (0.12); w.noiseAmp = 0.7f; w.decay = decayCoef (0.2); w.lp = coef (5000); w.hp = coef (900); w.peak = 0.55f; break;
            case 39: w.noiseAmp = 0.9f; w.decay = decayCoef (0.16); w.lp = coef (2600); w.hp = coef (700); w.bursts = 3; w.burstLeft = 0.011 * sr; w.peak = 0.5f; break;      // clap
            case 42: case 44: w.noiseAmp = 1; w.decay = decayCoef (0.05); w.lp = coef (16000); w.hp = coef (7000); w.peak = 0.28f; w.panL = 0.6f; w.panR = 0.8f; break;
            case 46: w.noiseAmp = 1; w.decay = decayCoef (0.32); w.lp = coef (15000); w.hp = coef (6500); w.peak = 0.24f; w.panL = 0.6f; w.panR = 0.8f; break;
            case 49: case 57: w.noiseAmp = 1; w.decay = decayCoef (1.1); w.lp = coef (14000); w.hp = coef (5000); w.peak = 0.2f; break;
            case 37: w.noiseAmp = 0.8f; w.decay = decayCoef (0.035); w.lp = coef (4000); w.hp = coef (1800); w.bodyFreq = 820; w.pitchMul = 1; w.bodyAmp = 0.5f; w.bodyDecay = decayCoef (0.03); w.peak = 0.4f; break;
            default: w.bodyFreq = 110 * std::pow (2.0, (note - 45) / 12.0); w.pitchMul = std::pow (0.7, 1.0 / (0.2 * sr)); w.bodyAmp = 0.8f; w.bodyDecay = decayCoef (0.3); w.peak = 0.5f; break;
        }
    }

    float tick (Voice& v)
    {
        if (v.role == 4) return tickDrum (v);
        // envelope
        if (! v.releasing) { v.env = std::min (1.0f, v.env + v.att); if (--v.gate <= 0) v.releasing = true; }
        else { v.env -= v.rel; if (v.env <= 0) { v.active = false; return 0; } }
        if (v.role == 3) v.env *= v.decay;
        if (v.glide != 1.0) { v.freq *= v.glide; if ((v.glide > 1 && v.freq >= v.target) || (v.glide < 1 && v.freq <= v.target)) { v.freq = v.target; v.glide = 1; } }
        const double dt = v.freq * pitchMod / sr;
        float s = 0;
        switch (v.role)
        {
            case 0:
            {
                const double dt2 = dt * 1.0058;                 // ~10 cents apart
                float a = (float) (2 * v.ph1 - 1) - polyBlep (v.ph1, dt);
                float b = (float) (2 * v.ph2 - 1) - polyBlep (v.ph2, dt2);
                v.ph1 += dt; if (v.ph1 >= 1) v.ph1 -= 1; v.ph2 += dt2; if (v.ph2 >= 1) v.ph2 -= 1;
                s = 0.5f * (a + b); break;
            }
            case 1:
            {
                const float sine = fastSin (v.ph1), tri = (float) (v.ph1 < 0.5 ? 4 * v.ph1 - 1 : 3 - 4 * v.ph1);
                v.ph1 += dt; if (v.ph1 >= 1) v.ph1 -= 1;
                s = 0.75f * sine + 0.25f * tri; break;
            }
            case 2:
            {
                float sq = (v.ph1 < 0.5 ? 1.0f : -1.0f) + polyBlep (v.ph1, dt) - polyBlep (std::fmod (v.ph1 + 0.5, 1.0), dt);
                const float oct = fastSin (v.ph2);
                v.ph1 += dt; if (v.ph1 >= 1) v.ph1 -= 1; v.ph2 += dt * 2; if (v.ph2 >= 1) v.ph2 -= 1;
                s = 0.6f * sq + 0.4f * oct; break;
            }
            default:
            {
                const float tri = (float) (v.ph1 < 0.5 ? 4 * v.ph1 - 1 : 3 - 4 * v.ph1);
                const float sq = v.ph2 < 0.5 ? 0.3f : -0.3f;
                v.ph1 += dt; if (v.ph1 >= 1) v.ph1 -= 1; v.ph2 += dt * 1.003; if (v.ph2 >= 1) v.ph2 -= 1;
                s = tri + sq * 0.5f; break;
            }
        }
        const float lp = brightOn ? roleLp[v.role] : v.lp;
        v.z1 += lp * (s - v.z1);
        v.z2 += lp * (v.z1 - v.z2);
        return v.z2 * v.env * v.peak * v.vel;
    }

    float tickDrum (Voice& v)
    {
        float s = 0;
        if (v.bodyAmp > 0.0005f)
        {
            s += fastSin (v.ph1) * v.bodyAmp;
            v.ph1 += v.bodyFreq / sr; if (v.ph1 >= 1) v.ph1 -= 1;
            v.bodyFreq *= v.pitchMul; v.bodyAmp *= v.bodyDecay;
        }
        if (v.noiseAmp > 0.0005f)
        {
            float x = noise();
            v.z1 += v.lp * (x - v.z1); x = v.z1;
            v.hpz += v.hp * (x - v.hpz); x -= v.hpz;
            float a = v.noiseAmp;
            if (v.bursts > 0) { v.burstLeft -= 1; if (v.burstLeft <= 0) { --v.bursts; v.burstLeft = 0.011 * sr; v.noiseAmp = 0.9f; } }
            s += x * a;
            v.noiseAmp *= v.decay;
        }
        if (v.bodyAmp <= 0.0005f && v.noiseAmp <= 0.0005f) { v.active = false; return 0; }
        return s * v.peak * v.vel;
    }

    double sr = 44100;
    Voice voices[kVoices];
    int bassVoice = -1;
    float level[5] = { 0.8f, 0.8f, 0.8f, 0.8f, 0.8f }, levelStep[5] = {}, roleLp[4] = {};
    double pitchMod = 1; bool brightOn = false;
    uint32_t seed = 0x12345678u;
};
} // namespace dream
