# MIDI Note-On Deduplicator

Een lichte, realtime-veilige VST3 MIDI-effectplugin voor Windows (ontwikkeld met C++20 en JUCE) die ongewenste dubbele `Note On`-triggers bij pad-synthesizers voorkomt wanneer een pianist speelt met het sustainpedaal (`CC64`).

---

## 1. Doel en probleemstelling

### Welk probleem lost deze plugin op?
Wanneer een pianist een piano-partij combineert met een achtergrond-pad (bijvoorbeeld via MIDI-routes in **Cantabile**), worden dezelfde noten vaak meerdere keren achter elkaar aangeslagen terwijl het sustainpedaal is ingedrukt (`CC64 >= 64`).

Voor een piano klinkt dat natuurlijk, maar voor een pad-VST heeft dit grote nadelen:
* **Onnodige stemmen-opbouw (voice stealing):** Elke herhaalde `Note On` triggert een nieuwe pad-stem bovenop de al klinkende stem, waardoor de polyfonie van de synthesizer snel volloopt.
* **Audio-onderbrekingen en CPU-pieken:** Doordat de synthesizer steeds nieuwe stemmen met lange attack- en releasetijden moet berekenen, stijgt de CPU-belasting en kunnen hoorbare audio-dropouts of "pompende" volume-pieken ontstaan.

### Hoe werkt de oplossing?
De **MIDI Note-On Deduplicator** wordt als MIDI-effect vóór de pad-VST geplaatst. De plugin analyseert binnenkomende MIDI-events zonder enige audioverwerking of extra MIDI-latency, blokkeert ongewenste herhaalde `Note On`-berichten tijdens sustain, en laat alle overige MIDI-data (`Note Off`, `CC64`, overige CC's, Pitch Bend, enz.) ongewijzigd door zodat er nooit hangende noten ontstaan.

---

## 2. Parameters & Bediening

De plugin beschikt over twee host-parameters (volledig aanstuurbaar vanuit Cantabile states en bindings, én tweeweg gekoppeld aan de UI) plus een reset-knop:

### 1. `Mode` (`mode`)
Bepaalt hoe `Note On`-events worden verwerkt wanneer sustain actief is (`CC64 >= 64`).
* **Waarden:** `Notes` (standaard) | `Chords`
* **Gedrag:** Kan naadloos worden gewijzigd (ook midden tijdens een actieve sustain-periode), waarbij de lopende sustain-registratie behouden blijft.

### 2. `MIDI Channel` (`midiChannel`)
Bepaalt op welk MIDI-kanaal de deduplicatie actief is.
* **Waarden:** `0 - Omni` | `1` t/m `16` (standaard: `1`)
* **Kanaal `1` t/m `16`:** Alleen MIDI-berichten op het geselecteerde kanaal worden verwerkt; berichten op andere kanalen gaan volledig ongewijzigd door.
* **`0 - Omni`:** Alle MIDI-kanalen (`1` t/m `16`) delen één gezamenlijke interne note- en sustain-registratiepool. Elk doorgestuurd MIDI-bericht behoudt hierbij zijn **oorspronkelijke MIDI-kanaal** op MIDI OUT.

### 3. `Reset`-knop (UI)
* Zet uitsluitend de actieve runtime-status terug naar de beginstand (`Sustain = OFF`, `Last CC64 = 0`, `Registered notes = 0`).
* Wijzigt **niet** de gekozen `Mode` of het ingestelde `MIDI Channel`.

---

## 3. Regels per Mode en Algemene MIDI-regels

### Algemene regels (gelden in beide modes)
* **Sustain-interpretatie (`CC64`):**
  * `CC64 < 64` → Sustain **OFF**
  * `CC64 >= 64` → Sustain **ON**
  * `CC64` wordt zelf altijd ongewijzigd doorgestuurd.
* **Sustain OFF (`CC64 < 64`):** Alle binnenkomende `Note On`-berichten gaan direct en ongewijzigd door.
* **Toetsen ingedrukt vóór sustain (`Sustain OFF → ON`):** Alle toetsen die op het moment van pedaal indrukken al fysiek omlaag zijn, worden direct geregistreerd (`Registered notes` wordt bijgewerkt naar dat aantal).
* **`Note Off` (`0x80`):** Wordt **altijd** ongewijzigd doorgestuurd (ongeacht sustain-status of registratie), zodat de achterliggende synthesizer nooit hangende noten krijgt. Een `Note Off` tijdens sustain wist de interne registratie van die noot *niet*.
* **Velocity & Overige MIDI-events:**
  * Doorgelaten `Note On`-berichten behouden exact hun oorspronkelijke velocity en timestamp.
  * `Note On` met `velocity = 0` wordt strikt als `Note On` behandeld en niet omgezet naar `Note Off`.
  * Alle overige CC's (`CC0`–`CC127`), Pitch Bend, Program Change, Aftertouch en systeem-berichten worden ongewijzigd doorgestuurd.

---

### Mode 1: `Notes` (Deduplicatie per losse noot)
Bedoeld voor spel waarbij tijdens één pedaalperiode elke noot maximaal één keer mag klinken, maar nieuwe aanvullende noten nog wel mogen bijkomen.

1. **Tijdens `Sustain ON` (`CC64 >= 64`):**
   * Komt een `Note On` binnen voor een noot die in deze sustain-periode **nog niet** is geregistreerd → **PASS** (noot wordt doorgestuurd en geregistreerd; `Registered notes` gaat met 1 omhoog).
   * Komt een `Note On` binnen voor een noot die in deze sustain-periode **al wel** is geregistreerd → **BLOCK** (retrigger wordt tegengehouden).
2. **Bij loslaten pedaal (`Sustain ON → OFF`, `CC64 < 64`):**
   * Alle nootregistraties worden gewist (`Registered notes` gaat naar `0`).
   * In een volgende sustain-periode zijn alle noten weer opnieuw beschikbaar.

---

### Mode 2: `Chords` (Akkoord-freeze met Legato Pedaling)
Bedoeld voor pad-begeleiding waarbij uitsluitend het gespeelde akkoord mag doorklinken en tussentijdse melodienoten worden tegengehouden, met ondersteuning voor legato-pedaalwissels.

1. **Bij indrukken pedaal (`Sustain OFF → ON`):**
   * Alle op dat moment ingedrukte akkoordnoten worden geregistreerd (`Registered notes` toont het aantal vastgehouden akkoordnoten).
2. **Tijdens `Sustain ON` (`CC64 >= 64`):**
   * **Alle** nieuwe `Note On`-events worden direct geblokkeerd (`Registered notes` blijft bevroren op het aantal akkoordnoten).
   * Slaat de pianist tussendoor een losse noot aan en laat deze weer los vóór de pedaalwissel (`Note Off`), dan klinkt deze noot helemaal niet op de pad.
   * Legt de pianist vlak vóór de pedaalwissel alvast het **volgende akkoord** neer (terwijl sustain nog even `ON` staat), dan onthoudt de plugin welke toetsen op dat moment fysiek ingedrukt blijven, inclusief hun oorspronkelijke **velocity** en **MIDI-kanaal**.
3. **Bij loslaten pedaal (`Sustain ON → OFF`, `CC64 < 64` — Legato Pedaling):**
   * Alle nootregistraties worden gewist (`Registered notes` gaat naar `0`).
   * **Eerst** wordt het `CC64 < 64` bericht doorgestuurd (zodat de pad-VST het vorige akkoord netjes loslaat).
   * **Direct daarna** stuurt de plugin op dezelfde sample-positie automatisch een `Note On` uit voor elke toets van het nieuwe akkoord die nog steeds fysiek ingedrukt is, met de exacte **oorspronkelijke velocity** en het **oorspronkelijke MIDI-kanaal**.
   * Zodra het pedaal direct daarna weer wordt ingedrukt (`Sustain ON`), worden deze nieuwe akkoordnoten geregistreerd zonder dubbele `Note On`-triggers te veroorzaken.

---

## 4. Bouwen & Testen (Windows / Visual Studio / CMake)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -DJUCE_DIR="C:/JUCE"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```
