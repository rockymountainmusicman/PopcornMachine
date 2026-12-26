# The Popcorn Machine

A granular keyboard synthesizer without a single sample. Every sound is made of small grains, worked out from how each instrument makes its
wave: a tine in front of a pickup, or a reed beside a charged plate. A keyboard takes a fraction of a second to work out, so there is nothing
to wait for. By Umberfield Audio. VST3 and standalone for Windows, Mac and Linux, and AU for the Mac.
The standalone app plays from any MIDI keyboard, and the Windows one offers ASIO: both are under Options > Audio/MIDI Settings.

The player piano plays any MIDI file on whatever keyboard you have set up. **Transpose**, beside the keys, moves what you play by up to an octave either way and leaves the song alone. Press MIDI (or drop a file on the window) to see its paper roll: drag notes to move
or stretch them, double-click to add or remove one, set how hard they are struck, and save the song as a MIDI file for your DAW. Tracks, tempos and drums in the
file are kept, but the drums are not played on the piano. Record counts one bar and then writes down what you play, on top of
what is there, at the song's own tempo, and Tidy puts it on the grid. A small rhythm box keeps you company, from a steady kick, snare and hi-hat to a rhumba, with
a Swing control. The beat is for playing along and is not written into the MIDI file. The song is saved with your session. It comes with the opening of Beethoven's Moonlight Sonata.

**Score**, on the same page, shows the song as sheet music for two hands, and writes out any MIDI file you open and whatever you record. The page follows
the playing, a click on a note plays from there, and - and + make it smaller or larger. Open and drop take scores as well (MusicXML: .musicxml, .xml and .mxl),
which are shown as written and played with their repeats. A PDF or a photo of a score has to be turned into MusicXML by a score scanning program first.

![The Popcorn Machine](docs/PopcornMachine.png)

- **Toss** at 0 plays the instrument itself. Turned up, the sound breaks into kernels that are thrown to other moments, pitches and places.
- **Pattern** says how they fly, **Notes** where they land, and **Timing** locks them to the song's tempo.
- **Blend** goes from the first keyboard to the second. Kernels then come from both.
- **Player Piano**: Play starts and stops the song, with the keys moving. MIDI opens its paper roll.
- The **space bar** plays and stops the song, whatever page is showing. In a DAW with DAW Sync on it is left to the DAW.
- **DAW Sync**, on the MIDI page, plays the song with your DAW: at its tempo, in its place, starting and stopping with it, and round its loops. The song begins at
  the start of the project. With Sync on and the DAW running, Record goes straight in at the DAW's place. Sessions saved before this version open with it off.
- **Drag to DAW** carries the song onto a track as MIDI. DAW Sync goes off then, so that the track and the song don't play at once.
- **Motion** has a mono tremolo, a stereo tremolo and a chorus. The mod wheel deepens it. The pitch wheel bends two semitones, and the
  sustain pedal works.

## The keyboards

| Name | What it is |
|---|---|
| Rhodeo Suitcase '71 | Tine piano: warm and round, with its stereo tremolo |
| Rhodeo Stage '75 | Tine piano straight from the pickups: more bell, more bark |
| Whirly Bird '62 | Reed piano, the early kind: dark, thick and a little dirty |
| Whirly Bird '74 | Reed piano, the famous one: bright, hollow and quick to growl |

Sources for the numbers: decay times from the Q values in G. Shear's thesis (UC Santa Barbara, 2011), the tines' overtones at 7.11 and 20.25
times the note as quoted in T. Soenderbo's thesis (Aalborg University), and the pickup laws in the DAFx-17 paper on both instruments. The
rest is estimated and waits for a player's judgement. `docs/keyboards-to-come.h` holds untested sketches for later keyboards.

## Building

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --parallel 4
    ctest --test-dir build -C Release

Every push builds the installers on GitHub. Download them from the run under **Actions**: `PopcornMachine-Setup.exe`, `PopcornMachine-Mac.pkg`,
`PopcornMachine-Linux.tar.gz`. They are not signed, so Windows and macOS warn the first time.

## Bookends

The strip along the bottom puts the two amplifiers of Umberto's hand-built pedal around the whole plugin: a MOSFET booster with a
fixed 5k resistor and a Fetzer Valve JFET stage after the instrument, with a volume knob ahead of the JFET. It is off by default and then a plain wire, so songs
saved before it sound the same. **Volume** at 0 dB is as loud as without Bookends; higher is louder and warmer. Switched on, the
two stages add about one sample of delay (0.02 ms), which is not reported to the host. Factory presets leave the strip as it is.
