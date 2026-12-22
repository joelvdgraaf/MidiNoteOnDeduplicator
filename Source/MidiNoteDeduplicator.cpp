#include "MidiNoteDeduplicator.h"

MidiNoteDeduplicator::MidiNoteDeduplicator() noexcept
{
    reset();
}

void MidiNoteDeduplicator::reset() noexcept
{
    keyDown.fill(false);
    noteRegistered.fill(false);
    sustainOn.store(false, std::memory_order_relaxed);
    lastCC64.store(0, std::memory_order_relaxed);
    registeredCount.store(0, std::memory_order_relaxed);
}

void MidiNoteDeduplicator::setTargetChannel(int channel) noexcept
{
    const int clamped = (channel < 0) ? 0 : (channel > 16 ? 16 : channel);
    const int prev = targetChannel.exchange(clamped, std::memory_order_relaxed);
    if (prev != clamped)
    {
        // Reset active sustain/note tracking when switching channel mode to prevent stuck state
        reset();
    }
}

int MidiNoteDeduplicator::getTargetChannel() const noexcept
{
    return targetChannel.load(std::memory_order_relaxed);
}

bool MidiNoteDeduplicator::isSustainOn() const noexcept
{
    return sustainOn.load(std::memory_order_relaxed);
}

int MidiNoteDeduplicator::getLastCC64Value() const noexcept
{
    return lastCC64.load(std::memory_order_relaxed);
}

int MidiNoteDeduplicator::getRegisteredNoteCount() const noexcept
{
    return registeredCount.load(std::memory_order_relaxed);
}

void MidiNoteDeduplicator::updateRegisteredCount() noexcept
{
    int count = 0;
    for (bool reg : noteRegistered)
    {
        if (reg)
            ++count;
    }
    registeredCount.store(count, std::memory_order_relaxed);
}

void MidiNoteDeduplicator::processMidi(const juce::MidiBuffer& input, juce::MidiBuffer& output) noexcept
{
    output.clear();

    const int activeChannel = targetChannel.load(std::memory_order_relaxed);

    for (const auto metadata : input)
    {
        const auto msg = metadata.getMessage();
        const int samplePos = metadata.samplePosition;
        const int msgChannel = msg.getChannel(); // 1..16 (or 0 for system messages)

        // System messages (channel == 0) always pass through untouched
        if (msgChannel == 0)
        {
            output.addEvent(msg, samplePos);
            continue;
        }

        // Check channel filter: 0 = Omni (matches 1..16), 1..16 = exact channel match
        const bool channelMatches = (activeChannel == 0) || (msgChannel == activeChannel);
        if (!channelMatches)
        {
            output.addEvent(msg, samplePos);
            continue;
        }

        // Control Change events (CC0 - CC127)
        if (msg.isController())
        {
            // Always forward every CC event unchanged
            output.addEvent(msg, samplePos);

            if (msg.getControllerNumber() == 64)
            {
                const int ccVal = msg.getControllerValue();
                lastCC64.store(ccVal, std::memory_order_relaxed);

                const bool prevSustain = sustainOn.load(std::memory_order_relaxed);
                const bool newSustain = (ccVal >= 64);
                sustainOn.store(newSustain, std::memory_order_relaxed);

                if (!prevSustain && newSustain)
                {
                    // Transition OFF -> ON: register all currently held keys
                    for (size_t note = 0; note < 128; ++note)
                    {
                        if (keyDown[note])
                            noteRegistered[note] = true;
                    }
                    updateRegisteredCount();
                }
                else if (prevSustain && !newSustain)
                {
                    // Transition ON -> OFF: clear registrations, keep keyDown intact
                    noteRegistered.fill(false);
                    registeredCount.store(0, std::memory_order_relaxed);
                }
            }
            continue;
        }

        // Note Off (0x80) - always forward, never clear noteRegistered while sustain is on
        if (msg.isNoteOff(false))
        {
            const int note = msg.getNoteNumber();
            if (note >= 0 && note < 128)
                keyDown[static_cast<size_t>(note)] = false;

            output.addEvent(msg, samplePos);
            continue;
        }

        // Note On (0x90) - including velocity 0 (strictly treated as Note On)
        if (msg.isNoteOn(false))
        {
            const int note = msg.getNoteNumber();
            if (note >= 0 && note < 128)
            {
                const size_t idx = static_cast<size_t>(note);
                keyDown[idx] = true;

                if (!sustainOn.load(std::memory_order_relaxed))
                {
                    // Sustain OFF: always pass through unchanged
                    output.addEvent(msg, samplePos);
                }
                else
                {
                    // Sustain ON: pass once per sustain period
                    if (!noteRegistered[idx])
                    {
                        noteRegistered[idx] = true;
                        updateRegisteredCount();
                        output.addEvent(msg, samplePos);
                    }
                    // else: block duplicate Note On
                }
            }
            else
            {
                output.addEvent(msg, samplePos);
            }
            continue;
        }

        // All other MIDI events (Pitch Bend, Aftertouch, Program Change, etc.)
        output.addEvent(msg, samplePos);
    }
}
