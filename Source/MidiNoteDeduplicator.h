#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <cstdint>

class MidiNoteDeduplicator
{
public:
    enum class Mode : int
    {
        Notes = 0,
        Chords = 1,
        Bypass = 2
    };

    MidiNoteDeduplicator() noexcept;

    // Clears runtime note/sustain state without altering targetChannel or mode
    void reset() noexcept;

    // channel: 0 = Omni (single shared pool across channels 1-16, preserves original channel on output), 1..16 = specific MIDI channel
    void setTargetChannel(int channel) noexcept;
    int getTargetChannel() const noexcept;

    // mode: Notes (default), Chords (strict freeze on sustain ON + legato chord re-emit on sustain OFF), or Bypass (pass all MIDI untouched)
    void setMode(Mode newMode) noexcept;
    Mode getMode() const noexcept;

    void processMidi(const juce::MidiBuffer& input, juce::MidiBuffer& output) noexcept;

    bool isSustainOn() const noexcept;
    int getLastCC64Value() const noexcept;
    int getRegisteredNoteCount() const noexcept;

private:
    std::array<bool, 128> keyDown {};
    std::array<uint8_t, 128> keyVelocity {};
    std::array<int, 128> keyChannel {};
    std::array<bool, 128> pendingChordNote {};
    std::array<bool, 128> noteRegistered {};

    std::atomic<int> targetChannel { 1 };
    std::atomic<int> mode { static_cast<int>(Mode::Notes) };
    std::atomic<bool> sustainOn { false };
    std::atomic<int> lastCC64 { 0 };
    std::atomic<int> registeredCount { 0 };

    void updateRegisteredCount() noexcept;
};
