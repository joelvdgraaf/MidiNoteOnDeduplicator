#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include <memory>

class MidiNoteOnDeduplicatorAudioProcessorEditor : public juce::AudioProcessorEditor,
                                                   private juce::Timer
{
public:
    explicit MidiNoteOnDeduplicatorAudioProcessorEditor(MidiNoteOnDeduplicatorAudioProcessor&);
    ~MidiNoteOnDeduplicatorAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    MidiNoteOnDeduplicatorAudioProcessor& audioProcessor;

    juce::Label titleLabel;

    juce::Label modeTitleLabel;
    juce::ComboBox modeComboBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAttachment;

    juce::Label channelTitleLabel;
    juce::ComboBox channelComboBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> channelAttachment;

    juce::Label formatTitleLabel;
    juce::Label formatValueLabel;
    juce::Label sustainTitleLabel;
    juce::Label sustainValueLabel;
    juce::Label cc64TitleLabel;
    juce::Label cc64ValueLabel;
    juce::Label registeredTitleLabel;
    juce::Label registeredValueLabel;
    juce::TextButton resetButton { "Reset" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiNoteOnDeduplicatorAudioProcessorEditor)
};
