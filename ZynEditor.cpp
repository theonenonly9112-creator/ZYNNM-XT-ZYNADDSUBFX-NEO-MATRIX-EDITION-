#include "ZynEditor.h"

namespace
{
    const juce::Colour kBlack (0xff000000);
    const juce::Colour kGreen (0xff2ee66b);
    const juce::Colour kBlue  (0xff2a7bff);
}

ZynEditor::ZynEditor (ZynProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      keyboard (p.getKeyboardState(), juce::MidiKeyboardComponent::horizontalKeyboard)
{
    keyboard.setAvailableRange (36, 96);
    keyboard.setKeyWidth (18.0f);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId,        juce::Colour (0xffe8f0ff));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId,        kBlack);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId,   kGreen);
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, kBlue.withAlpha (0.5f));
    keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId,           kBlack);
    keyboard.setColour (juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, kBlack);
    addAndMakeVisible (keyboard);

    setSize (680, 220);
}

void ZynEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBlack);

    g.setColour (kBlue);
    g.drawRect (getLocalBounds(), 2);

    g.setColour (kGreen);
    g.setFont (juce::Font (28.0f, juce::Font::bold));
    g.drawText ("ZYNNM XT", 20, 14, getWidth() - 40, 34, juce::Justification::left);

    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (15.0f));

    const auto& engine = processor.getEngine();
    const juce::String status = engine.isRunning()
        ? "Engine running at " + juce::String (engine.getSampleRate()) + " Hz"
        : "Engine NOT running";

    g.drawText ("Piece 1: engine host", 20, 52, getWidth() - 40, 20, juce::Justification::left);
    g.drawText (status, 20, 74, getWidth() - 40, 20, juce::Justification::left);
    g.drawText ("Click the keyboard (or use a MIDI keyboard) to play part 1.",
                20, 96, getWidth() - 40, 20, juce::Justification::left);
}

void ZynEditor::resized()
{
    keyboard.setBounds (16, getHeight() - 96, getWidth() - 32, 80);
}
