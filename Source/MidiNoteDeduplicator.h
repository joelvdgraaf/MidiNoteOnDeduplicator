#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>

class MidiNoteDeduplicator
{
public:
    MidiNoteDeduplicator() noexcept;

    void reset() noexcept;

    // channel: 0 = Omni (all channels 1-16), 1..16 = specific MIDI channel
    void setTargetChannel(int channel) noexcept;
    int getTargetChannel() const noexcept;

    void processMidi(const juce::MidiBuffer& input, juce::MidiBuffer& output) noexcept;

    bool isSustainOn() const noexcept;
    int getLastCC64Value() const noexcept;
    int getRegisteredNoteCount() const noexcept;

private:
    std::array<bool, 128> keyDown {};
    std::array<bool, 128> noteRegistered {};

    std::atomic<int> targetChannel { 1 };
    std::atomic<bool> sustainOn { false };
    std::atomic<int> lastCC64 { 0 };
    std::atomic<int> registeredCount { 0 };

    void updateRegisteredCount() noexcept;
};
