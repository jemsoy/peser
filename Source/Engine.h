#pragma once
#include "Bank.h"
#include <array>

// Every control, in one table
#define PESER_PARAMS(X) \
    X (attack,    "Attack",           0, 20000, 0.2f, 0,     ms) \
    X (decay,     "Decay",            5, 20000, 0.2f, 600,   ms) \
    X (sustain,   "Sustain",          0, 100,   1.0f, 100,   percent) \
    X (release,   "Release",          5, 20000, 0.2f, 250,   ms) \
    X (tone,      "Filter Frequency", 20, 20000, 0.2f, 20000, hz) \
    X (res,       "Filter Resonance", 0, 100,   1.0f, 0,     percent) \
    X (drive,     "Filter Drive",     0, 24,    1.0f, 0,     db) \
    X (keytrack,  "Filter Key",       0, 100,   1.0f, 0,     percent) \
    X (fenv,      "Filter Env Amount", -72, 72, 1.0f, 0,     semis) \
    X (fattack,   "Filter Attack",    0, 20000, 0.2f, 0,     ms) \
    X (fdecay,    "Filter Decay",     5, 20000, 0.2f, 600,   ms) \
    X (fsustain,  "Filter Sustain",   0, 100,   1.0f, 0,     percent) \
    X (frelease,  "Filter Release",   5, 20000, 0.2f, 250,   ms) \
    X (penv,      "Pitch Env Amount", -48, 48,  1.0f, 0,     semis) \
    X (pattack,   "Pitch Attack",     0, 20000, 0.2f, 0,     ms) \
    X (pdecay,    "Pitch Decay",      5, 20000, 0.2f, 200,   ms) \
    X (psustain,  "Pitch Sustain",    0, 100,   1.0f, 0,     percent) \
    X (prelease,  "Pitch Release",    5, 20000, 0.2f, 250,   ms) \
    X (lforate,   "LFO Rate",         0.05f, 30, 0.4f, 5,    rate) \
    X (lfoattack, "LFO Attack",       0, 5000,  0.4f, 0,     ms) \
    X (lfopitch,  "LFO to Pitch",     0, 1200,  0.4f, 0,     cents) \
    X (lfofilter, "LFO to Filter",    0, 48,    1.0f, 0,     semis) \
    X (lfovolume, "LFO to Volume",    0, 100,   1.0f, 0,     percent) \
    X (lfopan,    "LFO to Pan",       0, 100,   1.0f, 0,     percent) \
    X (transpose, "Transpose",        -48, 48,  1.0f, 0,     whole) \
    X (detune,    "Detune",           -50, 50,  1.0f, 0,     cents) \
    X (glide,     "Glide Time",       0, 2000,  0.4f, 80,    ms) \
    X (spread,    "Spread",           0, 100,   1.0f, 0,     percent) \
    X (pan,       "Pan",              -100, 100, 1.0f, 0,    side) \
    X (voices,    "Voices",           1, 32,    1.0f, 24,    count) \
    X (velocity,  "Velocity",         0, 100,   1.0f, 50,    percent) \
    X (volume,    "Volume",           -40, 6,   2.0f, -10,   db) \
    X (start,     "Start",            0, 100,   1.0f, 0,     percent) \
    X (end,       "End",              0, 100,   1.0f, 100,   percent) \
    X (loopstart, "Loop Start",       0, 100,   1.0f, 40,    percent) \
    X (fade,      "Loop Fade",        0, 100,   1.0f, 30,    percent)

#define PESER_CHOICES(X) \
    X (mode,      "Mode",        0, "Classic|One-Shot") \
    X (loop,      "Loop",        1, "No loop|Auto|Manual") \
    X (reverse,   "Reverse",     0, "Off|On") \
    X (ftype,     "Filter Type", 0, "Low 12|Low 24|High 12|High 24|Band|Notch") \
    X (lfoshape,  "LFO Shape",   0, "Sine|Triangle|Square|Saw|Random") \
    X (lfosync,   "LFO Sync",    0, "Free|1 bar|1/2|1/4|1/8|1/8 T|1/16") \
    X (glidemode, "Glide Mode",  0, "No glide|Portamento|Glide")

namespace P
{
enum Id {
   #define X(id, name, lo, hi, skew, def, text) id,
    PESER_PARAMS (X)
   #undef X
   #define X(id, name, def, options) id,
    PESER_CHOICES (X)
   #undef X
    count_ };
}
using Values = std::array<float, P::count_>;

struct Env
{
    struct Rates { float up, down, hold, off; };
    static Rates rates (const Values& v, int first, float sr)
    {
        auto secs = [&] (int i) { return juce::jmax (0.0005f, v[(size_t) (first + i)] * 0.001f) * sr; };
        return { 1.0f / secs (0), 5.0f / secs (1), v[(size_t) first + 2] * 0.01f, 6.9078f / secs (3) };
    }
    float v = 0;
    enum { rising, falling, releasing } stage = rising;
    void go (const Rates& r, float n) // move on by n samples
    {
        if (stage == rising) { v += r.up * n; if (v >= 1) { v = 1; stage = falling; } }
        else if (stage == falling) v = r.hold + (v - r.hold) * std::exp (-r.down * n);
        else v *= std::exp (-r.off * n);
    }
};

struct Svf
{
    float a[2] {}, b[2] {};
    struct Coef { float g, k, a1; };
    static Coef coef (float hz, float res, float sr)
    {
        const float g = std::tan (juce::MathConstants<float>::pi * juce::jlimit (16.0f, sr * 0.45f, hz) / sr), k = 1.414f * (1 - res) + 0.04f * res;
        return { g, k, 1 / (1 + g * (g + k)) };
    }
    // kind: 0 low, 1 high, 2 band, 3 notch
    float run (int c, float x, const Coef& q, int kind)
    {
        const float v1 = q.a1 * (b[c] + q.g * (x - a[c])), v2 = a[c] + q.g * v1;
        b[c] = 2 * v1 - b[c];
        a[c] = 2 * v2 - a[c];
        return kind == 0 ? v2 : kind == 1 ? x - q.k * v1 - v2 : kind == 2 ? q.k * v1 : x - q.k * v1;
    }
};

class Engine
{
public:
    static constexpr int total = 48, chunk = 16;
    std::array<std::atomic<float>, total> heads; // where each sounding voice is in its sample, for the window
    std::atomic<int> lastRoot { 60 };
    Bank::Ptr bank;
    Values v {};
    float beatHz = 2;

    Engine() { for (auto& h : heads) h = -1.0f; }

    void prepare (double rate) { sr = (float) rate; for (auto& o : voice) o = {}; held.clear(); pedal = false; bend = 0; }

    void handle (const juce::MidiMessage& m)
    {
        if (m.isNoteOn()) noteOn (m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff()) noteOff (m.getNoteNumber());
        else if (m.isPitchWheel()) bend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f;
        else if (m.isSustainPedalOn()) pedal = true;
        else if (m.isSustainPedalOff()) { pedal = false; for (auto& o : voice) if (o.pedalled) release (o); }
        else if (m.isAllNotesOff()) { held.clear(); for (auto& o : voice) if (o.on) release (o); }
        else if (m.isAllSoundOff()) { held.clear(); for (auto& o : voice) kill (o); }
    }

    void render (float* const* out, int channels, int from, int n)
    {
        while (n > 0)
        {
            const int len = juce::jmin (chunk, n);
            for (auto& o : voice) if (o.on) renderVoice (o, out, channels, from, len);
            from += len; n -= len;
        }
        for (size_t i = 0; i < total; ++i)
            heads[i] = voice[i].on && voice[i].env.stage != Env::releasing ? (float) (voice[i].pos[0] / voice[i].s->length) : -1.0f;
    }

private:
    struct Voice
    {
        bool on = false, down = false, pedalled = false, dying = false, oneShot = false, reversed = false;
        int note = 0;
        juce::uint32 age = 0;
        Bank::Ptr bank;
        const Sample* s = nullptr;
        double pos[2] {}, begin = 0, stop = 0, loopStart = 0, loopEnd = 0, fade = 0;
        float level = 1, slide = 0, lfoPhase = 0, lfoAge = 0, lfoRandom = 0;
        float gainL = -1, gainR = -1;
        Env env, fenv, penv;
        Svf f1, f2;
    };

    float get (P::Id i) const { return v[(size_t) i]; }

    static void release (Voice& o) { o.down = o.pedalled = false; o.env.stage = o.fenv.stage = o.penv.stage = Env::releasing; }
    static void kill (Voice& o) { if (o.on) { release (o); o.dying = true; } }

    void noteOn (int note, float velocity)
    {
        for (int i = held.size(); --i >= 0;) if (held[i] == note) held.remove (i);
        if (held.size() < 64) held.add (note);
        const int glide = (int) get (P::glidemode);

        if (glide == 2)
        {
            for (auto& o : voice)
                if (o.on && o.down && ! o.dying) { o.slide += (float) (o.note - note); o.note = lastNote = note; return; }
            for (auto& o : voice) kill (o);
        }
        for (auto& o : voice) if (o.on && o.note == note && (o.down || o.pedalled) && ! o.oneShot) release (o);

        const int played = note + juce::roundToInt (get (P::transpose));
        const Sample* s = bank != nullptr ? bank->find (played) : nullptr;
        if (s == nullptr) return;

        int sounding = 0;
        for (auto& o : voice) sounding += o.on && ! o.dying;
        while (sounding-- >= (int) get (P::voices))
        {
            Voice* oldest = nullptr;
            for (auto& o : voice) // let go of released notes first
                if (o.on && ! o.dying && (oldest == nullptr || std::make_pair (o.down, o.age) < std::make_pair (oldest->down, oldest->age))) oldest = &o;
            if (oldest != nullptr) kill (*oldest);
        }
        Voice* free = nullptr;
        for (auto& o : voice) if (! o.on) { free = &o; break; }
        if (free == nullptr) for (auto& o : voice) if (free == nullptr || o.age < free->age) free = &o;

        Voice& o = *free;
        const auto keep = o.bank; // the loader still holds this too, so nothing is freed here
        o = {};
        o.on = o.down = true;
        o.note = note; o.age = ++clock; o.bank = bank; o.s = s;
        o.oneShot = get (P::mode) > 0.5f;
        o.reversed = get (P::reverse) > 0.5f;
        const float sens = get (P::velocity) * 0.01f;
        o.level = 1 - sens + sens * velocity;
        if (glide == 1 && lastNote >= 0) o.slide = (float) (lastNote - note);
        lastNote = note;
        o.lfoRandom = random.nextFloat() * 2 - 1;
        lastRoot = s->root;
        region (o);
        o.pos[0] = o.pos[1] = o.begin;
    }

    // works out which part of the sample plays and loops
    void region (Voice& o)
    {
        const Sample& s = *o.s;
        const double len = s.length;
        o.begin = juce::jmin (len - 8, get (P::start) * 0.01 * len);
        o.stop = juce::jmax (o.begin + 8, get (P::end) * 0.01 * len);
        const int kind = o.oneShot ? 0 : (int) get (P::loop);
        if (kind == 0) return;
        double a = 0, b = 0, fade = 0;
        bool match = true;
        if (kind == 1)
        {
            if (! s.loops()) return;
            a = s.loopStart; b = s.loopEnd; fade = s.rate * 0.12;
            if (o.reversed) { a = len - s.loopEnd; b = len - s.loopStart; }
            match = o.stop < b;
            if (match) { a -= b - o.stop; b = o.stop; }
            if (a < o.begin) { match = true; a = o.begin + 0.3 * (b - o.begin); }
        }
        else
        {
            a = juce::jmax (o.begin, get (P::loopstart) * 0.01 * len);
            b = o.stop;
            fade = get (P::fade) * 0.01 * (b - a);
        }
        if (b - a < s.rate * 0.001) return;
        if (match) a = snap (o, a, b);
        o.loopStart = a; o.loopEnd = b;
        o.fade = juce::jmin (fade, a, b - a);
    }

    // moves the loop start a little so the wave lines up with the end
    static double snap (const Voice& o, double a, double b)
    {
        const int w = 256, reach = (int) (o.s->rate * 0.006), ia = (int) a, ib = (int) b;
        if (ib - ia < reach * 2 + w || ib < w) return a;
        const float* x = o.s->audio.getReadPointer (0);
        const int n = o.s->length;
        auto at = [&] (int k) { return x[o.reversed ? n - 1 - k : k]; };
        float best = 1.0e30f; int pick = ia;
        for (int s = juce::jmax (w * 2, ia - reach); s < ia + reach; ++s)
        {
            float d = 0;
            for (int i = 1; i <= w && d < best; ++i) { const float e = at (s - i * 2) - at (ib - i * 2); d += e * e; }
            if (d < best) { best = d; pick = s; }
        }
        return pick + (b - ib);
    }

    void noteOff (int note)
    {
        for (int i = held.size(); --i >= 0;) if (held[i] == note) held.remove (i);
        for (auto& o : voice)
        {
            if (! o.on || ! o.down || o.note != note || o.oneShot) continue;
            if ((int) get (P::glidemode) == 2 && ! held.isEmpty()) // slide back to the key still held
            {
                o.slide += (float) (note - held.getLast());
                o.note = lastNote = held.getLast();
            }
            else if (pedal) { o.down = false; o.pedalled = true; }
            else release (o);
        }
    }

    static float read (const Voice& o, const float* x, double p)
    {
        const int n = o.s->length, k = (int) p;
        const float t = (float) (p - k);
        auto at = [&] (int i) { return i < 0 || i >= n ? 0.0f : x[o.reversed ? n - 1 - i : i]; };
        const float y0 = at (k - 1), y1 = at (k), y2 = at (k + 1), y3 = at (k + 2);
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2 * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }

    static float fetch (const Voice& o, const float* x, double p)
    {
        const float y = read (o, x, p);
        const double into = p - (o.loopEnd - o.fade);
        if (o.loopEnd <= 0 || into <= 0) return y;
        const float t = juce::jmin (1.0f, (float) (into / o.fade)), g = t * t * (3 - 2 * t);
        return y + g * (read (o, x, p - (o.loopEnd - o.loopStart)) - y);
    }

    void renderVoice (Voice& o, float* const* out, int channels, int from, int n)
    {
        const float fn = (float) n;
        // LFO
        static constexpr float beats[] = { 0, 4, 2, 1, 0.5f, 1.0f / 3, 0.25f };
        const int sync = (int) get (P::lfosync);
        const float rate = sync == 0 ? get (P::lforate) : beatHz / beats[sync];
        const float ph = o.lfoPhase;
        float lfo = 0;
        switch ((int) get (P::lfoshape))
        {
            case 0: lfo = std::sin (ph * juce::MathConstants<float>::twoPi); break;
            case 1: lfo = 1 - 4 * std::abs (std::fmod (ph + 0.25f, 1.0f) - 0.5f); lfo = -lfo; break;
            case 2: lfo = ph < 0.5f ? 1.0f : -1.0f; break;
            case 3: lfo = 1 - 2 * ph; break;
            default: lfo = o.lfoRandom; break;
        }
        const float rise = get (P::lfoattack) * 0.001f * sr;
        if (rise > 1) lfo *= juce::jmin (1.0f, o.lfoAge / rise);
        o.lfoAge += fn;
        o.lfoPhase += rate * fn / sr;
        while (o.lfoPhase >= 1) { o.lfoPhase -= 1; o.lfoRandom = random.nextFloat() * 2 - 1; }

        // pitch
        const float pe = o.penv.v, fe = o.fenv.v;
        o.penv.go (Env::rates (v, P::pattack, sr), fn);
        o.fenv.go (Env::rates (v, P::fattack, sr), fn);
        const float semis = (float) o.note + get (P::transpose) + bend + get (P::detune) * 0.01f + o.slide
                          + pe * get (P::penv) + lfo * get (P::lfopitch) * 0.01f - (float) o.s->root;
        const float glideSamples = get (P::glide) * 0.001f * sr;
        o.slide = glideSamples < 1 || get (P::glidemode) < 0.5f ? 0.0f : o.slide * std::exp (-4.0f * fn / glideSamples);
        const double base = o.s->rate / sr;
        const float wide = get (P::spread) * 0.0015f; // up to 15 cents each way
        const double step[2] = { base * std::exp2 ((semis - wide) / 12.0f), base * std::exp2 ((semis + wide) / 12.0f) };
        const bool two = wide > 0;

        // filter
        const int type = (int) get (P::ftype), kind = type < 2 ? 0 : type < 4 ? 1 : type - 2;
        const bool steep = type == 1 || type == 3;
        const float move = fe * get (P::fenv) + lfo * get (P::lfofilter) + ((float) o.note - 60) * get (P::keytrack) * 0.01f;
        const float hz = get (P::tone) * std::exp2 (move / 12.0f);
        const bool filtering = kind != 0 || hz < 19500 || get (P::res) > 0.5f;
        const auto q = Svf::coef (hz, get (P::res) * 0.01f, sr);
        const auto q2 = Svf::coef (hz, 0, sr);
        const float push = juce::Decibels::decibelsToGain (get (P::drive)), pull = 1 / std::sqrt (push);
        const bool driven = push > 1.001f;

        // level and place
        const float side = juce::jlimit (-1.0f, 1.0f, get (P::pan) * 0.01f + lfo * get (P::lfopan) * 0.01f);
        const float amp = o.level * (1 - get (P::lfovolume) * 0.01f * 0.5f * (1 - lfo));
        const float gl = amp * juce::jmin (1.0f, 1 - side), gr = amp * juce::jmin (1.0f, 1 + side);
        if (o.gainL < 0) { o.gainL = gl; o.gainR = gr; }
        const float dl = (gl - o.gainL) / fn, dr = (gr - o.gainR) / fn;

        auto rates = Env::rates (v, P::attack, sr);
        if (o.dying) rates.off = 6.9078f / (0.006f * sr);
        const float fall = std::exp (-rates.off), settle = std::exp (-rates.down);

        const float* xl = o.s->audio.getReadPointer (0);
        const float* xr = o.s->audio.getReadPointer (o.s->audio.getNumChannels() - 1);
        const bool stereo = two || xl != xr;
        const float edge = (float) o.s->rate * 0.003f;

        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < 2; ++c)
                if (o.loopEnd > 0) while (o.pos[c] >= o.loopEnd) o.pos[c] -= o.loopEnd - o.loopStart;
            if (o.loopEnd <= 0 && o.pos[1] >= o.stop) { finish (o); return; }

            auto& e = o.env;
            if (e.stage == Env::rising) { e.v += rates.up; if (e.v >= 1) { e.v = 1; e.stage = Env::falling; } }
            else if (e.stage == Env::falling) e.v = rates.hold + (e.v - rates.hold) * settle;
            else { e.v *= fall; if (e.v < 0.0005f) { finish (o); return; } }

            float l = fetch (o, xl, o.pos[0]), r = stereo ? fetch (o, xr, o.pos[two ? 1 : 0]) : l;
            if (o.loopEnd <= 0)
            {
                const float g = juce::jlimit (0.0f, 1.0f, (float) (o.stop - o.pos[1]) / edge);
                l *= g; r *= g;
            }
            if (driven) { l = std::tanh (l * push) * pull; r = stereo ? std::tanh (r * push) * pull : l; }
            if (filtering)
            {
                l = o.f1.run (0, l, q, kind);
                if (steep) l = o.f2.run (0, l, q2, kind);
                if (stereo) { r = o.f1.run (1, r, q, kind); if (steep) r = o.f2.run (1, r, q2, kind); }
                else { r = l; }
            }
            o.gainL += dl; o.gainR += dr;
            l *= e.v * o.gainL; r *= e.v * o.gainR;
            if (channels > 1) { out[0][from + i] += l; out[1][from + i] += r; }
            else out[0][from + i] += 0.5f * (l + r);
            o.pos[0] += step[0]; o.pos[1] += step[1];
        }
        if (! stereo) { o.f1.a[1] = o.f1.a[0]; o.f1.b[1] = o.f1.b[0]; o.f2.a[1] = o.f2.a[0]; o.f2.b[1] = o.f2.b[0]; }
    }

    static void finish (Voice& o) { o.on = o.down = o.pedalled = false; o.s = nullptr; o.bank = nullptr; }

    std::array<Voice, total> voice;
    juce::Array<int> held;
    juce::Random random;
    float sr = 44100, bend = 0;
    int lastNote = -1;
    bool pedal = false;
    juce::uint32 clock = 0;
};
