# Changes in Cabrita relative to GoatTracker 2.76 “Silver Fork”

*En castellano: [CAMBIOS.md](CAMBIOS.md).*

Modifications made by Esteban Sebastiani in December 2026. Every modified file carries a note at
the top; new files carry their own notice. Paths in the tables are relative to `goattracker2/`.

## New files

| File | What it does |
|---|---|
| `src/gskin.m`, `src/gskin.h` | macOS interface: grid drawing (Retina, themes, panels), menus, the Preferences, Project Settings, About, Import MIDI, Check Project and Export WAV windows; Spanish keyboard; opening files from the Finder. |
| `src/gcabrita.c`, `src/gcabrita.h` | Per-project settings (`CBRT` block at the end of the .sng), tuning according to the clock, natural tempos and free tempo, check for out-of-range notes. |
| `src/grecover.c`, `src/grecover.h` | Recovery copies of a project with unsaved changes. |
| `src/gverif.c`, `src/gverif.h` | 6502 emulator that runs the player of the exported .sid: CPU time, “ADSR bug”, duration. |
| `src/cabrita-sid.cpp` | Tool that measures a .sid and records it to WAV with reSID (in stereo if the .sid uses two SIDs). |
| `src/player2.s`, `src/altplayer2.s` | Players for two SIDs, taken unchanged from GoatTracker Stereo 2.77 (Cadaver). |
| `src/libresidfp/` | libresidfp 1.3.1, the current reSIDfp engine (Leandro Nini and contributors), with one marked addition. |

## Six voices (two SIDs)

The same Cabrita opens three-voice projects (one SID) and six-voice projects (two SIDs, like
GoatTracker Stereo 2.77 by Cadaver, with the same .sng format). Voices 1-3 go to the first SID and 4-6
to the second, each with its own filter; they are heard on the left and on the right. Three-voice
projects stay exactly as before (export, sound and screen verified byte by byte).

- `MAX_CHN` is 6 and `numchannels` (in `gsong.c`) tells how many voices the project has: 3 or 6, according
  to the order lists in the file. Loops over channels use `numchannels`.
- Engine: `gplay.c` writes voices 4-6 and the second filter to `sidreg2`; `gsid.cpp` emulates the second
  chip (`sid_fillbuffer2`); `gsound.c` opens the audio in stereo.
- Export: with six voices `greloc.c` uses `player2.s` / `altplayer2.s` and writes a PSID v3 with the address
  of the second SID ($D500 by default; `-L` with eight digits, e.g. `-LD420D400`, changes it) and the model
  of both chips.
- Screen: with six voices the grid goes from 100 x 37 to 145 x 40; channels 4-6 sit next to the first three
  and the order list has six rows (`gconsole.c` translates the editor's coordinates).
- Project Settings: “3 voices · 1 SID / 6 voices · 2 SIDs” converts the project either way. New voices start
  with an empty pattern of their own. When going down to three, it warns if voices 4-6 have notes and sets
  them aside: going back to six before saving or opening another project brings them back as they were.
- `gverif.c` follows the six envelopes; `cabrita-sid` records the WAV in stereo.
- `sngspli2.c` and `ins2snd2.c` remain three-voice tools.

## Up to 127 instruments

GoatTracker allows 63 instruments (01-3F); Cabrita allows 127 (01-7F). Up to 63, the `.sng` and the `.sid`
come out as before (verified byte by byte with five pieces).

- `MAX_INSTR` is 128. Instrument 3F is still the one that, with an AD of 02 or more and no wavetable, sets the
  starting tempo (`TEMPO_INSTR`), even though it is no longer the last one.
- Project: with 64 instruments or more the `.sng` begins with `CBS5` instead of `GTS5` (the rest of the format
  does not change), so that GoatTracker does not open it: it would read instruments 64 and up outside its
  memory. Cabrita opens both. “Optimize” compacts instruments 1-7F without moving 3F.
- `.sid`: in packed patterns an instrument change takes bytes 01-3F. If the `.sid` has more than 63
  instruments, `greloc.c` writes 3F followed by the number (`BIGINSTR`), and the four players (`player.s`,
  `player2.s`, `altplayer.s`, `altplayer2.s`) read that extra byte. Without `BIGINSTR` the player is the same
  as before.
- `portar/sngkit.py` accepts up to 127 instruments and `portar/leersng.py` reads `CBS5` (personal tools, not
  in the published source).
- In the first app built with this change the editor did not yet reach instruments 64 to 127 (see “Building:
  stale objects”); this was solved the same day with a full rebuild.
- Tested by Esteban in the app on 2026-12-28: the “+” key on the instrument number goes from 3F to 40.

## Check Project: location of late attacks, and filter wrap-around

- Late attacks: `gverif.c` records the voice and frame of each one (`eventos=` in `cabrita-sid --verificar`).
  `gt2reloc --filas song.sng frames` runs the editor's player without sound and tells which row each voice
  reads in each frame; the note heard in frame F is the last row read up to F - 2 (hard restart and the start
  of the `.sid`). Measured with every attack of five pieces, it finds the right row 99.6 to 100 % of the time.
  The window says where the first one is, and the notes turn red in the grid until the next check, or until
  that note or its instrument is changed in the row.
- The window now counts the late attacks of all six voices (it used to add up only voices 1-3).
- The window used to stay on “measuring” if nothing was touched: the result was only looked for when another
  interface event was pending. It is now looked for on every pass of the editor, and the grid is redrawn.
- Filter: `cabrita_checkfilter` (`gcabrita.c`) follows the filter table from every instrument and every A
  command, with the cutoff it carries, and marks the modulation rows that take it past 00 or FF (the cutoff
  wraps around and the sound opens or closes abruptly). It is computed while drawing, so the row turns red in
  the table as it is edited; Check Project reports it in a line of its own.
- The window's texts with accents or quotes looked wrong (`%s` with UTF-8 text): fixed.
- Marking attacks with a click (the volume rises with no waveform) was also tried: it is of no use, because
  the first test frame GoatTracker uses by default gives that pattern in hundreds of notes of projects that
  sound right. It was left out.
- For testing without windows: `CABRITA_PROBAR_MARCAS="pp:rr,..."` marks rows in the grid (with
  `CABRITA_CAPTURA`).

## Audio performance on Apple Silicon (2026-12-27)

Measured with a test that runs the editor's audio path with no device (two SIDs, reSID-fp with resampling,
44,100 Hz) on a fast core; in the app the audio thread runs slower, and the idle editor used about 28 % of a
core.

- `resid-fp/sidfp.cpp`: the resampling filter (a dot product of some 740 values, twice per sample) only had
  vector code for Intel (SSE); on arm64 it went one value at a time. NEON version with four accumulators: from
  7.5 % to 2.5 % of a core. The output differs by at most 1 in 65,536 (rounding), in 0.1 % of the samples.
- `gsid.cpp`: with the project stopped, the chips were still emulated cycle by cycle to produce silence. A chip
  now rests when its registers do not change, its three gates are closed, its three envelopes are at zero and
  the last block it produced was already flat; while it rests it is not emulated, and the first register change
  wakes it up. While playing, the output is identical bit by bit; stopped, from 6.7 % to 0.
- `goattrk2.c`, `gskin.m`: the editor generates audio at the output device's rate (48,000 Hz on almost every
  Mac; `-M` sets it by hand). It used to generate at 44,100 and the system resampled it again.
- `makefile`: `-Wl,-dead_strip` leaves out some 170 functions nobody calls (leftovers of other platforms).
- What is exported does not change: the `.sid` files, the measurements and the WAVs of five pieces are identical.
- Tried and discarded: link-time optimization (`-flto`) gives 10 % more in the emulation and complicates the
  build; the screen already redraws only the cells that change.

## reSIDfp emulation engine (2026-12-27)

Until then Cabrita used two engines from GoatTracker's days: the editor, reSID-fp (2008); Export WAV, reSID 0.16
(2004). The current reSIDfp was added: **libresidfp 1.3.1**, from the libsidplayfp project
(https://github.com/libsidplayfp/libresidfp, GPL v2 or later), with newer models of the filters, the envelopes,
the combined waveforms and the leakage of voices whose envelope is at zero.

- `src/libresidfp/`: the package's code as it comes (without its tests), plus the two headers its `configure`
  generates (`siddefs-fp.h`, `residfp/sidversion.h`). Only change, marked “Cabrita”: `cabritaEnvelope()` in
  `SID.h` and `residfp/residfp.{h,cpp}`, to read the envelope levels (meters and resting). It is built with its
  own options (`makefile.common`, `LIBRESIDFP`).
- The default engine did not change that day; it did on 2026-12-28 (next section).
- `cabrita-sid --wav … --motor resid | residfp-viejo | residfp` (or `CABRITA_MOTOR`): reSID 0.16 (same WAV as
  before), the editor's older reSID-fp, or the new one. `--frecuencia Hz` changes the WAV's sample rate.
- Editor: **FP2** pill in the top bar, next to INT and FP. FP2 lit = new engine (INT chooses resampling or
  decimation); turning it off or clicking FP goes back to the older one. It is stored in the configuration as
  “interpolation” 4 or 5 (`-I5`).
- The new engine is about 3 dB quieter than the other two, with almost no DC offset (reSID 0.16 leaves +0.014
  in the WAV) and with a very low noise floor (−71 dB) that the package adds on purpose. By bands, the three
  differ by less than 1 dB in three pieces; in one of them the second SID is 0.8 dB lower relative to the first.
- Resting (see “Audio performance”): with the project stopped, the instruments' pulse and filter tables keep
  running and change registers in silence; they no longer prevent resting (what counts is the gates, the volume
  and, on the 6581, the filter). The new engine models voice leakage: while playing it is always emulated; when
  stopped the leakage is left out, and only its noise floor remains.
- Cost of the editor's audio with two SIDs, on a fast core: reSID-fp 2.6 %, new reSIDfp 4.2 % (it was 7.5 %
  before the optimization above).
- `herramientas/comparar-motores.sh`: renders a fragment with the three engines at matched levels (personal
  tool, not in the published source).

## Default engine: reSIDfp (2026-12-28)

Esteban compared the three engines by ear (fragments of three pieces at matched levels) and chose the current
reSIDfp, for the editor and for Export WAV.

- Editor: starts with FP2 and INT lit (interpolation 5; `-I3` goes back to reSID-fp). A configuration saved with
  the previous default (3) moves to 5 once; any other value was chosen by hand and stays. To know whether it has
  already moved, `~/.goattrk/goattrk2.cfg` has a comment line, `;Cabrita defaults: 2`: being a comment, the
  file's layout is still GoatTracker's. From then on, going back to FP from the editor is respected.
- SHIFT+F9 cycles through off, INT, FP with INT, and FP2 with INT. With values 4 and 5 GoatTracker's count ended
  in “FP without INT”, the mode the original skipped.
- `cabrita-sid --wav` (and with it Export WAV) uses reSIDfp unless told otherwise. `--motor resid` gives the
  earlier WAV byte by byte; `--motor residfp-viejo`, the one of the earlier editor.
- End of the WAVs with reSIDfp: 1.5 s are kept after the last sample above the threshold and faded to zero (with
  the other engines, 0.3 s and a cut, as always). With reSID 0.16, four of five pieces ended with several seconds
  of pure DC offset, which the trimming does not recognize as silence (7 s in one of them), and a step at the
  end. With reSIDfp they end when the music dies away, so the WAVs are shorter (222.6 s instead of 229.4 s in
  that piece) as well as about 3 dB quieter.
- Test: `CABRITA_PROBAR_MOTOR=1` (with another `HOME`) tells which engine the editor starts with, goes once
  around SHIFT+F9 and quits the normal way, which saves the configuration.
- Checked: without `--motor`, the WAV is that of `--motor residfp` of the day before except for the faded end;
  `--motor resid` and `residfp-viejo`, identical to those of the day before in five pieces; `--verificar`,
  identical. With the default engine, at 48,000 Hz and 1024 samples per call, the editor takes at most 4.3 ms per
  call out of a 21.3 ms period (two SIDs); with reSID-fp, 2.0 ms.

## Mute and solo: solos that add up and master buttons (2026-12-28)

Requested by Esteban on trying each channel's M and S buttons: solo was exclusive (soloing one channel removed the
others' solo) and they wanted solos to add up, plus two master buttons like those of a DAW.

- Solo has a state of its own (`chn[c].solo`); before, “solo” meant “the others muted”. With one or more channels
  soloed, only those are heard; with none, all of them. Another click on S takes that channel out of solo and
  leaves the others.
- A muted channel (M) is never heard, soloed or not. Soloing a channel unmutes it (S means “I want to hear this
  one”); muting does not touch the solos.
- Channels that are not heard, because of M or because others are soloed, look dimmed in the grid and in the
  meters. Each channel's M pill lights up only for its own mute.
- Master M and S buttons in the top row, to the left of FV, drawn like the other pills:
  - **Master M:** if any channel is muted, it unmutes them all; if none is, it mutes them all. Lit while any
    channel is muted.
  - **Master S:** if any channels are soloed, it clears them all and remembers them (everything is heard again);
    if none is, it restores the ones it had cleared. Lit while any channel is soloed.
- They only affect what is heard in the editor: neither the project nor what is exported changes. In a new or just
  opened project, everything is off. When going down to three voices, the solos of voices 4 to 6 are forgotten.
- The project's name in that row is cut at 40 characters with three voices (it was 49), to make room for the two
  pills; with six voices, at 46.
- Tests: `CABRITA_PROBAR_MUTE` accepts uppercase `M` and `S` for the master buttons, clicking their real place in
  the grid, and reports M, S and which channels are heard.
- `CABRITA_PROBAR_GUARDAR` no longer accepts a project outside a temporary folder, because it saves over the open
  file.
- Files: `gplay.c`, `gplay.h`, `gdisplay.c`, `goattrk2.c`, `gsong.c`, `gconsole.h` (`TOPX`) and `gskin.m` (spacing
  of the two pills in the top row).
- Tested by Esteban in the app on 2026-12-28.

## Safe saving and recovery copy (2026-12-28)

Before, saving emptied the file and wrote it again in place, without checking that the writing went well: a power
cut or a full disk at that moment left it broken.

- Projects and instruments (`gsong.c`, `safeopen` and `safeclose`): the new contents are written to a hidden file
  next to the original (`.cabrita-<process>.tmp`), forced to disk (`F_FULLFSYNC`) and only then take its name.
  Permissions, Finder tags and creation date are kept; a link is still a link. If files cannot be created in the
  folder, or the file has more than one hard link, it is written in place, as before. A hidden file left by a
  power cut is removed by the next save in that folder.
- If something cannot be saved or opened, the app says so. Before, the panel came back with no explanation, and
  opening said nothing (`loadsong()` now returns whether it could).
- Recovery copy (`grecover.c`): while there are unsaved changes, at most every 15 seconds a copy is written to
  `~/.goattrk/recuperacion/`, only if the project changed since the previous one. It is deleted on saving or on
  choosing “Don't Save”. If Cabrita ends any other way (power cut, crash), the next time it offers “Recover”,
  “Not Now” (it is offered again at the next start) or “Discard”. What is recovered keeps its name and folder and
  has unsaved changes: the original is not touched until it is saved. Each session holds its copy with `flock`,
  so two Cabritas open at once do not offer each other's copies.
- Tests without windows: `CABRITA_PROBAR_RECUPERACION`, `CABRITA_PROBAR_RECUPERAR` (`recuperar`, `descartar`),
  `CABRITA_PROBAR_NOGUARDAR`, `CABRITA_PROBAR_CORTE` (cuts right before the change of name) and
  `CABRITA_RECUPERACION_MS`. With SDL in dummy mode, dialogs are printed to the terminal instead of opening.
- Tested by Esteban in the app on 2026-12-28: closed abruptly with two unsaved notes, “Recover” brought them back.

## Long names and paths (2026-12-28)

`MAX_FILENAME` went from 60 to 1024 and `MAX_PATHNAME` from 256 to 1024 (`gfile.h`): a project with a name longer
than 59 bytes did not open, and `gt2reloc` crashed with long paths. Any name macOS allows (255 bytes) is now valid;
`gt2reloc` says so and exits with an error if the path is longer than 1023 or the project cannot be opened (it used
to export an empty one). The text-mode file selector still shows 60 columns (`FILESEL_WIDTH`). Accents in the
project's name look right above the grid (`skin_gridname`); they used to come out as symbols.

## Compatible with macOS 11 and later (2026-12-28)

The app declared macOS 11, but its files were built for the macOS of the Mac it was made on (27), and so were
Homebrew's SDL libraries. All six files now require macOS 11.0. It is still for Apple Silicon only.

- `compilar-sdl.sh` builds SDL 3.4.22, sdl2-compat 2.32.74 and sdl12-compat 1.2.78 (the same versions) from the
  official archives, checking their SHA-256, and leaves them in `bibliotecas/`. The `makefile` and
  `empaquetar-app.sh` use them if they are there; if not, they go on using Homebrew's.
- `empaquetar-app.sh` declares in the app the macOS version its files really require, instead of a fixed number.
- `gskin.m`: macOS 11 has no hierarchical colors for symbols, and one symbol has another name; they are drawn in a
  different way. `CABRITA_PROBAR_MACOS11` tests it on a newer system.
- Checked with five pieces against the previous app: `.sid`, `.sng`, whole WAVs and measurements, identical. It has
  yet to be tested on a Mac with a system older than 27.

## Audio latency (2026-12-27)

- GoatTracker's audio buffer was 100 ms (4096 samples: a note played on the keyboard was heard some 85-93 ms late).
  A configuration still at that value uses 25 ms, that is, 1024 samples (21.3 ms at 48,000 Hz). Any other value in
  the configuration file, or `-B`, is used as it is: 99 on the first line of `~/.goattrk/goattrk2.cfg` brings back
  the earlier buffer.
- Measured with the real audio device and a two-SID piece, sending silence to the device
  (`CABRITA_PROBAR_AUDIO=seconds`, with no window using `SDL_VIDEODRIVER=dummy`): with 1024 samples the longest
  audio call took 2.0 ms with the older engine and 4.2 ms with the new reSIDfp, out of a 21.3 ms period, and no
  call was late (longest wait, 21.5 ms). 512 samples are also enough.
- `bme/bme_snd.c`: counters for those calls, only while the test runs.
- Esteban confirmed by ear in the app on 2026-12-28, with the new reSIDfp as the default, that there are no dropouts
  and that the playing row stays in sync with the sound. `CABRITA_LATENCIA_MS` adjusts it if needed.

## Removal of inherited code (2026-12-27)

GoatTracker came with code for other platforms and for boards with a real SID that cannot be used on macOS. It was
removed from the source.

- `__WIN32__` and `__amigaos__` branches of `gfile.c`, `goattrk2.c`, `greloc.c`, `gsound.c`, `gt2reloc.c` and
  `gsound.h`, taken out with `unifdef` (which does not touch the rest of the code).
- HardSID and CatWeasel output (`gsound.c`, `cwsid.h`) and its `-C`, `-H`, `-T` and `-U` options. The four values
  are still in the configuration file, which keeps GoatTracker's format. `sound_init` no longer takes those two
  parameters.
- Files: `makefile.win`, `makefile.mos`, `makefile.xmingw32`, `bme/makefile.win`, `bme/dat2inc.exe`,
  `bme/datafile.exe`, `goattrk2.rc`, `goattrk2.res`, `goattrk2.ico` and the `morphos/` folder.
- `readme.txt`, GoatTracker's original manual, still describes those options.
- `ins2snd2`, `sngspli2` and `mod2sng` (GoatTracker's tools for three-voice projects; not in the app) stay as they
  were, and so do the assembler and the `bme` library, which are third-party.

## Building: stale objects (2026-12-27)

- The `makefile` did not rebuild a `.c` when a header changed. Some objects predated the six voices and still had the
  old values of `MAX_CHN` and `MAX_INSTR`. In the app built on the afternoon of 2026-12-27, the instrument editor,
  the tables, the patterns and undo did not reach instruments 64 to 127 (the format, saving and exporting did), and
  undo worked with the three-voice layout.
- `makefile.common`: all of the editor's objects depend on all headers (rebuilding everything takes 5 seconds);
  `make clean` also deletes the objects of `libresidfp/`.
- Rebuilt from scratch. `CABRITA_PROBAR_INSTR=1` checks the editor without windows with instruments above 63: going
  to 100, moving on to 7F, inserting and deleting a table row (which adjusts the pointers of instruments 20, 100 and
  127), undoing a change in instrument 100, and going from 3F to 40 in a pattern's instrument column.
- `gsong.c`: with the player stopped, opening a project leaves each channel's position as it is after a “stop”.
  Before, it depended on a race between the audio thread and loading (and with it, a detail of test notes: the pulse
  table skips a step when that position is 0).

## Building from the repository (2026-12-28)

`make` builds `bme/datafile` and `bme/dat2inc` when it needs them (`makefile.common`). Before, whoever downloaded the
code with git could find them missing, because file dates change. They are not included in the source as binaries.
`make` also creates the `linux/` folder, which git did not bring.

## Modified files

| File | Change |
|---|---|
| `src/goattrk2.c`, `src/goattrk2.h` | Program name; per-project settings; opening files; follow playback by default; mouse editing; playback buttons; change of starting tempo; fix of an overflow with long paths. |
| `src/gconsole.c` | Integration with the new interface: drawing, margins, mouse, UTF-8 text, menus. |
| `src/gdisplay.c` | Panels of the main screen, translatable texts, playback buttons. |
| `src/ghelp.c` | Help in Spanish and in two columns. |
| `src/gfile.c` | Native macOS file selector. |
| `src/gpattern.c` | The ñ key continues the row of notes. |
| `src/goattrk2.c`, `src/gsong.c`, `src/gskin.m` (saving) | File › “Save” (Cmd+S) writes over the project's file; “Save As…” (Cmd+Shift+S) asks for a name. When quitting or opening another project with unsaved changes, it asks “Save / Don't Save / Cancel”. |
| `src/gplay.c` | Playback stops by itself when all three channels end in a silent pattern that repeats itself (it may carry commands 800, 900 and A00, which stop the tables), with no click on stopping. |
| `src/gsong.c` | Saves and reads the project's settings block. |
| `src/greloc.c`, `src/gt2reloc.c` | gt2reloc respects its options and the project's settings; player with a safe write order; free tempo through the CIA; translatable texts; fixes to options `-I` and `-J`. |
| `src/gsid.cpp`, `src/gsid.h` | SID write order free of the “ADSR bug” by default (`CABRITA_ORDEN_CLASICO=1` goes back to the original). |
| `src/gsound.c`, `src/bme/bme_snd.c`, `src/bme/bme_snd.h` | The editor calls the player at the same rate as the exported .sid. |
| `src/bme/bme_gfx.c` | 32-bit color depth for the new interface. |
| `src/makefile`, `src/makefile.common`, `src/goattrk2.seq` | Build the new files and `cabrita-sid`; pack the two-SID players. |
| `src/gcommon.h`, `src/gsong.c`, `src/gsong.h`, `src/gplay.c`, `src/gorder.c`, `src/gpattern.c`, `src/gskin.m`, `src/gverif.c` | Six voices (see above). |
| `src/gcommon.h`, `src/gsong.c`, `src/gplay.c`, `src/greloc.c`, `src/player.s`, `src/player2.s`, `src/altplayer.s`, `src/altplayer2.s` | Up to 127 instruments (see above). |
| `src/gverif.c`, `src/gverif.h`, `src/cabrita-sid.cpp`, `src/gt2reloc.c`, `src/gcabrita.c`, `src/gcabrita.h`, `src/gdisplay.c`, `src/gdisplay.h`, `src/gskin.m`, `src/goattrk2.c` | Check Project: late attacks in the grid and filter wrap-around (see above). |
| `src/resid-fp/sidfp.cpp`, `src/gsid.cpp`, `src/goattrk2.c`, `src/gskin.m`, `src/gskin.h`, `src/gconsole.c`, `src/makefile` | Audio performance on Apple Silicon (see above). |
| `src/cabrita-sid.cpp`, `src/gsid.cpp`, `src/gsid.h`, `src/gsound.c`, `src/gdisplay.c`, `src/goattrk2.c`, `src/gskin.m`, `src/makefile.common` | reSIDfp emulation engine (see above). |
| `src/goattrk2.c`, `src/bme/bme_snd.c` | Audio latency (see above). |
| `src/gfile.c`, `src/goattrk2.c`, `src/goattrk2.h`, `src/greloc.c`, `src/gsound.c`, `src/gsound.h`, `src/gt2reloc.c` | Removal of inherited code (see above). |
| `src/makefile.common`, `src/gsong.c` | Building: stale objects (see above). |
| `src/gplay.c`, `src/gplay.h`, `src/gdisplay.c`, `src/goattrk2.c`, `src/goattrk2.h`, `src/gpattern.c`, `src/gskin.m`, `src/ghelp.c` | Mute and solo buttons in each channel's title, with 3 and with 6 voices: “C1  M  S  00”, pills drawn like those of the top bar (FV, NTSC, 8580…). See “Mute and solo” above for how they behave. The pattern number is still changed by clicking. Shift+1 to 6 also mutes voices 4 to 6 from the keyboard. For testing without windows: `CABRITA_PROBAR_MUTE` and `CABRITA_PROBAR_MUTE_LUEGO`. |
| `src/gsong.c`, `src/gsong.h`, `src/goattrk2.c`, `src/gconsole.c`, `src/gconsole.h`, `src/gskin.m`, `src/gskin.h`, `src/makefile.common` | Safe saving and recovery copy (see above). |
| `src/gfile.h`, `src/gfile.c`, `src/goattrk2.c`, `src/goattrk2.h`, `src/gt2reloc.c`, `src/gdisplay.c`, `src/gskin.m` | Long names and paths (see above). |

## Outside `goattracker2/`

- `empaquetar-app.sh`: builds `Cabrita.app` (SDL libraries inside, document types, languages, signature).
- `empaquetar-dmg.sh`: builds the `.dmg` installer with the app and the source code.
- `preparar-fuente.sh`: builds the source code folder and its `.tar.gz`.
- `compilar-sdl.sh`: builds the SDL libraries for macOS 11 or later.
- `recursos/`: icon (`cabrita.svg`, `cabrita.icns`) and licence notice (`AVISO.txt`).
- `herramientas/`: measuring tools (`gt2wav.c`, `espectro.c`, `altura.c`) and `svg2icns.swift`. `gt2wav` records
  six-voice projects in stereo.
