// Builds a small sample folder and checks browsing, tuning, looping, saving and the window.
#include "../Source/Processor.h"
#include <iostream>
using namespace juce;
extern AudioProcessor* JUCE_CALLTYPE createPluginFilter();

static int failures = 0;
static void check (bool ok, const String& what) { std::cout << (ok ? "ok    " : "FAIL  ") << what << std::endl; failures += ! ok; }

static void tone (const File& f, double hz, bool dies, double seconds)
{
    f.getParentDirectory().createDirectory();
    AudioBuffer<float> b (2, (int) (48000 * seconds));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / 48000.0, tail = jlimit (0.0, 1.0, (seconds - 0.2 - t) / 0.05);
        const float v = (float) ((std::sin (t * hz * MathConstants<double>::twoPi) + 0.3 * std::sin (t * hz * 2 * MathConstants<double>::twoPi)) * 0.6 * (dies ? std::exp (-t * 3) : tail));
        b.setSample (0, i, v); b.setSample (1, i, v);
    }
    f.deleteFile();
    std::unique_ptr<OutputStream> out = f.createOutputStream();
    auto w = WavAudioFormat().createWriterFor (out, AudioFormatWriterOptions{}.withSampleRate (48000).withNumChannels (2).withBitsPerSample (24));
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

static bool ready (Peser& p)
{
    for (int i = 0; i < 1000 && p.busy(); ++i) Thread::sleep (10);
    return p.getStatus() == Peser::Status::ready;
}

static AudioBuffer<float> play (Peser& p, int note, double seconds, double hold, double sr = 44100)
{
    AudioBuffer<float> out (2, (int) (seconds * sr));
    const int block = 256;
    for (int at = 0; at < out.getNumSamples(); at += block)
    {
        const int n = jmin (block, out.getNumSamples() - at);
        AudioBuffer<float> b (2, n);
        MidiBuffer m;
        if (at == 0) m.addEvent (MidiMessage::noteOn (1, note, 1.0f), 0);
        const int off = (int) (hold * sr);
        if (off >= at && off < at + n) m.addEvent (MidiMessage::noteOff (1, note), off - at);
        p.processBlock (b, m);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, at, b, c, 0, n);
    }
    return out;
}

static double pitch (const AudioBuffer<float>& b, double sr, double from)
{
    const float* x = b.getReadPointer (0) + (int) (from * sr);
    const int n = 8192;
    std::vector<double> ac ((size_t) (sr / 50));
    for (size_t lag = 0; lag < ac.size(); ++lag) for (int i = 0; i < n; ++i) ac[lag] += x[i] * x[i + (int) lag];
    size_t k = (size_t) (sr / 1500);
    double top = 0;
    for (size_t i = k; i < ac.size(); ++i) top = jmax (top, ac[i]);
    while (k + 1 < ac.size() && ! (ac[k] > 0.9 * top && ac[k] >= ac[k - 1] && ac[k] >= ac[k + 1])) ++k;
    const double a = ac[k - 1], m = ac[k], c = ac[k + 1];
    return sr / ((double) k + 0.5 * (a - c) / (a - 2 * m + c));
}
static double cents (double hz, int note) { return 1200 * std::log2 (hz / MidiMessage::getMidiNoteInHertz (note)); }

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    auto note = [] (const char* s) { return Bank::noteFromName (s); };
    check (note ("14-Piano_C3") == 60 && note ("x_A3") == 69 && note ("x_F#4") == 78 && note ("x_Ab4") == 80 && note ("x_Bb4") == 82 && note ("72 Mandolin and Oboe_C5") == 84, "note names");
    check (note ("E.Piano_C-1") == 12 && note ("Loop2") == -1 && note ("kick") == -1 && note ("Sub3") == -1, "names without notes");

    const bool real = argc > 1;
    const File root = real ? File (argv[1]) : File::getSpecialLocation (File::tempDirectory).getChildFile ("PeserTest");
    if (! real)
    {
        root.deleteRecursively();
        for (auto [name, midi] : { std::pair<const char*, int> { "C3", 60 }, { "D3", 62 }, { "A3", 69 } })
        {
            tone (root.getChildFile (String ("00-Trumpet/00-Trumpet_") + name + ".wav"), MidiMessage::getMidiNoteInHertz (midi), false, 4);
            tone (root.getChildFile (String ("14-Piano/14-Piano_") + name + ".wav"), MidiMessage::getMidiNoteInHertz (midi), true, 3);
            tone (root.getChildFile (String ("80-Bass_Sax/80-Bass_Sax_") + name + ".wav"), MidiMessage::getMidiNoteInHertz (midi), false, 4);
        }
        // extra bytes after the sound, as in the real pack
        FileOutputStream (root.getChildFile ("14-Piano/14-Piano_A3.wav")).writeRepeatedByte (0x9c, 5000);
    }

    const auto settingsFile = Peser::settings()->getFile();
    const String before = settingsFile.loadFileAsString();
    std::unique_ptr<Peser> p (dynamic_cast<Peser*> (createPluginFilter()));
    p->setPlayConfigDetails (0, 2, 44100, 256);
    p->prepareToPlay (44100, 256);
    check (play (*p, 60, 0.2, 0.1).getMagnitude (0, 8000) == 0, "silent with no folder");

    const auto t0 = Time::getMillisecondCounterHiRes();
    p->setLibrary (root);
    check (ready (*p), "folder opens");
    std::cout << "      first voice in " << Time::getMillisecondCounterHiRes() - t0 << " ms" << std::endl;
    const auto voices = p->getVoices();
    check (voices.size() >= 3 && voices[0].number == 0 && voices[0].name == "Trumpet", "voices listed: " + String (voices.size()));
    check (p->getVoice() == "00-Trumpet", "first voice picked");

    auto hold = play (*p, 69, 12, 11);
    check (std::abs (cents (pitch (hold, 44100, 0.5), 69)) < 8, "A3 in tune: " + String (cents (pitch (hold, 44100, 0.5), 69), 1) + " cents");
    check (std::abs (cents (pitch (hold, 44100, 9.0), 69)) < 8, "still in tune after 9 s");
    const float early = hold.getRMSLevel (0, 44100, 22050);
    float least = 9, most = 0;
    for (int i = 0; i < 100; ++i) { const float r = hold.getRMSLevel (0, 44100 + i * 4410, 2205); least = jmin (least, r); most = jmax (most, r); }
    check (least > early * 0.7f && most < early * 1.3f, "held note stays level: " + String (least / early, 2) + " to " + String (most / early, 2));
    float jump = 0, normal = 0;
    for (int i = 22050; i < 44100 * 10; ++i)
    {
        const float d = std::abs (hold.getSample (0, i) - 2 * hold.getSample (0, i - 1) + hold.getSample (0, i - 2));
        if (i < 88200) normal = jmax (normal, d); else jump = jmax (jump, d);
    }
    check (jump < normal * 1.4f, "no click at the loop: " + String (jump / normal, 2));
    check (hold.getMagnitude (0, (int) (44100 * 11.6), 8000) < 0.001f, "note stops after release");
    check (std::abs (cents (pitch (play (*p, 70, 2, 1.8), 44100, 0.5), 70)) < 8, "black key in tune");

    // the Simpler-style controls
    auto set = [&p] (const char* id, float v) { auto* q = p->state.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    auto loud = [] (const AudioBuffer<float>& b, double from, double len = 0.2) { return b.getRMSLevel (0, (int) (from * 44100), (int) (len * 44100)); };
    set ("loop", 0);
    check (loud (play (*p, 60, 9, 8.8), 8) < 0.001f, "No loop: stops at the end of the sample");
    set ("loop", 2); set ("loopstart", 30); set ("end", 60);
    { auto b = play (*p, 60, 9, 8.8); check (std::abs (cents (pitch (b, 44100, 7), 60)) < 25 && loud (b, 8) > early * 0.4f, "Manual loop holds: " + String (cents (pitch (b, 44100, 7), 60), 1) + " cents"); }
    p->resetSound();
    set ("mode", 1);
    { auto b = play (*p, 60, 9, 0.1); check (loud (b, 1) > early * 0.5f && loud (b, 8.5) < 0.001f, "One-Shot plays on after the key is let go"); }
    p->resetSound();
    set ("reverse", 1);
    { auto b = play (*p, 60, 9, 8.8); check (loud (b, 8) > early * 0.5f && std::abs (cents (pitch (b, 44100, 7), 60)) < 8, "Reverse holds in tune"); }
    p->resetSound();
    set ("tone", 200); set ("ftype", 1);
    check (loud (play (*p, 72, 1, 0.9), 0.5) < early * 0.15f, "low filter cuts");
    set ("ftype", 3); set ("tone", 100);
    check (loud (play (*p, 72, 1, 0.9), 0.5) > early * 0.7f, "high filter passes");
    p->resetSound();
    set ("sustain", 0); set ("decay", 100);
    { auto b = play (*p, 60, 1, 0.9); check (loud (b, 0, 0.02) > 0.02f && loud (b, 0.6) < 0.001f, "decay and sustain"); }
    p->resetSound();
    set ("penv", 12); set ("psustain", 100);
    check (std::abs (cents (pitch (play (*p, 60, 1, 0.9), 44100, 0.4), 72)) < 8, "pitch envelope raises an octave");
    p->resetSound();
    set ("transpose", -12);
    check (std::abs (cents (pitch (play (*p, 72, 1, 0.9), 44100, 0.4), 60)) < 8, "transpose");
    p->resetSound();
    set ("lfopitch", 100); set ("lfovolume", 50); set ("lfopan", 100); set ("lfofilter", 24); set ("spread", 100); set ("drive", 24); set ("res", 100); set ("tone", 900); set ("fenv", 40);
    for (int shape = 0; shape < 5; ++shape) for (int type = 0; type < 6; ++type)
    {
        set ("lfoshape", (float) shape); set ("ftype", (float) type); set ("lfosync", (float) type);
        const float m = play (*p, 50 + shape * 3, 0.5, 0.3).getMagnitude (0, 22050);
        if (! (std::isfinite (m) && m > 0.001f && m < 12)) check (false, "extreme settings, shape " + String (shape) + " filter " + String (type) + ": " + String (m));
    }
    p->resetSound();
    set ("glidemode", 2); set ("glide", 100);
    {
        AudioBuffer<float> all (2, 256 * 200);
        for (int i = 0; i < 200; ++i)
        {
            AudioBuffer<float> b (2, 256); MidiBuffer m;
            if (i == 0) m.addEvent (MidiMessage::noteOn (1, 60, 1.0f), 0);
            if (i == 20) m.addEvent (MidiMessage::noteOn (1, 67, 1.0f), 0);
            if (i == 100) m.addEvent (MidiMessage::noteOff (1, 67), 0);
            if (i == 199) m.addEvent (MidiMessage::noteOff (1, 60), 0);
            p->processBlock (b, m);
            for (int c = 0; c < 2; ++c) all.copyFrom (c, i * 256, b, c, 0, 256);
        }
        check (std::abs (cents (pitch (all, 44100, 0.32), 67)) < 12 && std::abs (cents (pitch (all, 44100, 0.95), 60)) < 12, "Glide slides up and back");
    }
    p->resetSound();
    play (*p, 60, 2, 0.01);

    p->selectVoice ("14-Piano", false);
    check (ready (*p), "piano loads");
    auto piano = play (*p, 69, 5, 4.9);
    check (piano.getRMSLevel (0, 0, 8000) > 0.02f && piano.getRMSLevel (0, 44100 * 4 + 22050, 8000) < 0.001f, "piano dies away and is not looped");

    p->selectVoice ("00-Trumpet", true);
    ready (*p);
    for (int i = 0; i < 400; ++i) { AudioBuffer<float> b (2, 256); MidiBuffer m; p->processBlock (b, m); }
    p->selectVoice ("14-Piano", true);
    ready (*p);
    AudioBuffer<float> heard (2, 256); MidiBuffer none; p->processBlock (heard, none); p->processBlock (heard, none);
    check (heard.getMagnitude (0, 256) > 0.001f, "picking a voice plays it");

    p->state.getParameter ("release")->setValueNotifyingHost (0.5f);
    MemoryBlock saved; p->getStateInformation (saved);
    std::unique_ptr<Peser> q (dynamic_cast<Peser*> (createPluginFilter()));
    q->setPlayConfigDetails (0, 2, 44100, 256);
    q->setNonRealtime (true);
    q->prepareToPlay (44100, 256);
    q->setStateInformation (saved.getData(), (int) saved.getSize());
    auto bounced = play (*q, 69, 1, 0.9); // straight away, as an export would
    check (bounced.getMagnitude (0, 400) > 0.01f, "export waits for the voice to load");
    check (q->getVoice() == "14-Piano" && std::abs (q->value (P::release) - p->value (P::release)) < 1, "project reopens with its voice");

    Random rnd (1);
    for (int i = 0; i < 300; ++i) // switch quickly while notes play
    {
        AudioBuffer<float> b (2, 256); MidiBuffer m;
        m.addEvent (MidiMessage::noteOn (1, 48 + rnd.nextInt (24), 0.7f), 0);
        if (i % 7 == 0) p->selectVoice (voices[(size_t) rnd.nextInt ((int) voices.size())].path, false);
        p->processBlock (b, m);
        if (i % 3 == 0) Thread::sleep (2);
        if (! std::isfinite (b.getMagnitude (0, 256))) { check (false, "sound stays finite"); break; }
    }
    check (ready (*p), "fast switching settles");
    { MidiBuffer m; m.addEvent (MidiMessage::allNotesOff (1), 0); AudioBuffer<float> b (2, 256); p->processBlock (b, m); }

    p->selectVoice (real && argc > 3 ? argv[3] : "80-Bass_Sax", false);
    ready (*p);
    std::unique_ptr<AudioProcessorEditor> e (p->createEditor());
    MidiBuffer chord; for (int n : { 48, 60, 63, 67 }) chord.addEvent (MidiMessage::noteOn (1, n, 0.8f), 0);
    AudioBuffer<float> b (2, 256); p->processBlock (b, chord);
    auto shot = e->createComponentSnapshot (e->getLocalBounds(), true, 2.0f);
    check (shot.isValid(), "window draws");
    auto save = [&] (const char* name) { if (argc > 2) { File f = File (argv[2]).getChildFile (name); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (shot, o); } };
    save ("voices.png");
    for (auto* c : e->getChildren()) if (auto* t = dynamic_cast<TextButton*> (c)) if (t->getButtonText() == "Sound") t->setToggleState (true, sendNotificationSync);
    for (int i = 0; i < 60; ++i) { MidiBuffer m; p->processBlock (b, m); }
    shot = e->createComponentSnapshot (e->getLocalBounds(), true, 2.0f);
    save ("sound.png");
    e = nullptr; q = nullptr; p = nullptr;

    if (before.isEmpty()) settingsFile.deleteFile(); else settingsFile.replaceWithText (before);
    if (! real) root.deleteRecursively();
    std::cout << (failures ? "FAILED" : "all passed") << std::endl;
    return failures;
}
