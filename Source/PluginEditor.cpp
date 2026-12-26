#include "PluginEditor.h"

MidiNoteOnDeduplicatorAudioProcessorEditor::MidiNoteOnDeduplicatorAudioProcessorEditor(MidiNoteOnDeduplicatorAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    titleLabel.setText("MIDI Note-On Deduplicator", juce::dontSendNotification);
    titleLabel.setFont(juce::Font(18.0f, juce::Font::bold));
    titleLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(titleLabel);

    modeTitleLabel.setText("Mode", juce::dontSendNotification);
    modeTitleLabel.setFont(juce::Font(13.0f, juce::Font::bold));
    modeTitleLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible(modeTitleLabel);

    modeComboBox.addItem("Notes", 1);
    modeComboBox.addItem("Chords", 2);
    modeComboBox.addItem("Bypass", 3);
    modeComboBox.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(modeComboBox);

    modeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.getAPVTS(),
        MidiNoteOnDeduplicatorAudioProcessor::PARAM_MODE,
        modeComboBox);

    channelTitleLabel.setText("MIDI Channel", juce::dontSendNotification);
    channelTitleLabel.setFont(juce::Font(13.0f, juce::Font::bold));
    channelTitleLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible(channelTitleLabel);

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

    setupPair(formatTitleLabel, "Plugin format", formatValueLabel,
              juce::AudioProcessor::getWrapperTypeDescription(audioProcessor.wrapperType));
    setupPair(sustainTitleLabel, "Sustain", sustainValueLabel, "OFF");
    setupPair(cc64TitleLabel, "Last CC64", cc64ValueLabel, "0");
    setupPair(registeredTitleLabel, "Registered notes", registeredValueLabel, "0");

    resetButton.onClick = [this]()
    {
        audioProcessor.requestReset();
        timerCallback();
    };
    addAndMakeVisible(resetButton);

    setSize(480, 320);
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

    auto comboRow = [&](juce::Label& left, juce::ComboBox& right)
    {
        auto r = area.removeFromTop(26);
        left.setBounds(r.removeFromLeft(150));
        right.setBounds(r);
        area.removeFromTop(4);
    };

    comboRow(modeTitleLabel, modeComboBox);
    comboRow(channelTitleLabel, channelComboBox);

    auto labelRow = [&](juce::Label& left, juce::Label& right)
    {
        auto r = area.removeFromTop(26);
        left.setBounds(r.removeFromLeft(150));
        right.setBounds(r);
        area.removeFromTop(4);
    };

    labelRow(formatTitleLabel, formatValueLabel);
    labelRow(sustainTitleLabel, sustainValueLabel);
    labelRow(cc64TitleLabel, cc64ValueLabel);
    labelRow(registeredTitleLabel, registeredValueLabel);

    area.removeFromTop(10);
    resetButton.setBounds(area.removeFromTop(32).reduced(40, 0));
}

void MidiNoteOnDeduplicatorAudioProcessorEditor::timerCallback()
{
    const auto& dedup = audioProcessor.getDeduplicator();

    if (dedup.getMode() == MidiNoteDeduplicator::Mode::Bypass)
    {
        sustainValueLabel.setText("BYPASS", juce::dontSendNotification);
        sustainValueLabel.setColour(juce::Label::textColourId, juce::Colours::orange);
        cc64ValueLabel.setText("-", juce::dontSendNotification);
        registeredValueLabel.setText("-", juce::dontSendNotification);
        return;
    }

    const bool sustain = dedup.isSustainOn();

    sustainValueLabel.setText(sustain ? "ON" : "OFF", juce::dontSendNotification);
    sustainValueLabel.setColour(juce::Label::textColourId, sustain ? juce::Colours::limegreen : juce::Colours::white);

    cc64ValueLabel.setText(juce::String(dedup.getLastCC64Value()), juce::dontSendNotification);
    registeredValueLabel.setText(juce::String(dedup.getRegisteredNoteCount()), juce::dontSendNotification);
}
