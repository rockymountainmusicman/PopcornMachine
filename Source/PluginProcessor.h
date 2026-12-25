#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/Popper.h"
#include "dsp/Roll.h"

// The Popcorn Machine: a granular keyboard synthesizer without samples. The engine is dsp/Popper.h and the instruments are worked out in
// dsp/Keyboards.h. A background thread works out a newly chosen keyboard and hands it to the audio thread, which never waits.
class PopcornProcessor final : public juce::AudioProcessor, private juce::Thread
{
public:
    PopcornProcessor();
    ~PopcornProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override { panic = true; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "The Popcorn Machine"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    int getNumPresets() const;
    juce::String getPresetName (int index) const;
    void applyPreset (int index);
    void chooseKeyboard (int slot, int which);                      // from the panel: the first keyboard brings its usual sway and drive along
    bool isReady() const { return ready[0].load() == wanted (0) && ready[1].load() == wanted (1); }

    void playRoll (bool start) { rollWanted = start; }              // the player piano
    bool isRollPlaying() const { return rollWanted.load(); }

    juce::MidiKeyboardState keys;
    bool nextPop (popcorn::Pop&);                                   // for the picture, on the message thread

private:
    void run() override;
    int wanted (int slot) const { return (int) choice[(size_t) slot]->load(); }
    popcorn::Settings read();
    void event (const juce::MidiMessage&);
    void turnRoll (juce::MidiBuffer&, int samples);

    std::array<std::atomic<float>*, 2> choice {};
    std::vector<std::atomic<float>*> knobs;
    popcorn::Popper popper;
    const std::vector<popcorn::RollEvent> roll { popcorn::moonlight() }; std::atomic<bool> rollWanted { false }; bool rolling = false; double rollBeat = 0; size_t rollNext = 0; juce::MidiBuffer both;
    double fs = 48000; std::atomic<bool> panic { false };
    std::array<std::atomic<int>, 2> ready { { { -1 }, { -1 } } };   // which keyboard is with the audio thread

    // racks on their way in, and old ones on their way out to be freed. The audio thread only ever tries the lock.
    juce::SpinLock handLock; std::array<std::shared_ptr<const popcorn::Rack>, 2> handed, spent; std::array<bool, 2> handedNew { false, false };

    juce::AbstractFifo popFifo { 256 }; std::array<popcorn::Pop, 256> pops {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PopcornProcessor)
};
