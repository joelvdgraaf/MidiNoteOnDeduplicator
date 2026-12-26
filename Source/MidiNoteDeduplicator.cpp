#include "MidiNoteDeduplicator.h"

MidiNoteDeduplicator::MidiNoteDeduplicator() noexcept
{
    reset();
}

void MidiNoteDeduplicator::reset() noexcept
{
    keyDown.fill(false);
    keyVelocity.fill(0);
    keyChannel.fill(1);
    pendingChordNote.fill(false);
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
        reset();
    }
}

int MidiNoteDeduplicator::getTargetChannel() const noexcept
{
    return targetChannel.load(std::memory_order_relaxed);
}

void MidiNoteDeduplicator::setMode(Mode newMode) noexcept
{
    const int next = static_cast<int>(newMode);
    const int prev = mode.exchange(next, std::memory_order_relaxed);

    // Clear stale tracking state when entering or leaving Bypass; keep active sustain state between Notes <-> Chords
    if (prev != next && (newMode == Mode::Bypass || prev == static_cast<int>(Mode::Bypass)))
    {
        reset();
    }
}

MidiNoteDeduplicator::Mode MidiNoteDeduplicator::getMode() const noexcept
{
    return static_cast<Mode>(mode.load(std::memory_order_relaxed));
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

    const Mode activeMode = getMode();

    // Bypass mode: forward every MIDI event completely unchanged without filtering
    if (activeMode == Mode::Bypass)
    {
        for (const auto metadata : input)
            output.addEvent(metadata.getMessage(), metadata.samplePosition);
        return;
    }

    const int activeChannel = targetChannel.load(std::memory_order_relaxed);

    for (const auto metadata : input)
    {
        const auto msg = metadata.getMessage();
        const int samplePos = metadata.samplePosition;
        const int msgChannel = msg.getChannel(); // 1..16 (0 = system message)

        // System messages always pass through untouched
        if (msgChannel == 0)
        {
            output.addEvent(msg, samplePos);
            continue;
        }

        // Channel filter: 0 = Omni (single shared pool across 1..16), 1..16 = exact channel match
        const bool channelMatches = (activeChannel == 0) || (msgChannel == activeChannel);
        if (!channelMatches)
        {
            output.addEvent(msg, samplePos);
            continue;
        }

        // Control Change events (CC0 - CC127)
        if (msg.isController())
        {
            // Always forward CC unchanged first (preserves original channel)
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
                    // Transition OFF -> ON: register all currently held keys (identical for Notes and Chords)
                    for (size_t note = 0; note < 128; ++note)
                    {
                        if (keyDown[note])
                            noteRegistered[note] = true;
                    }
                    pendingChordNote.fill(false);
                    updateRegisteredCount();
                }
                else if (prevSustain && !newSustain)
                {
                    // Transition ON -> OFF: clear registrations
                    noteRegistered.fill(false);
                    registeredCount.store(0, std::memory_order_relaxed);

                    // In Chords mode (legato pedaling): immediately emit Note Ons (with original channel and velocity)
                    // for any keys that were struck while sustain was ON and are still held down.
                    if (activeMode == Mode::Chords)
                    {
                        for (size_t note = 0; note < 128; ++note)
                        {
                            if (keyDown[note] && pendingChordNote[note])
                            {
                                const int outCh = (activeChannel == 0) ? keyChannel[note] : activeChannel;
                                output.addEvent(juce::MidiMessage::noteOn(outCh,
                                                                          static_cast<int>(note),
                                                                          keyVelocity[note]),
                                                samplePos);
                            }
                        }
                    }
                    pendingChordNote.fill(false);
                }
            }
            continue;
        }

        // Note Off (0x80) - always forward on original channel, never clear noteRegistered while sustain is on
        if (msg.isNoteOff(false))
        {
            const int note = msg.getNoteNumber();
            if (note >= 0 && note < 128)
            {
                const size_t idx = static_cast<size_t>(note);
                keyDown[idx] = false;
                pendingChordNote[idx] = false;
            }

            output.addEvent(msg, samplePos);
            continue;
        }

        // Note On (0x90) - including velocity 0 (strictly treated as Note On), always preserves original channel
        if (msg.isNoteOn(false))
        {
            const int note = msg.getNoteNumber();
            if (note >= 0 && note < 128)
            {
                const size_t idx = static_cast<size_t>(note);
                const uint8_t vel = msg.getVelocity();
                keyDown[idx] = true;
                keyVelocity[idx] = vel;
                keyChannel[idx] = msgChannel;

                if (!sustainOn.load(std::memory_order_relaxed))
                {
                    // Sustain OFF: always pass through unchanged on original channel
                    pendingChordNote[idx] = false;
                    output.addEvent(msg, samplePos);
                }
                else
                {
                    // Sustain ON:
                    if (activeMode == Mode::Notes)
                    {
                        // Notes mode: pass each unregistered note once per sustain period on original channel
                        if (!noteRegistered[idx])
                        {
                            noteRegistered[idx] = true;
                            updateRegisteredCount();
                            output.addEvent(msg, samplePos);
                        }
                    }
                    else
                    {
                        // Chords mode: block while sustain is ON, but mark as pending so if still held
                        // when sustain goes OFF (legato pedaling), it emits right after CC64 < 64 on original channel.
                        pendingChordNote[idx] = true;
                    }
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
