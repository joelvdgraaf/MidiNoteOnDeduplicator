#include "PluginProcessor.h"
#include "PluginEditor.h"

MidiNoteOnDeduplicatorAudioProcessor::MidiNoteOnDeduplicatorAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
    processedMidi.ensureSize(2048);
}

const juce::String MidiNoteOnDeduplicatorAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool MidiNoteOnDeduplicatorAudioProcessor::acceptsMidi() const
{
    return true;
}

bool MidiNoteOnDeduplicatorAudioProcessor::producesMidi() const
{
    return true;
}

bool MidiNoteOnDeduplicatorAudioProcessor::isMidiEffect() const
{
    return true;
}

double MidiNoteOnDeduplicatorAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int MidiNoteOnDeduplicatorAudioProcessor::getNumPrograms()
{
    return 1;
}

int MidiNoteOnDeduplicatorAudioProcessor::getCurrentProgram()
{
    return 0;
}

void MidiNoteOnDeduplicatorAudioProcessor::setCurrentProgram(int)
{
}

const juce::String MidiNoteOnDeduplicatorAudioProcessor::getProgramName(int)
{
    return {};
}

void MidiNoteOnDeduplicatorAudioProcessor::changeProgramName(int, const juce::String&)
{
}

void MidiNoteOnDeduplicatorAudioProcessor::prepareToPlay(double, int)
{
    deduplicator.reset();
    resetPending.store(false, std::memory_order_relaxed);
}

void MidiNoteOnDeduplicatorAudioProcessor::releaseResources()
{
}

bool MidiNoteOnDeduplicatorAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainInputChannelSet() != layouts.getMainOutputChannelSet())
        return false;

    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::disabled()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void MidiNoteOnDeduplicatorAudioProcessor::requestReset() noexcept
{
    resetPending.store(true, std::memory_order_release);
}

void MidiNoteOnDeduplicatorAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    // Clear audio buffers (pure MIDI pass-through/filter, no audio processing)
    buffer.clear();

    if (resetPending.exchange(false, std::memory_order_acquire))
        deduplicator.reset();

    deduplicator.processMidi(midiMessages, processedMidi);
    midiMessages.swapWith(processedMidi);
}

bool MidiNoteOnDeduplicatorAudioProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* MidiNoteOnDeduplicatorAudioProcessor::createEditor()
{
    return new MidiNoteOnDeduplicatorAudioProcessorEditor(*this);
}

void MidiNoteOnDeduplicatorAudioProcessor::getStateInformation(juce::MemoryBlock&)
{
}

void MidiNoteOnDeduplicatorAudioProcessor::setStateInformation(const void*, int)
{
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MidiNoteOnDeduplicatorAudioProcessor();
}
