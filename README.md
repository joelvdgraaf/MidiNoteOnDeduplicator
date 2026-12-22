# MIDI Note-On Deduplicator (VST3 / Windows / Cantabile)

## Overzicht
De **MIDI Note-On Deduplicator** voorkomt dubbele `Note On`-retriggers op MIDI-kanaal 1 wanneer het sustainpedaal (`CC64 >= 64`) actief is.

### Waarom deze versie wel CC64 verwerkt en doorgeeft in VST3
In VST3 worden MIDI Control Changes door hosts zoals Cantabile niet als ruwe MIDI-events gestuurd, maar gekoppeld aan VST3-parameters. Deze versie activeert:
- `JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=1` zodat alle CC-events (waaronder CC64) door JUCE worden ontvangen en teruggezet naar `juce::MidiMessage::controllerEvent(...)` in `processBlock()`.
- `IS_SYNTH TRUE` en `IS_MIDI_EFFECT TRUE` in `CMakeLists.txt` met stereo dummy-bussen zodat Cantabile de plugin zowel als MIDI-filter/insert als op MIDI-routes herkent én alle uitgaande MIDI-berichten (inclusief CC64) doorstuurt.

## Bouwen op Windows (Visual Studio 2022 + CMake)
1. Plaats of kloon JUCE in de map `JUCE/` (of geef het pad op via `-DJUCE_DIR=...`).
2. Configureer en compileer in Release-modus:
```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -DJUCE_DIR="C:/JUCE"
cmake --build build --config Release
```
3. Voer de unit tests uit:
```powershell
ctest --test-dir build -C Release --output-on-failure
```

## Installatie & Instelling in Cantabile
1. Kopieer de gebouwde VST3-bundel vanuit:
   `build\MidiNoteOnDeduplicator_artefacts\Release\VST3\MIDI Note-On Deduplicator.vst3`
   naar `C:\Program Files\Common Files\VST3\`.
2. Voer in Cantabile een **Plugin Scan** uit (*Tools -> Scan Plugin Folders*).
3. **Belangrijke instelling in Cantabile voor CC64 pass-through bij VST3:**
   Omdat VST3 CC-berichten via parameters afhandelt, kan Cantabile standaard CC64 "consumeren" nadat deze aan de plugin is doorgegeven. Controleer in Cantabile op de MIDI-route naar de deduplicator (en in *Options -> MIDI* / *Plugin MIDI Routing*):
   - Zorg dat de MIDI-route van je keyboard naar `MIDI Note-On Deduplicator` op **Channel 1** staat en CC-events doorlaat.
   - Routeer de **MIDI Out** van `MIDI Note-On Deduplicator` naar je Pad VST.
   - Mocht Cantabile CC64 alsnog blokkeren vóór de Pad VST omdat VST3-parameters CC's opeten, splits dan in Cantabile een tweede parallelle MIDI-route van je keyboard rechtstreeks naar de Pad VST die **uitsluitend CC64 (Controller 64)** doorlaat (via een Cantabile MIDI Filter op de route).
