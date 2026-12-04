#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "SynthEngine.h"
#include <atomic>
#include <array>

class SharkVisciousProcessor : public juce::AudioProcessor
{
public:
    SharkVisciousProcessor();
    ~SharkVisciousProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Init Pattern"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    std::array<std::array<StepData, 16>, 2> patterns;
    std::atomic<int> activePart { 0 };
    std::atomic<int> selectedStep { 0 };
    std::atomic<int> currentPlayStep { -1 };
    std::atomic<int> patternLength { 16 };
    std::atomic<int> scaleMode { 0 };
    std::atomic<float> swingAmount { 0.0f };
    std::atomic<float> internalBpm { 125.0f };
    std::atomic<bool> seqPlaying { false };
    std::atomic<bool> audioInThru { false };
    std::atomic<int> lastDisplayValue { 125 };

    void clearCurrentPart();
    void clearCurrentMotion();
    void copyPart1ToPart2();
    void toggleStep(int part, int step);
    void setStepNote(int part, int step, int midiNote);
    void setStepSlide(int part, int step, bool slide);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    PartParameters readPartParameters(int partIndex) const;

    double currentSampleRate = 44100.0;
    double stepPhase = 0.0;
    int lastTriggeredStep = -1;
    bool activeNoteOnSent[2] { false, false };
    int lastSentNote[2] { -1, -1 };
    int midiNoteHeldCount[2] { 0, 0 };

    std::array<EA1PartVoice, 2> voices;
    EA1EffectUnit effectUnit;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SharkVisciousProcessor)
};
