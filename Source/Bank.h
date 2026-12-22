#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>

// One recorded note. Held sounds get a loop so they last as long as the key is down.
struct Sample
{
    juce::AudioBuffer<float> audio; // has 4 spare samples at the end for interpolation
    double rate = 48000;
    int root = 60, length = 0, loopStart = 0, loopEnd = 0;
    bool loops() const { return loopEnd > loopStart; }

    void findLoop()
    {
        const int n = length, win = (int) (rate * 0.05);
        if (n < rate * 1.5) return;
        const float* x = audio.getReadPointer (0);
        std::vector<float> level;
        for (int i = 0; i + win <= n; i += win)
        {
            double e = 0;
            for (int k = 0; k < win; ++k) e += x[i + k] * x[i + k];
            level.push_back ((float) std::sqrt (e / win));
        }
        auto mean = [&level] (double a, double b)
        {
            const int from = (int) (a * (double) level.size()), to = juce::jmax (from + 1, (int) (b * (double) level.size()));
            double s = 0;
            for (int i = from; i < to; ++i) s += level[(size_t) i];
            return s / (to - from);
        };
        const double early = mean (0.2, 0.4), late = mean (0.6, 0.8);
        if (early < 1.0e-4 || late < early * 0.6) return; // a sound that dies away, like a piano

        int last = (int) level.size() - 1;
        while (last > 0 && level[(size_t) last] < late * 0.6) --last;
        const int end = last * win - (int) (rate * 0.05), fade = (int) (rate * 0.12);

        // find the earlier spot whose wave best matches the wave just before the end
        const int step = 4, w = (int) (rate * 0.17) / step;
        std::vector<float> d ((size_t) (n / step));
        for (size_t i = 0; i < d.size(); ++i) { const float* p = x + i * step; d[i] = 0.25f * (p[0] + p[1] + p[2] + p[3]); }
        auto match = [] (const float* a, const float* b, int len)
        {
            float ab = 0, bb = 1.0e-9f;
            for (int i = 0; i < len; ++i) { ab += a[i] * b[i]; bb += b[i] * b[i]; }
            return ab / std::sqrt (bb);
        };
        const int dEnd = end / step, first = juce::jmax (w, fade / step + 1, (int) (end * 0.30) / step), stop = (int) (end * 0.60) / step;
        if (stop <= first) return;
        float best = -1.0e9f; int at = first;
        for (int s = first; s < stop; ++s)
        {
            const float m = match (d.data() + dEnd - w, d.data() + s - w, w);
            if (m > best) { best = m; at = s; }
        }
        best = -1.0e9f; int start = at * step;
        for (int s = at * step - 6; s <= at * step + 6; ++s)
        {
            if (s < fade + 1) continue;
            const float m = match (x + end - 4096, x + s - 4096, 4096);
            if (m > best) { best = m; start = s; }
        }

        loopStart = start; loopEnd = end;
    }
};

// All the notes of one voice
struct Bank : juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<Bank>;
    std::vector<Sample> samples; // sorted by root

    const Sample* find (int note) const
    {
        const Sample* best = nullptr;
        for (auto& s : samples)
            if (best == nullptr || std::abs (s.root - note) < std::abs (best->root - note)) best = &s;
        return best;
    }

    // reads the note from the end of a name such as "14-Piano_F#4"; C3 is middle C, as in Live and on Yamahas
    static int noteFromName (const juce::String& name)
    {
        int i = name.length() - 1;
        if (i < 1 || ! juce::CharacterFunctions::isDigit (name[i])) return -1;
        int octave = name[i--] - '0';
        if (name[i] == '-' && i > 0 && juce::String ("ABCDEFGabcdefg#").containsChar (name[i - 1])) { octave = -octave; --i; }
        int shift = 0;
        if (name[i] == '#') { shift = 1; --i; }
        else if (name[i] == 'b' && i > 0 && juce::String ("ABCDEFG").containsChar (name[i - 1])) { shift = -1; --i; }
        if (i < 0) return -1;
        const int letter = juce::String ("C D EF G A B").indexOfChar (juce::CharacterFunctions::toUpperCase (name[i]));
        if (letter < 0 || name[i] == ' ') return -1;
        if (i > 0 && juce::CharacterFunctions::isLetter (name[i - 1])) return -1;
        const int note = (octave + 2) * 12 + letter + shift;
        return note >= 0 && note < 128 ? note : -1;
    }

    static Ptr load (const juce::Array<juce::File>& files, const std::function<bool()>& cancelled)
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        Ptr bank = new Bank();
        int next = 36; // files with no note in the name go on one key each, from C1 up
        for (auto& f : files)
        {
            if (cancelled()) return nullptr;
            std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (f));
            if (r == nullptr || r->lengthInSamples < 8 || r->sampleRate <= 0) continue;
            Sample s;
            s.rate = r->sampleRate;
            s.length = (int) juce::jmin ((juce::int64) (r->sampleRate * 60), r->lengthInSamples);
            const int channels = juce::jlimit (1, 2, (int) r->numChannels);
            s.audio.setSize (channels, s.length + 4);
            s.audio.clear();
            r->read (&s.audio, 0, s.length, 0, true, channels > 1);
            if (channels == 2 && std::memcmp (s.audio.getReadPointer (0), s.audio.getReadPointer (1), sizeof (float) * (size_t) s.length) == 0)
                s.audio.setSize (1, s.length + 4, true); // both sides are the same, so keep one
            s.root = noteFromName (f.getFileNameWithoutExtension());
            if (s.root < 0) s.root = juce::jmin (127, next++);
            s.findLoop();
            bank->samples.push_back (std::move (s));
        }
        std::sort (bank->samples.begin(), bank->samples.end(), [] (auto& a, auto& b) { return a.root < b.root; });
        return bank;
    }
};
