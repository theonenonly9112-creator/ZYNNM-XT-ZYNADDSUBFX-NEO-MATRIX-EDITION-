// ZYNNM XT - Piece 1: temporary editor (static, no timers, no animation).
// Only exists so the engine can be heard in the standalone app.
// It gets replaced by the real UI pieces (knobs, tabs, panel...).
#pragma once

#include <JuceHeader.h>
#include "ZynProcessor.h"

class ZynEditor : public juce::AudioProcessorEditor
{
public:
    explicit ZynEditor (ZynProcessor&);
    ~ZynEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    ZynProcessor& processor;
    juce::MidiKeyboardComponent keyboard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ZynEditor)
};
