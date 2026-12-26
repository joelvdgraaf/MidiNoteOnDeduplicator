#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "../Source/MidiNoteDeduplicator.h"
#include <iostream>
#include <vector>

class ConsoleTestRunner : public juce::UnitTestRunner
{
public:
    void logMessage(const juce::String& message) override
    {
        std::cout << message << std::endl;
    }
};

class MidiNoteDeduplicatorUnitTests : public juce::UnitTest
{
public:
    MidiNoteDeduplicatorUnitTests() : juce::UnitTest("MidiNoteDeduplicatorTests", "MIDI") {}

    void runTest() override
    {
        beginTest("1-3. Note On without sustain, velocity preserved, velocity 0 stays Note On");
        {
            MidiNoteDeduplicator d;
            juce::MidiBuffer in, out;
            in.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 97), 10);
            in.addEvent(juce::MidiMessage::noteOn(1, 62, (juce::uint8) 0), 20);

            d.processMidi(in, out);

            std::vector<juce::MidiMessage> msgs;
            std::vector<int> stamps;
            for (const auto m : out)
            {
                msgs.push_back(m.getMessage());
                stamps.push_back(m.samplePosition);
            }

            expectEquals((int) msgs.size(), 2);
            expect(msgs[0].isNoteOn(false));
            expectEquals(msgs[0].getNoteNumber(), 60);
            expectEquals((int) msgs[0].getVelocity(), 97);
            expectEquals(stamps[0], 10);

            expectEquals((int) (msgs[1].getRawData()[0] & 0xF0), 0x90);
            expectEquals(msgs[1].getNoteNumber(), 62);
            expectEquals((int) msgs[1].getVelocity(), 0);
            expectEquals(stamps[1], 20);
        }

        beginTest("4-7. Notes mode: Sustain ON deduplication and Note Off always passed");
        {
            MidiNoteDeduplicator d;
            juce::MidiBuffer in, out;
            in.addEvent(juce::MidiMessage::controllerEvent(1, 64, 127), 0);
            in.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 5);   // PASS
            in.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 80), 15);   // BLOCK
            in.addEvent(juce::MidiMessage::noteOff(1, 60, (juce::uint8) 64), 25);  // PASS
            in.addEvent(juce::MidiMessage::noteOn(1, 64, (juce::uint8) 90), 35);   // PASS

            d.processMidi(in, out);

            expectEquals(out.getNumEvents(), 4);
            expect(d.isSustainOn());
            expectEquals(d.getRegisteredNoteCount(), 2);
        }

        beginTest("8. Keys held down before Sustain ON get registered");
        {
            MidiNoteDeduplicator d;
            juce::MidiBuffer in, out;
            in.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 0);
            in.addEvent(juce::MidiMessage::noteOn(1, 64, (juce::uint8) 100), 1);
            in.addEvent(juce::MidiMessage::controllerEvent(1, 64, 64), 2);
            in.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 110), 3); // BLOCK
            in.addEvent(juce::MidiMessage::noteOn(1, 64, (juce::uint8) 110), 4); // BLOCK
            in.addEvent(juce::MidiMessage::noteOn(1, 67, (juce::uint8) 110), 5); // PASS

            d.processMidi(in, out);

            expectEquals(out.getNumEvents(), 4);
            expectEquals(d.getRegisteredNoteCount(), 3);
        }

        beginTest("9-11. Note Off during sustain does not unregister; Sustain OFF clears registrations");
        {
            MidiNoteDeduplicator d;
            juce::MidiBuffer in, out;
            in.addEvent(juce::MidiMessage::controllerEvent(1, 64, 100), 0);
            in.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 1);
            in.addEvent(juce::MidiMessage::noteOff(1, 60), 2);
            in.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 3);
            in.addEvent(juce::MidiMessage::controllerEvent(1, 64, 63), 4);
            in.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 5);

            d.processMidi(in, out);

            expectEquals(out.getNumEvents(), 5);
            expect(!d.isSustainOn());
            expectEquals(d.getLastCC64Value(), 63);
            expectEquals(d.getRegisteredNoteCount(), 0);
        }

        beginTest("16-17. All CCs 0-127 and other MIDI channels pass unchanged");
        {
            MidiNoteDeduplicator d;
            juce::MidiBuffer in, out;
            for (int cc = 0; cc < 128; ++cc)
                in.addEvent(juce::MidiMessage::controllerEvent(1, cc, cc), cc);

            in.addEvent(juce::MidiMessage::controllerEvent(2, 64, 127), 200);
            in.addEvent(juce::MidiMessage::noteOn(2, 60, (juce::uint8) 100), 201);
            in.addEvent(juce::MidiMessage::noteOn(2, 60, (juce::uint8) 100), 202);
            in.addEvent(juce::MidiMessage::pitchWheel(1, 8192), 203);
            in.addEvent(juce::MidiMessage::programChange(1, 5), 204);
            in.addEvent(juce::MidiMessage::channelPressureChange(1, 50), 205);
            in.addEvent(juce::MidiMessage::aftertouchChange(1, 60, 40), 206);

            d.processMidi(in, out);
            expectEquals(out.getNumEvents(), 135);
        }

        beginTest("18-20. Independent instances and Reset keeps channel & mode");
        {
            MidiNoteDeduplicator d1, d2;
            d1.setTargetChannel(4);
            d1.setMode(MidiNoteDeduplicator::Mode::Chords);

            juce::MidiBuffer in, out;
            in.addEvent(juce::MidiMessage::noteOn(4, 60, (juce::uint8) 100), 0);
            in.addEvent(juce::MidiMessage::controllerEvent(4, 64, 127), 1);

            d1.processMidi(in, out);
            expect(d1.isSustainOn());
            expectEquals(d1.getRegisteredNoteCount(), 1);
            expect(!d2.isSustainOn());

            d1.reset();
            expect(!d1.isSustainOn());
            expectEquals(d1.getLastCC64Value(), 0);
            expectEquals(d1.getRegisteredNoteCount(), 0);
            expectEquals(d1.getTargetChannel(), 4);
            expect(d1.getMode() == MidiNoteDeduplicator::Mode::Chords);
        }

        beginTest("21-22. Selectable MIDI channel (1-16) and Omni (0) shared pool preserving original channels");
        {
            MidiNoteDeduplicator d;
            juce::MidiBuffer in, out;

            d.setTargetChannel(3);
            expectEquals(d.getTargetChannel(), 3);

            in.addEvent(juce::MidiMessage::controllerEvent(3, 64, 127), 0);
            in.addEvent(juce::MidiMessage::noteOn(3, 60, (juce::uint8) 100), 1);
            in.addEvent(juce::MidiMessage::noteOn(3, 60, (juce::uint8) 100), 2);
            in.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 3);
            in.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 4);

            d.processMidi(in, out);
            expectEquals(out.getNumEvents(), 4);

            in.clear();
            out.clear();
            d.setTargetChannel(0);
            expectEquals(d.getTargetChannel(), 0);

            in.addEvent(juce::MidiMessage::controllerEvent(5, 64, 127), 0); // PASS on ch 5
            in.addEvent(juce::MidiMessage::noteOn(2, 64, (juce::uint8) 100), 1); // PASS on ch 2
            in.addEvent(juce::MidiMessage::noteOn(9, 64, (juce::uint8) 100), 2); // BLOCK (shared pool)
            in.addEvent(juce::MidiMessage::noteOff(7, 64, (juce::uint8) 64), 3); // PASS on ch 7

            d.processMidi(in, out);
            std::vector<juce::MidiMessage> omniMsgs;
            for (const auto m : out)
                omniMsgs.push_back(m.getMessage());

            expectEquals((int) omniMsgs.size(), 3);
            expectEquals(omniMsgs[0].getChannel(), 5);
            expectEquals(omniMsgs[1].getChannel(), 2);
            expectEquals(omniMsgs[2].getChannel(), 7);
        }

        beginTest("23-27. Chords mode: legato pedaling emits held Chord 2 after CC64 OFF with original channel and velocity");
        {
            MidiNoteDeduplicator d;
            d.setTargetChannel(0); // Also verify Omni channel preservation in Chords legato re-emit
            d.setMode(MidiNoteDeduplicator::Mode::Chords);

            juce::MidiBuffer in, out;
            // Chord 1 (C4, E4, G4) played before sustain -> all pass, registeredCount = 0
            in.addEvent(juce::MidiMessage::noteOn(2, 60, (juce::uint8) 90), 0);
            in.addEvent(juce::MidiMessage::noteOn(3, 64, (juce::uint8) 95), 1);
            in.addEvent(juce::MidiMessage::noteOn(4, 67, (juce::uint8) 100), 2);
            d.processMidi(in, out);
            expectEquals(out.getNumEvents(), 3);
            expectEquals(d.getRegisteredNoteCount(), 0);

            // Sustain ON -> registeredCount = 3; release Chord 1; play short passing note 76;
            // then press Chord 2 (62 on ch 5, 65 on ch 6, 69 on ch 7) while sustain is still ON -> blocked for now
            in.clear();
            out.clear();
            in.addEvent(juce::MidiMessage::controllerEvent(2, 64, 127), 10);
            in.addEvent(juce::MidiMessage::noteOff(2, 60), 11);
            in.addEvent(juce::MidiMessage::noteOff(3, 64), 12);
            in.addEvent(juce::MidiMessage::noteOff(4, 67), 13);
            in.addEvent(juce::MidiMessage::noteOn(2, 76, (juce::uint8) 110), 14);
            in.addEvent(juce::MidiMessage::noteOff(2, 76), 15);
            in.addEvent(juce::MidiMessage::noteOn(5, 62, (juce::uint8) 81), 16);
            in.addEvent(juce::MidiMessage::noteOn(6, 65, (juce::uint8) 82), 17);
            in.addEvent(juce::MidiMessage::noteOn(7, 69, (juce::uint8) 83), 18);
            d.processMidi(in, out);

            expectEquals(out.getNumEvents(), 5);
            expectEquals(d.getRegisteredNoteCount(), 3);

            // Pedal lift (Sustain OFF) -> CC64=0 passes FIRST, followed by Chord 2 Note Ons with exact channels & velocities!
            in.clear();
            out.clear();
            in.addEvent(juce::MidiMessage::controllerEvent(2, 64, 0), 30);
            d.processMidi(in, out);

            std::vector<juce::MidiMessage> msgs;
            for (const auto m : out)
                msgs.push_back(m.getMessage());

            expectEquals((int) msgs.size(), 4);
            expect(msgs[0].isController());
            expectEquals(msgs[0].getControllerNumber(), 64);
            expectEquals(msgs[0].getControllerValue(), 0);
            expectEquals(msgs[0].getChannel(), 2);

            expect(msgs[1].isNoteOn(false));
            expectEquals(msgs[1].getNoteNumber(), 62);
            expectEquals((int) msgs[1].getVelocity(), 81);
            expectEquals(msgs[1].getChannel(), 5);

            expect(msgs[2].isNoteOn(false));
            expectEquals(msgs[2].getNoteNumber(), 65);
            expectEquals((int) msgs[2].getVelocity(), 82);
            expectEquals(msgs[2].getChannel(), 6);

            expect(msgs[3].isNoteOn(false));
            expectEquals(msgs[3].getNoteNumber(), 69);
            expectEquals((int) msgs[3].getVelocity(), 83);
            expectEquals(msgs[3].getChannel(), 7);
            expectEquals(d.getRegisteredNoteCount(), 0);

            // Pedal pressed back down (Sustain ON) -> registers Chord 2 (3 notes) without duplicate Note Ons
            in.clear();
            out.clear();
            in.addEvent(juce::MidiMessage::controllerEvent(2, 64, 127), 40);
            d.processMidi(in, out);
            expectEquals(out.getNumEvents(), 1);
            expectEquals(d.getRegisteredNoteCount(), 3);
        }

        beginTest("28. Bypass mode: passes all MIDI events untouched without filtering or updating state");
        {
            MidiNoteDeduplicator d;
            d.setMode(MidiNoteDeduplicator::Mode::Bypass);
            expect(d.getMode() == MidiNoteDeduplicator::Mode::Bypass);

            juce::MidiBuffer in, out;
            in.addEvent(juce::MidiMessage::controllerEvent(1, 64, 127), 0);
            in.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 5);
            in.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 85), 10);
            in.addEvent(juce::MidiMessage::noteOff(1, 60, (juce::uint8) 64), 15);
            in.addEvent(juce::MidiMessage::pitchWheel(3, 12000), 20);

            d.processMidi(in, out);

            std::vector<juce::MidiMessage> msgs;
            std::vector<int> stamps;
            for (const auto m : out)
            {
                msgs.push_back(m.getMessage());
                stamps.push_back(m.samplePosition);
            }

            expectEquals((int) msgs.size(), 5);
            expectEquals((int) msgs[1].getVelocity(), 100);
            expectEquals(stamps[1], 5);
            expectEquals((int) msgs[2].getVelocity(), 85);
            expectEquals(stamps[2], 10);
            expect(!d.isSustainOn());
            expectEquals(d.getRegisteredNoteCount(), 0);
        }

    }
};

static MidiNoteDeduplicatorUnitTests unitTests;

int main()
{
    ConsoleTestRunner runner;
    runner.runAllTests();
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        if (runner.getResult(i)->failures > 0)
            return 1;
    }
    return 0;
}
