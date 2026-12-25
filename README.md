# FSound

A sample editor for the Atari ST, STE, TT and Falcon, for sounds with 8 or 16 bits, mono or stereo. It runs in GEM windows under TOS, MultiTOS and the like, with 80
columns or more, and was made with SpIDE, from the [spasm](https://github.com/FrankBRetro/spasm) project.

![FSound with a drum loop](docs/fsound.png)

## Use

Drag over the wave to choose a part; Shift and a click, or pulling at one of its ends, changes it. A double click chooses everything. What *Sound* does, it does with
the part that is chosen, or with all of it if there is none. The space bar plays from there, and stops.

| | |
|---|---|
| *Edit* | cut, copy, paste, paste and mix, keep only this, put in silence, sine, square and saw waves or noise. *Undo* goes back ten steps |
| *Sound* | louder or quieter, as loud as possible, fades, silence, echo, backwards, softer (fewer high tones), around zero (takes a click at the ends away) |
| *Kind of sound* | another rate, 8 or 16 bits, mono or stereo. The sound stays the same, or gets higher or lower with *Only play it at this speed* |
| *View*, `+` and `-` | from the whole sound to single values |
| arrows, Home | move the place; with Shift the end of the choice |

**Playing** needs DMA sound: 8 bits on an STE, Mega STE and TT, 16 bits on a Falcon. The nearest rate that the machine has and that is fast enough is used, and the
sound is adapted while it plays, so nothing is lost in the file. A plain ST edits sounds but stays silent.

## Files and other programs

| | |
|---|---|
| `.WAV` | reads 8, 16, 24 and 32 bits without compression, writes 8 and 16 |
| `.AVR`, `.AU` | reads and writes |
| `.RAW` | writes; reads it, and `.SAM`, `.SPL` and unknown `.SND`, as signed 8 bit mono: tell the right rate in *Kind of sound* |

The clipboard gets `SCRAP.WAV`. What is pasted is made to fit the sound it goes into. Files that are dropped on a window or sent by the desktop are opened.
`undo.kb` in `FSOUND.INF` is how many kilobytes *Undo* may use, 2048 unless you change it.

*Theme...* chooses the colours and the look of the buttons, for all programs that were made with SpIDE.

## Scripts

STREX scripts reach FSound at `FSOUND.1`. Places are frames, counted from 0.

| | |
|---|---|
| `NEW`, `OPEN path`, `SAVE [path]`, `INFO` | `INFO` answers with frames, rate, bits and channels |
| `SELECT from to\|ALL\|NONE`, `SELECTION` | |
| `VALUE frame [channel]`, `PEAK` | -32768 to 32767, also with 8 bits |
| `PLAY [LOOP]`, `STOP`, `POSITION` | the frame that is heard now, or -1 |
| `CUT`, `COPY`, `PASTE`, `MIX`, `DELETE`, `CROP`, `UNDO`, `REDO` | |
| `GAIN percent`, `NORMALISE [percent]`, `FADE IN\|OUT`, `SILENCE`, `REVERSE`, `ECHO ms percent`, `SMOOTH`, `CENTRE` | |
| `INSERT SILENCE\|SINE\|SQUARE\|SAW\|NOISE hertz ms` | |
| `CONVERT rate bits channels`, `RATE n` | `RATE` changes only the speed |
| `ZOOM n\|ALL` | frames for one dot; below 0 dots for one frame |

and what every program with a port made with SpIDE knows: `GET`, `SET`, `CLICK`, `MENU`, `KEY`, `TYPE`, `FORMS`, `CONTROLS`, `ERROR`, `VERSION`, `QUIT`.

## Building

`make` in this folder, with the spasm project beside it (or `make SPASM=/where/it/is`). `FSOUND.PRG` is for every Atari, `FSND030.PRG` for a 68030 and up.
`make test` runs the tests on a simulated Atari. `FSOUND.PRJ` opens in SpIDE on the Atari too.

## Known limits

A sound has to fit into memory, twice for some effects. There is no recording. Long sounds are drawn from samples of the samples, so a single click may not be seen
until you look closer. **Tested in the simulator of the spasm project so far, not on an Atari: above all, the sound itself has only been checked as numbers.**

MIT licence, see LICENSE.
