#include "PluginEditor.h"

MidiNoteOnDeduplicatorAudioProcessorEditor::MidiNoteOnDeduplicatorAudioProcessorEditor(MidiNoteOnDeduplicatorAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    titleLabel.setText("MIDI Note-On Deduplicator", juce::dontSendNotification);
    titleLabel.setFont(juce::Font(18.0f, juce::Font::bold));
    titleLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(titleLabel);

    channelTitleLabel.setText("MIDI Channel", juce::dontSendNotification);
    channelTitleLabel.setFont(juce::Font(13.0f, juce::Font::bold));
    channelTitleLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible(channelTitleLabel);

    // Populate ComboBox (Item IDs must be >= 1; index 0 -> ID 1 = "0 - Omni", index 1..16 -> ID 2..17 = "1".."16")
    channelComboBox.addItem("0 - Omni", 1);
    for (int ch = 1; ch <= 16; ++ch)
        channelComboBox.addItem(juce::String(ch), ch + 1);

    channelComboBox.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(channelComboBox);

    channelAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.getAPVTS(),
        MidiNoteOnDeduplicatorAudioProcessor::PARAM_MIDI_CHANNEL,
        channelComboBox);

    auto setupPair = [this](juce::Label& title, const juce::String& titleText, juce::Label& value, const juce::String& initVal)
    {
        title.setText(titleText, juce::dontSendNotification);
        title.setFont(juce::Font(13.0f, juce::Font::bold));
        title.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
        addAndMakeVisible(title);

        value.setText(initVal, juce::dontSendNotification);
        value.setFont(juce::Font(14.0f, juce::Font::plain));
        value.setJustificationType(juce::Justification::centredRight);
        addAndMakeVisible(value);
    };

    setupPair(formatTitleLabel, "Plugin format", formatValueLabel, audioProcessor.getWrapperTypeDescription(audioProcessor.wrapperType));
    setupPair(sustainTitleLabel, "Sustain", sustainValueLabel, "OFF");
    setupPair(cc64TitleLabel, "Last CC64", cc64ValueLabel, "0");
    setupPair(registeredTitleLabel, "Registered notes", registeredValueLabel, "0");

    resetButton.onClick = [this]()
    {
        audioProcessor.requestReset();
        timerCallback();
    };
    addAndMakeVisible(resetButton);

    setSize(320, 275);
    startTimerHz(30);
}

MidiNoteOnDeduplicatorAudioProcessorEditor::~MidiNoteOnDeduplicatorAudioProcessorEditor()
{
    stopTimer();
}

void MidiNoteOnDeduplicatorAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff1e1e24));
    g.setColour(juce::Colour(0xff3a3a46));
    g.drawRect(getLocalBounds(), 1);
}

void MidiNoteOnDeduplicatorAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(16);

    titleLabel.setBounds(area.removeFromTop(32));
    area.removeFromTop(8);

    {
        auto r = area.removeFromTop(26);
        channelTitleLabel.setBounds(r.removeFromLeft(150));
        channelComboBox.setBounds(r);
        area.removeFromTop(4);
    }

    auto row = [&](juce::Label& left, juce::Label& right)
    {
        auto r = area.removeFromTop(26);
        left.setBounds(r.removeFromLeft(150));
        right.setBounds(r);
        area.removeFromTop(4);
    };

    row(formatTitleLabel, formatValueLabel);
    row(sustainTitleLabel, sustainValueLabel);
    row(cc64TitleLabel, cc64ValueLabel);
    row(registeredTitleLabel, registeredValueLabel);

    area.removeFromTop(10);
    resetButton.setBounds(area.removeFromTop(32).reduced(40, 0));
}

void MidiNoteOnDeduplicatorAudioProcessorEditor::timerCallback()
{
    const auto& dedup = audioProcessor.getDeduplicator();
    const bool sustain = dedup.isSustainOn();

    sustainValueLabel.setText(sustain ? "ON" : "OFF", juce::dontSendNotification);
    sustainValueLabel.setColour(juce::Label::textColourId, sustain ? juce::Colours::limegreen : juce::Colours::white);

    cc64ValueLabel.setText(juce::String(dedup.getLastCC64Value()), juce::dontSendNotification);
    registeredValueLabel.setText(juce::String(dedup.getRegisteredNoteCount()), juce::dontSendNotification);
}
