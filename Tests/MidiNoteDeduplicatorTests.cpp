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

            // Check raw MIDI status nibble 0x90 (Note On) is preserved for velocity 0
            expectEquals((int) (msgs[1].getRawData()[0] & 0xF0), 0x90);
            expectEquals(msgs[1].getNoteNumber(), 62);
            expectEquals((int) msgs[1].getVelocity(), 0);
            expectEquals(stamps[1], 20);
        }

        beginTest("4-7. Sustain ON deduplication and Note Off always passed");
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
            in.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 1);  // PASS
            in.addEvent(juce::MidiMessage::noteOff(1, 60), 2);                     // PASS
            in.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 3);  // BLOCK
            in.addEvent(juce::MidiMessage::controllerEvent(1, 64, 63), 4);         // Sustain OFF
            in.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 5);  // PASS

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

        beginTest("18-20. Independent instances and Reset behavior");
        {
            MidiNoteDeduplicator d1, d2;
            juce::MidiBuffer in, out;
            in.addEvent(juce::MidiMessage::controllerEvent(1, 64, 127), 0);
            in.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 1);

            d1.processMidi(in, out);
            expect(d1.isSustainOn());
            expect(!d2.isSustainOn());

            d1.reset();
            expect(!d1.isSustainOn());
            expectEquals(d1.getLastCC64Value(), 0);
            expectEquals(d1.getRegisteredNoteCount(), 0);
        }

        beginTest("21-22. Selectable MIDI channel (1-16) and Omni (0)");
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

            in.addEvent(juce::MidiMessage::controllerEvent(5, 64, 127), 0);
            in.addEvent(juce::MidiMessage::noteOn(2, 64, (juce::uint8) 100), 1);
            in.addEvent(juce::MidiMessage::noteOn(9, 64, (juce::uint8) 100), 2);

            d.processMidi(in, out);
            expectEquals(out.getNumEvents(), 2);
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
