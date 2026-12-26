# MidiStrummer

A WCLAP port of [MidiStrummer](https://github.com/MrMatch246/MidiStrummer) by MrMatch246 (GPL-3.0). It is not an official build.

It is made from commit 6975ce8 of March 2025, which calls itself 1.2.1, not from release 1.2.0: the release has no licence yet and
doesn't save its state.

Build: `scripts/build-port.sh ../midi-strummer` in `circuit-forge`. No submodules are needed.

## What works

`check-port.sh` passes. Tried by script in the kit's test page: all controls, tempo and time signature, states with the editor
open and after reopening, with the audio running and suspended.

The notes were compared with the original's, both built natively with the same JUCE: five settings in 14 scenes (without
transport, stopped, playing, tempo changes, loops, jumps, states) at 44.1 to 192 kHz with blocks of 1 to 1000 samples. They are
the same but for the changes below.

As in the original, only notes that arrive in the same block are strummed, so a chord has to come from a clip or another plugin,
and the tempo shown is updated when a button is clicked.

## What was changed

In `PluginProcessor.cpp`:

- A note that is released before its turn is not played, also when both happen in one block. It hung.
- Notes that sound are ended after a reset or a restart by the host.
- A note due exactly at the end of a block comes at the start of the next one. The position was outside the block.
- Controllers and other messages pass at once. They were delayed like notes, at times to before the block, and mixed up with
  notes of the same number. They still count as a step of the strum, so the notes come as before.
- Notes are kept per channel.
- Without a transport, tempo or time signature it uses 120 and 4/4 instead of reading what isn't there.
- The audio thread doesn't allocate.

In `PluginEditor.cpp`: a reopened editor shows the triplet mode and its time signatures. It said "Normal".

`createEditor()` returns nothing with `MIDISTRUMMER_HEADLESS`: `module.wasm` plays and has no editor, `ui.wasm` holds a second
processor that is only edited and shown. The silent audio output is left out.
