#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

juce::AudioProcessorValueTreeState::ParameterLayout MidiNoteOnDeduplicatorAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    juce::StringArray channelChoices;
    channelChoices.add("0 - Omni");
    for (int ch = 1; ch <= 16; ++ch)
        channelChoices.add(juce::String(ch));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { PARAM_MIDI_CHANNEL, 1 },
        "MIDI Channel",
        channelChoices,
        1 // Default: Channel 1
    ));

    juce::StringArray modeChoices;
    modeChoices.add("Notes");
    modeChoices.add("Chords");
    modeChoices.add("Bypass");

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { PARAM_MODE, 1 },
        "Mode",
        modeChoices,
        0 // Default: Notes
    ));

    return { params.begin(), params.end() };
}

MidiNoteOnDeduplicatorAudioProcessor::MidiNoteOnDeduplicatorAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
    midiChannelParam = apvts.getRawParameterValue(PARAM_MIDI_CHANNEL);
    modeParam = apvts.getRawParameterValue(PARAM_MODE);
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

    buffer.clear();

    if (midiChannelParam != nullptr)
    {
        const int selectedChannel = static_cast<int>(std::lround(midiChannelParam->load(std::memory_order_relaxed)));
        deduplicator.setTargetChannel(selectedChannel);
    }

    if (modeParam != nullptr)
    {
        const int selectedMode = static_cast<int>(std::lround(modeParam->load(std::memory_order_relaxed)));
        MidiNoteDeduplicator::Mode modeToApply = MidiNoteDeduplicator::Mode::Notes;
        if (selectedMode == 1)
            modeToApply = MidiNoteDeduplicator::Mode::Chords;
        else if (selectedMode == 2)
            modeToApply = MidiNoteDeduplicator::Mode::Bypass;

        deduplicator.setMode(modeToApply);
    }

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

void MidiNoteOnDeduplicatorAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void MidiNoteOnDeduplicatorAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MidiNoteOnDeduplicatorAudioProcessor();
}
