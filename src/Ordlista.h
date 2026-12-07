#pragma once

// KUGGE: svensk text -> engelsk text. Nyckeln skrivs exakt som i koden.
// Saknas en text här visas den svenska, så inget kan gå sönder.

namespace sprak
{
inline constexpr Par kOrdlista[] =
{
    { "SEKVENSER · SQ-10 STIL · MASKINHALLEN", "SEQUENCER · SQ-10 STYLE · MASKINHALLEN" },
    { "KLOCKA", "CLOCK" },
    { "SEKVENS", "SEQUENCE" },
    { "3 KANALER × 12 STEG", "3 CHANNELS × 12 STEPS" },
    { "KLOCKA IN", "CLOCK IN" },
    { "MIDI UT", "MIDI OUT" },
    { "RÖST", "VOICE" },
    { "STEGAT", "STEPPED" },
    { "KONTINUERLIGT", "CONTINUOUS" },
    { "EN GÅNG", "ONE-TIME" },
    { "  ·  A + B I SERIE", "  ·  A + B IN SERIES" },
    { "SYNK", "SYNC" },
    { "FÖLJ DAW", "FOLLOW DAW" },
    { "MIDI STEG", "MIDI STEP" },
    { "GRUNDTON", "ROOT NOTE" },
    { "KANAL", "CHANNEL" },
    { "TRIG-TON", "TRIG NOTE" },
    { "TRIG-KANAL", "TRIG CHANNEL" },
    { "SÅG / FYRKANT", "SAW / SQUARE" },
    { "VOLYM", "VOLUME" },
    { "AV", "OFF" },
    { "TON", "NOTE" },
    { "C OUT: ingen kabel", "C OUT: no cable" },
    { "SYNK PÅ: klockan följer DAW:ens tempo och SPEED väljer steglängd. AV: fri klocka i Hz, som originalet.", "SYNC ON: the clock follows the DAW tempo and SPEED picks the step length. OFF: free clock in Hz, like the original." },
    { "RANGE: ±1 V (en oktav åt varje håll) eller ±5 V för kanal A och B.", "RANGE: ±1 V (one octave each way) or ±5 V for channels A and B." },
    { "FÖLJ DAW: sekvensen startar och stoppar med DAW:ens play.", "FOLLOW DAW: the sequence starts and stops with the DAW's play." },
    { "MIDI STEG: varje MIDI-ton in flyttar sekvensen ett steg, som STEP-ingången på originalet.", "MIDI STEP: every incoming MIDI note moves the sequence one step, like the STEP input on the original." },
    { "RÖST: den inbyggda synten. A styr tonen, B filtret, C volymen. Stäng av när du skickar MIDI till en egen synt.", "VOICE: the built-in synth. A sets the pitch, B the filter, C the volume. Turn it off when you send MIDI to your own synth." },
    { "START/STOP: kör sekvensen i klockans takt. Ett tryck till stoppar och nollställer (läge b, c, e, f).", "START/STOP: runs the sequence on the clock. Press again to stop and reset (modes b, c, e, f)." },
    { "STEP: ett steg framåt per tryck. Fungerar i alla lägen.", "STEP: one step forward per press. Works in every mode." },
    { "TRIG OUT som MIDI: steget skickar en egen ton (TRIG-TON + steget) på TRIG-KANAL. Bra till en trummaskin.", "TRIG OUT as MIDI: the step sends its own note (TRIG NOTE + step) on TRIG CHANNEL. Great for a drum machine." },
    { "Kabel från C OUT till en av klockans ingångar: kanal C styr då avståndet mellan stegen.", "Cable from C OUT to one of the clock inputs: channel C then sets the spacing between steps." },
    { "På 90-talet låg Stockholms fetaste technoklubb i ett skramlande båtvarv. Den hette ", "In the 90s, Stockholm's phattest techno club was in a rattling boatyard. It was called " },
    { ".\n\nDär lärde jag mig hur techno ska kännas: basen som får plåten att skramla, golvet som svettas, och rytmen som hänger efter, snubblar och ändå alltid landar på ettan.\n\nNågon sa att min musik låter som ett fuktigt betonggolv. Det tog jag som ett beröm.\n\n", ".\n\nThat is where I learned how techno should feel: the bass that makes the metal sheets rattle, the floor that sweats, and the rhythm that lags behind, stumbles and still always lands on the one.\n\nSomeone said my music sounds like a damp concrete floor. I took that as a compliment.\n\n" },
    { "BETONG, ARMERING och FUKT", "BETONG, ARMERING and FUKT" },
    { " är byggda i Maskinhallen för att låta som det golvet.", " are built in the Maskinhallen to sound like that floor." },
    { "Byggt i ett båtvarv.", "Built in a boatyard." },
    { "Klicka för att stänga", "Click to close" },
};
} // namespace sprak
