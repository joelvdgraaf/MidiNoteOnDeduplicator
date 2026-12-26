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

    struct KeyState
    {
        bool isDown = false;
        uint8_t velocity = 0;
        int channel = 1;

        void press(uint8_t vel, int ch) noexcept
        {
            isDown = true;
            velocity = vel;
            channel = ch;
        }

        void release() noexcept
        {
            isDown = false;
        }

        void reset() noexcept
        {
            *this = KeyState {};
        }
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
    // Fixed 128-slot arrays indexed by MIDI note number (0..127) for zero-allocation realtime safety
    std::array<KeyState, 128> keys {};          // Physical keyboard state (pressed, velocity, channel)
    std::array<bool, 128> registeredNotes {};   // Filter state: already emitted during current sustain period
    std::array<bool, 128> pendingChordNotes {}; // Filter state: queue for Chords legato pedaling

    std::atomic<int> targetChannel { 1 };
    std::atomic<int> mode { static_cast<int>(Mode::Notes) };
    std::atomic<bool> sustainOn { false };
    std::atomic<int> lastCC64 { 0 };
    std::atomic<int> registeredCount { 0 };

    void updateRegisteredCount() noexcept;
};
