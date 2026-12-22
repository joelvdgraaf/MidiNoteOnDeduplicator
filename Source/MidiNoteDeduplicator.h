#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>

class MidiNoteDeduplicator
{
public:
    MidiNoteDeduplicator() noexcept;

    void reset() noexcept;

    void processMidi(const juce::MidiBuffer& input, juce::MidiBuffer& output) noexcept;

    bool isSustainOn() const noexcept;
    int getLastCC64Value() const noexcept;
    int getRegisteredNoteCount() const noexcept;

private:
    std::array<bool, 128> keyDown {};
    std::array<bool, 128> noteRegistered {};

    std::atomic<bool> sustainOn { false };
    std::atomic<int> lastCC64 { 0 };
    std::atomic<int> registeredCount { 0 };

    void updateRegisteredCount() noexcept;
};
