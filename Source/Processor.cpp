#include "Processor.h"
using namespace juce;

namespace
{
enum Text { ms, percent, hz, db, semis, cents, rate, whole, side, count };

String show (int kind, float v)
{
    const auto sign = [] (float x, int places) { const String t = places ? String (x, places) : String (roundToInt (x)); return x > 0 ? "+" + t : t; };
    switch (kind)
    {
        case ms:      return v < 1000 ? String (roundToInt (v)) + " ms" : String (v / 1000, 1) + " s";
        case percent: return String (roundToInt (v)) + " %";
        case hz:      return v >= 19900 ? String ("Open") : v < 1000 ? String (roundToInt (v)) + " Hz" : String (v / 1000, 1) + " kHz";
        case db:      return String (v, 1) + " dB";
        case semis:   return sign (v, 1) + " st";
        case cents:   return sign (v, 0) + " ct";
        case rate:    return String (v, v < 10 ? 2 : 1) + " Hz";
        case whole:   return sign (v, 0) + " st";
        case side:    return std::abs (v) < 0.5f ? String ("Centre") : String (roundToInt (std::abs (v))) + (v < 0 ? " L" : " R");
        default:      return String (roundToInt (v));
    }
}

AudioProcessorValueTreeState::ParameterLayout layout()
{
    AudioProcessorValueTreeState::ParameterLayout p;
    auto add = [&p] (const char* id, const char* name, float lo, float hi, float skew, float def, Text kind)
    {
        const float step = kind == whole || kind == count || kind == cents ? 1.0f : 0.0f;
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, step, skew), def,
                   AudioParameterFloatAttributes().withStringFromValueFunction ([kind] (float v, int) { return show (kind, v); })));
    };
   #define X(id, name, lo, hi, skew, def, text) add (#id, name, lo, hi, skew, def, text);
    PESER_PARAMS (X)
   #undef X
   #define X(id, name, def, options) p.add (std::make_unique<AudioParameterChoice> (ParameterID { #id, 1 }, name, StringArray::fromTokens (options, "|", ""), def));
    PESER_CHOICES (X)
   #undef X
    return p;
}

bool isAudio (const File& f) { return f.hasFileExtension ("wav;aif;aiff;flac"); }
}

Peser::Peser()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      Thread ("PESER loader"), state (*this, nullptr, "Peser", layout())
{
    for (int i = 0; i < P::count_; ++i) raw[(size_t) i] = state.getRawParameterValue (id (i));
}

const char* Peser::id (int i)
{
    static const char* ids[] = {
       #define X(id, name, lo, hi, skew, def, text) #id,
        PESER_PARAMS (X)
       #undef X
       #define X(id, name, def, options) #id,
        PESER_CHOICES (X)
       #undef X
    };
    return ids[i];
}

void Peser::resetSound()
{
    for (int i = 0; i < P::count_; ++i)
    {
        auto* p = state.getParameter (id (i));
        if (i == P::volume || p->getValue() == p->getDefaultValue()) continue;
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getDefaultValue());
        p->endChangeGesture();
    }
}

Peser::~Peser() { ++serial; stopThread (10000); }

//============================================================================== browsing
std::unique_ptr<PropertiesFile> Peser::settings()
{
    PropertiesFile::Options o;
    o.applicationName = "PESER";
    o.folderName = "Jemsii";
    o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    return std::make_unique<PropertiesFile> (o);
}

StringArray Peser::getFavourites() const { return StringArray::fromLines (settings()->getValue ("favourites")); }

void Peser::toggleFavourite (const String& path)
{
    auto s = settings();
    auto list = StringArray::fromLines (s->getValue ("favourites"));
    list.removeEmptyStrings();
    if (list.contains (path)) list.removeString (path); else list.add (path);
    s->setValue ("favourites", list.joinIntoString ("\n"));
    s->saveIfNeeded();
}

void Peser::openLastLibrary()
{
    { const ScopedLock l (lock); if (library != File()) return; }
    const String saved = settings()->getValue ("library");
    File f = saved.isNotEmpty() ? File (saved) : File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Sample Packs/Yamaha PSR");
    if (f.isDirectory()) setLibrary (f);
}

void Peser::setLibrary (const File& f, const String& v)
{
    { const ScopedLock l (lock); library = f; voice = v; }
    request (true, false);
}

void Peser::selectVoice (const String& path, bool play)
{
    { const ScopedLock l (lock); if (path == voice && status == Status::ready) { audition = play; return; } voice = path; }
    request (false, play);
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void Peser::request (bool scanFirst, bool play)
{
    {
        const ScopedLock l (lock);
        wantScan = wantScan || scanFirst;
        wantLoad = true;
        wantPlay = play;
        working = true;
        status = Status::loading;
        ++serial;
    }
    if (! isThreadRunning()) startThread();
    notify();
    sendChangeMessage();
}

std::vector<VoiceEntry> Peser::scan (const File& root)
{
    std::map<String, Array<File>> folders;
    int count = 0;
    for (const auto& e : RangedDirectoryIterator (root, true, "*", File::findFiles | File::ignoreHiddenFiles))
    {
        if (threadShouldExit() || ++count > 100000) break;
        if (isAudio (e.getFile())) folders[e.getFile().getParentDirectory().getRelativePathFrom (root)].add (e.getFile());
    }
    std::vector<VoiceEntry> list;
    for (auto& [path, files] : folders)
    {
        VoiceEntry v;
        v.path = path;
        v.files = files;
        v.files.sort();
        const String folder = path == "." ? root.getFileName() : path.replaceCharacter ('\\', '/').fromLastOccurrenceOf ("/", false, false);
        const String digits = folder.initialSectionContainingOnly ("0123456789");
        const String rest = folder.substring (digits.length()).trimCharactersAtStart (" -_.");
        v.number = digits.isNotEmpty() && digits.length() < 4 && rest.isNotEmpty() ? digits.getIntValue() : -1;
        v.name = (v.number >= 0 ? rest : folder).replace ("_", " + ");
        list.push_back (std::move (v));
    }
    std::sort (list.begin(), list.end(), [] (auto& a, auto& b) { return a.path.compareNatural (b.path) < 0; });
    int next = 0;
    for (auto& v : list) { if (v.number < 0) v.number = next; next = v.number + 1; }
    return list;
}

void Peser::run()
{
    while (! threadShouldExit())
    {
        for (int i = alive.size(); --i >= 0;) // free banks nothing is playing any more
            if (alive.getObjectPointerUnchecked (i)->getReferenceCount() == 1) alive.remove (i);

        bool doScan, doLoad, play; File root; String path; int ticket;
        {
            const ScopedLock l (lock);
            doScan = wantScan; doLoad = wantLoad; play = wantPlay; root = library; path = voice; ticket = serial;
            wantScan = wantLoad = false;
            if (! doLoad) working = false;
        }
        if (! doLoad) { wait (alive.size() > 1 ? 1000 : -1); continue; }

        if (doScan)
        {
            // a project from another computer: look for the same voice in this computer's folder
            if (! root.isDirectory())
            {
                const File mine (settings()->getValue ("library", root.getFullPathName()));
                if (mine.isDirectory()) root = mine;
            }
            const bool found = root.isDirectory();
            auto list = found ? scan (root) : std::vector<VoiceEntry>();
            if (threadShouldExit()) return;
            const bool any = ! list.empty();
            {
                const ScopedLock l (lock);
                if (wantScan) continue;
                voices = std::move (list);
                if (found) library = root;
                if (any && path.isEmpty()) { path = voices.front().path; if (voice.isEmpty()) voice = path; }
            }
            if (any)
            {
                auto s = settings();
                s->setValue ("library", root.getFullPathName());
                s->saveIfNeeded();
            }
            else
            {
                publish (nullptr);
                status = found ? Status::empty : Status::missing;
                sendChangeMessage();
                continue;
            }
        }

        Array<File> files;
        for (auto& v : getVoices()) if (v.path == path) files = v.files;
        auto bank = Bank::load (files, [this, ticket] { return threadShouldExit() || serial != ticket; });
        if (bank == nullptr || serial != ticket) continue; // something newer was picked
        const bool ok = ! bank->samples.empty();
        publish (ok ? bank : nullptr);
        status = ok ? Status::ready : Status::missing;
        if (ok && play) audition = true;
        sendChangeMessage();
    }
}

void Peser::publish (Bank::Ptr b)
{
    if (b != nullptr) alive.add (b);
    Bank::Ptr old, shown;
    const SpinLock::ScopedLockType l (handover);
    shown = latest;
    old = incoming; // released after the lock, and still held by "alive"
    incoming = latest = b;
    hasIncoming = true;
}

//============================================================================== sound
bool Peser::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == AudioChannelSet::stereo() || l.getMainOutputChannelSet() == AudioChannelSet::mono();
}

void Peser::prepareToPlay (double sr, int)
{
    engine.prepare (sr);
    gain.reset (sr, 0.02);
    gain.setCurrentAndTargetValue (Decibels::decibelsToGain (value (P::volume)));
    auditionLeft = 0;
}

void Peser::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    buffer.clear();
    const int n = buffer.getNumSamples();
    if (isNonRealtime()) for (int i = 0; working && i < 2000; ++i) Thread::sleep (5); // an export waits for the voice

    if (const SpinLock::ScopedTryLockType l (handover); l.isLocked() && hasIncoming)
    {
        engine.bank = incoming;
        incoming = nullptr;
        hasIncoming = false;
    }

    keys.processNextMidiBuffer (midi, 0, n, true);
    for (const auto m : midi) if (m.getMessage().isNoteOn()) sinceMidi = 0;
    sinceMidi += n;

    // a short note when a voice is picked, unless music is already playing
    if (auditionLeft > 0 && (auditionLeft -= n) <= 0) midi.addEvent (MidiMessage::noteOff (16, 60), 0);
    if (audition.exchange (false) && sinceMidi > (int64) (getSampleRate() * 2))
    {
        if (auditionLeft > 0) midi.addEvent (MidiMessage::noteOff (16, 60), 0);
        midi.addEvent (MidiMessage::noteOn (16, 60, 0.8f), 0);
        auditionLeft = (int) (getSampleRate() * 0.6);
    }

    for (int i = 0; i < P::count_; ++i) engine.v[(size_t) i] = value (i);
    if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
            if (const auto bpm = pos->getBpm()) engine.beatHz = (float) jlimit (10.0, 999.0, *bpm) / 60.0f;

    int at = 0;
    const int channels = jmin (2, buffer.getNumChannels());
    auto* const* out = buffer.getArrayOfWritePointers();
    for (const auto m : midi)
    {
        const int t = jlimit (at, n, m.samplePosition);
        if (t > at) engine.render (out, channels, at, t - at);
        at = t;
        engine.handle (m.getMessage());
    }
    if (n > at) engine.render (out, channels, at, n - at);
    midi.clear();
    gain.setTargetValue (Decibels::decibelsToGain (value (P::volume)));
    gain.applyGain (buffer, n);
}

//============================================================================== saving
void Peser::getStateInformation (MemoryBlock& d)
{
    auto t = state.copyState();
    { const ScopedLock l (lock); t.setProperty ("library", library.getFullPathName(), nullptr); t.setProperty ("voice", voice, nullptr); }
    if (auto xml = t.createXml()) copyXmlToBinary (*xml, d);
}

void Peser::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (state.state.getType())) return;
    auto t = ValueTree::fromXml (*xml);
    const String path = t["library"].toString(), v = t["voice"].toString();
    state.replaceState (t);
    if (! File::isAbsolutePath (path))
    {
        // saved on the other kind of computer; the loader falls back to this one's folder
        if (path.isNotEmpty()) setLibrary (File (settings()->getValue ("library")), v);
        return;
    }
    if (File (path) == getLibrary() && ! getVoices().empty()) { if (v != getVoice()) selectVoice (v, false); }
    else setLibrary (File (path), v);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Peser(); }
