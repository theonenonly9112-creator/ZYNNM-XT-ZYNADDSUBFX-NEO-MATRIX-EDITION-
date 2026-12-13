// ZYNNM XT - Piece 1: JUCE plugin shell around EngineHost
#pragma once

#include <JuceHeader.h>
#include "EngineHost.h"
#include <vector>

class ZynProcessor : public juce::AudioProcessor
{
public:
    ZynProcessor();
    ~ZynProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ZYNNM XT"; }
    bool   acceptsMidi() const override  { return true; }
    bool   producesMidi() const override { return false; }
    bool   isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    EngineHost& getEngine() { return engine; }
    juce::MidiKeyboardState& getKeyboardState() { return keyboardState; }

private:
    EngineHost engine;
    juce::MidiKeyboardState keyboardState;   // on-screen keyboard -> engine
    std::vector<MidiEvent> events;           // reused every block, no allocation

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ZynProcessor)
};
