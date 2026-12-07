# KUGGE

MASKINHALLEN · en analog stegsekvenser byggd efter Korg SQ-10-manualen (1978).

- 3 kanaler (A, B, C) × 12 steg, max 24 steg när A och B går i serie
- 6 lägen: a/d stegat, b/e kontinuerligt, c/f en gång (3×12 eller 1×24)
- RESET-kabel: klicka på ett stegs TRIG OUT så kopplas kabeln till RESET IN och slingan blir kortare
- Spänningsstyrd klocka: SPEED, LIN IN, ×2/V, ÷2/V, och kanal C kan styra stegavståndet
- DUTY, PORTAMENTO A/B, RANGE ±1/±5 V, mixer A+B
- MIDI ut: varje kanal till ton, CC, pitchbend eller velocity. TRIG OUT per steg som egen MIDI-ton
- 32 presets (MINIMAL, TECHNO, ELECTRO, SQ-10) och SLUMP per rad
- En ren sekvenser: inget eget ljud, allt går ut som MIDI

Motorn (`src/Motor.h`) har ingen JUCE och testas mot manualen i `tests/motor_test.cpp`.
Licensnycklarna finns inte i repot, bara hashar i `src/LicensPool.h`.

## MASKINHALLEN-EXTRA

Allt står på "som originalet" från början.

- **VÄXEL B / C + LÄNGD**: släpp rad B och C från A, med eget utväxlingsförhållande (3:4, 2:3, 5:4 ...) och egen längd. Mönstret rör sig mot takten.
- **SLÄP**: en fjärde rad med mikrotiming per steg, upp till 45 % av steget.
- **Fler kablar**: högerklicka på ett TRIG OUT och koppla det till RESET IN, STEP IN (steget hoppas över) eller START/STOP IN (stannar där).
- **KALLSTART**: manualen säger att SQ-10 ska värmas i 10 minuter. KUGGE startar lite ostämd och hittar tonen efter en halv minut.
