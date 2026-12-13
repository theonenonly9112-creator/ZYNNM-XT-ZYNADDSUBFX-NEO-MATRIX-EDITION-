#include "ZynProcessor.h"
#include "ZynEditor.h"

ZynProcessor::ZynProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    events.reserve (4096);
    engine.start (44100);   // replaced in prepareToPlay if the host uses another rate
}

ZynProcessor::~ZynProcessor()
{
    engine.stop();
}

void ZynProcessor::prepareToPlay (double sampleRate, int)
{
    const unsigned rate = (unsigned) juce::roundToInt (sampleRate > 8000.0 ? sampleRate : 44100.0);

    if (engine.isRunning() && engine.getSampleRate() == rate)
        return;

    // The engine's sample rate is fixed when it starts, so a different rate
    // means: save the sound, restart the engine, load the sound back.
    const std::string state = engine.saveState();
    engine.stop();
    engine.start (rate);
    if (! state.empty())
        engine.loadState (state.c_str());
}

bool ZynProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void ZynProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0 || buffer.getNumChannels() < 2)
    {
        buffer.clear();
        return;
    }

    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    events.clear();
    for (const auto meta : midi)
    {
        const int size = meta.numBytes;
        const juce::uint8* raw = meta.data;

        if (size < 2 || size > 3 || raw[0] < 0x80 || raw[0] >= 0xF0)
            continue;
        if (events.size() == events.capacity())
            break;

        events.push_back ({ (uint32_t) juce::jlimit (0, numSamples - 1, meta.samplePosition),
                            raw[0], raw[1], size > 2 ? raw[2] : (juce::uint8) 0 });
    }

    float* left  = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);

    engine.render (left, right, (uint32_t) numSamples,
                   events.data(), (uint32_t) events.size());

    midi.clear();
}

void ZynProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const std::string state = engine.saveState();
    destData.append (state.data(), state.size());
}

void ZynProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return;

    const std::string state (static_cast<const char*> (data), (size_t) sizeInBytes);
    engine.loadState (state.c_str());
}

juce::AudioProcessorEditor* ZynProcessor::createEditor()
{
    return new ZynEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ZynProcessor();
}
