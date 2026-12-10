#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <array>
#include "vn_engine.h"

//==============================================================================
// Lock-free single-producer / single-consumer queue for small POD events.
template <typename T, int N>
struct SpscQueue
{
    bool push (const T& v)
    {
        const int w = write.load (std::memory_order_relaxed), n = (w + 1) % N;
        if (n == read.load (std::memory_order_acquire)) return false;
        buf[(size_t) w] = v; write.store (n, std::memory_order_release); return true;
    }
    bool pop (T& v)
    {
        const int r = read.load (std::memory_order_relaxed);
        if (r == write.load (std::memory_order_acquire)) return false;
        v = buf[(size_t) r]; read.store ((r + 1) % N, std::memory_order_release); return true;
    }
    std::array<T, N> buf {};
    std::atomic<int> write { 0 }, read { 0 };
};

struct UiEvent { int type; int a; float b; };       // UI thread -> audio thread
enum { UI_NOTE_ON, UI_NOTE_OFF, UI_BEND, UI_WHEEL, UI_SUSTAIN, UI_PANIC };

//==============================================================================
class VirtualNeonProcessor : public juce::AudioProcessor
{
public:
    VirtualNeonProcessor();
    ~VirtualNeonProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Virtual Neon"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return presetName; }
    void changeProgramName (int, const juce::String& n) override { presetName = n; }

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==========================================================================
    // shared with the editor
    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter* params[vn::NUM_PARAMS] {};

    SpscQueue<UiEvent, 1024> uiEvents;           // editor -> audio
    SpscQueue<int, 512> noteVis;                 // audio -> editor (+note on, -note off, 1000+n = none)

    static constexpr int scopeSize = 4096;
    float scope[scopeSize] {};
    std::atomic<int> scopeWrite { 0 };
    std::atomic<int> arpLed { -1 }, activeVoices { 0 };
    std::atomic<bool> midiActivity { false };
    std::atomic<int> pendingProgram { -1 };

    // MIDI learn
    std::atomic<int> learnTarget { -1 };
    std::atomic<int> learnedCC { -1 }, learnedParam { -1 };
    std::atomic<int> ccMap[128];                 // cc -> param index or -1

    juce::String presetName { "Init Neon" };
    std::atomic<bool> stateReloaded { false };

    void setParamFromUi (int index, float value);

private:
    std::unique_ptr<vn::Engine> engine;
    float lastPushed[vn::NUM_PARAMS] {};
    void pushParams (bool force);
    void handleMidi (const juce::MidiMessage&);
    void handleUiEvents();
    void setParamFromAudio (int index, float value);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VirtualNeonProcessor)
};
