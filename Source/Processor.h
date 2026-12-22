#pragma once
#include "Engine.h"

struct VoiceEntry
{
    juce::String path, name; // path is relative to the library folder
    int number = 0;
    juce::Array<juce::File> files;
};

class Peser : public juce::AudioProcessor, public juce::ChangeBroadcaster, private juce::Thread
{
public:
    enum class Status { noFolder, loading, ready, missing, empty };

    Peser();
    ~Peser() override;

    // browsing (message thread)
    void openLastLibrary();
    void setLibrary (const juce::File&, const juce::String& voice = {});
    void selectVoice (const juce::String& path, bool play);
    std::vector<VoiceEntry> getVoices() const { const juce::ScopedLock l (lock); return voices; }
    juce::String getVoice() const { const juce::ScopedLock l (lock); return voice; }
    juce::File getLibrary() const { const juce::ScopedLock l (lock); return library; }
    Status getStatus() const { return status; }
    juce::StringArray getFavourites() const;
    void toggleFavourite (const juce::String& path);
    static std::unique_ptr<juce::PropertiesFile> settings();
    bool busy() const { return working; }

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "PESER"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState state;
    juce::MidiKeyboardState keys;
    Engine engine;
    Bank::Ptr getBank() const { const juce::SpinLock::ScopedLockType l (handover); return latest; }
    static const char* id (int);
    float value (int i) const { return raw[(size_t) i]->load(); }
    void resetSound();

private:
    void run() override;
    void request (bool scan, bool play);
    std::vector<VoiceEntry> scan (const juce::File&);
    void publish (Bank::Ptr);

    mutable juce::CriticalSection lock;
    std::vector<VoiceEntry> voices;
    juce::File library;
    juce::String voice;
    bool wantScan = false, wantLoad = false, wantPlay = false;
    std::atomic<int> serial { 0 };
    std::atomic<bool> working { false }, audition { false };
    std::atomic<Status> status { Status::noFolder };

    juce::SpinLock handover;
    Bank::Ptr incoming, latest;
    bool hasIncoming = false;
    juce::ReferenceCountedArray<Bank> alive; // loader thread only; banks are freed there, never while making sound

    std::array<std::atomic<float>*, P::count_> raw {};
    juce::SmoothedValue<float> gain;
    int auditionLeft = 0;
    juce::int64 sinceMidi = 1 << 30;
};
