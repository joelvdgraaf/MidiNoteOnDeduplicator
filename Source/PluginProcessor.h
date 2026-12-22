#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "MidiNoteDeduplicator.h"
#include <atomic>

class MidiNoteOnDeduplicatorAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr const char* PARAM_MIDI_CHANNEL = "midiChannel";
    static constexpr const char* PARAM_MODE = "mode";

    MidiNoteOnDeduplicatorAudioProcessor();
    ~MidiNoteOnDeduplicatorAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    void requestReset() noexcept;
    const MidiNoteDeduplicator& getDeduplicator() const noexcept { return deduplicator; }
    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float>* midiChannelParam = nullptr;
    std::atomic<float>* modeParam = nullptr;

    MidiNoteDeduplicator deduplicator;
    juce::MidiBuffer processedMidi;
    std::atomic<bool> resetPending { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiNoteOnDeduplicatorAudioProcessor)
};
