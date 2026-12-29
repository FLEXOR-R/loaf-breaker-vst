<p align="center">
<picture>
<source media="(prefers-color-scheme: light)" srcset="https://raw.githubusercontent.com/FLEXOR-R/loaf-breaker/loaf/docs/img/banner-light.png">
<img src="https://raw.githubusercontent.com/FLEXOR-R/loaf-breaker/loaf/docs/img/banner.png" alt="LOAF BREAKER" width="340">
</picture>
</p>

<h1 align="center">LOAF BREAKER VST</h1>
<p align="center"><b>The FM-1's firmware in your DAW: hardcore kicks and breakbeats, with a big screen for everything.</b><br>HARDCORE - GABBER - BREAKCORE - TERROR - SPEEDCORE</p>

<p align="center">
<a href="../../releases/latest"><b>Download (Windows, Mac)</b></a> ·
<a href="https://flexor-r.github.io/loaf-breaker/vst/"><b>VST page</b></a> ·
<a href="https://github.com/FLEXOR-R/loaf-breaker">LOAF BREAKER for FM-1</a> ·
<a href="https://flexor-r.github.io/loaf-breaker/">Site</a> ·
<a href="https://flexor-r.github.io/loaf-breaker/manual/">Manual</a>
</p>

<p align="center"><img src="https://flexor-r.github.io/loaf-breaker/vst/sequencer.png" alt="The sequencer" width="900"></p>

> **On LOAF BREAKER 1.0 since 0.9.138**: the new kick engine and the FM-1's new menus. Free. VST3 and Standalone on
> Windows; VST3, AU and Standalone on a Mac (Apple Silicon and Intel). Keep a backup of what matters.

LOAF BREAKER is FLEXOR's firmware for the M-VAVE FM-1. This plugin is not a remake: the firmware itself
([`firmware/`](https://github.com/FLEXOR-R/loaf-breaker), as a submodule) runs inside it, built for the PC. The same
kicks, breaks and effects as the machine, the very same code, so what you build sounds the same on both. In Ableton,
FL Studio, Logic, Bitwig or on its own.

## What you do with it

| Shape your kick | Program the beat | Build the set |
|---|---|---|
| <img src="https://flexor-r.github.io/loaf-breaker/vst/dist.jpg" width="280"> | <img src="https://flexor-r.github.io/loaf-breaker/vst/sequencer.png" width="280"> | <img src="https://flexor-r.github.io/loaf-breaker/vst/song.jpg" width="280"> |
| The kick drawn big as you turn it, every setting of a page on screen at once. Twenty kicks in the project, a library on your disk. | The break's 32 steps with their own waveforms, the kick's 64, the snare, hat and clap: click or paint, each step's hits, chance and nudge. | Your patterns on eight tracks like in a DAW: stretch them, drop builds and drops between them, play the track. Or play it all live from the pads. |

## Sound design: the whole kick engine, laid out

<img src="https://flexor-r.github.io/loaf-breaker/vst/dist.jpg" alt="KICK › DIST" width="900">

Each tab of the FM-1's KICK menu as one page: PRESET, ATTACK, BODY, TAIL, DIST, EQ, FX.

- **SOUND and MAKE**: 12 SUB, 7 PUNCH and 5 HIT to build from; or a BASE pushed through a DIRT, twelve of each, and dice
- **DIST**: DRIVE and its four tables of nine curves, DISTO, SCREAM, HARMONICS, WRECK, XSUB (the sub kept clean under it all)
- **EQ**: the PRE EQ into the distortion, the MID EQ inside it, the KICK EQ after it; as curves you drag in the X window
- Twenty kicks to start from, 909 to DOOMCORE and nine made of a BASE and a DIRT; four layers (SUB, PUNCH, GRIT, HIT) and TOK
- **The drums**: snare, hat and clap, each with its LAB (SNARE LAB, HAT LAB, CLAP LAB) to build your own

| EQ | Drums |
|---|---|
| <img src="https://flexor-r.github.io/loaf-breaker/vst/eq.jpg" width="440"> | <img src="https://flexor-r.github.io/loaf-breaker/vst/drums.jpg" width="440"> |

## Breaks: 134 breakbeats in CD quality

<img src="https://flexor-r.github.io/loaf-breaker/vst/breaks.jpg" alt="Breaks" width="900">

- The whole library at 44.1 kHz, 16-bit, on an even grid (the FM-1 holds six, compressed)
- Click the break's name: every break by category, FLEXOR's own, the Amen packs, the classics, yours
- A playlist in your order, saved with the project: `<` and `>` under the break's name
- The break always drawn with its slices; a click plays one. Waveforms RGB, SERATO, 3 BAND, BLUE or the FM-1's
- **CHAOS**, **SHRED** and **BRK SEQ** (a sequencer of the break's own kick, snare and hat slices) to make it yours

## Locked to your DAW

<img src="https://flexor-r.github.io/loaf-breaker/vst/master.jpg" alt="The master" width="900">

- Follows your DAW's tempo and transport at once, playing or stopped; a bounce faster than real time stays in time
- **DAW mode**: it plays only when a MIDI clip plays, the rest of the time it waits in time
- **Three more outputs**: KICK, DRUMS and BREAK on their own mixer channels
- **Eight macros**, automatable, each on a knob function of your choice
- Drag a pattern into your DAW as a MIDI clip; presets of the whole plugin
- LUFS and true peak meters on the master, its waveform in the header or in a window of its own
- MIDI in: notes 48-63 the slices, 36 / 38 / 42 / 39 the kick, snare, hat and clap
- **MIDI out: what you play, recorded by your DAW**: the slices you play (white keys, from the window, the computer
  keyboard or your FM-1) come out as notes 48-63, the black keys as notes 64-74 (held as long as the key; played
  back in, they press the key again: a roll, an ARP, KIL ...), the drums you hit by hand (KCK SNR HAT CLP, a REC drum lane) as 36 /
  38 / 42 / 46 / 39 on channel 10; the sequencer's own hits stay inside. In Ableton: a new MIDI track, MIDI From the
  LOAF BREAKER track (then "LOAF BREAKER"), Monitor Off, arm it and record; to play the clip back, set that track's
  MIDI To the LOAF BREAKER track

## Your FM-1 and the plugin, together

<img src="https://flexor-r.github.io/loaf-breaker/vst/manager.png" alt="The manager" width="900">

- **The manager**: read your FM-1 over USB, hear its kicks, send or take kicks, patterns and tracks one by one, the
  rest of the machine left as it was
- A kick library on your computer: named, filed in folders, heard before it goes anywhere
- **Play the plugin with your FM-1**: its keys, knobs and buttons drive the VST, its lights follow it
- The FM-1's own screen in a corner, or in a window of its own
- **Both up to date**: an FM-1 on 1.0 wants the plugin 0.9.138 or newer (0.9.136 loses what a kick has of the new engine)

## And also

| LIVE | EFFECTS |
|---|---|
| <img src="https://flexor-r.github.io/loaf-breaker/vst/live.jpg" width="440"> | <img src="https://flexor-r.github.io/loaf-breaker/vst/effects.jpg" width="440"> |

- **Skins**: LOAF LORD's black and bone, BLOOD, TOXIC, ICE, RUST, PAPER, the FM-1's 24, or your own
- **Any screen**: any window size, full screen or borderless
- **Keyboard first**: every action a key, remappable. SPACE play, F1-F8 the pages, TAB the tabs, arrows and ENTER in
  the sequencer, CTRL+S save, CTRL+Z undo, CTRL+B the breaks, CTRL+G the manager, F9 the FM-1's screen

## Install

From [Releases](../../releases/latest); the plugin has numbers of its own, each release's title says which of the FM-1's
firmwares is inside.

- **Windows 10 and 11**: `LOAF-BREAKER-VST-…-Windows-Setup.exe`. The plugin (VST3), and the program that runs without a
  DAW if you want it; for everybody on the PC, or only for you without an administrator (some DAWs don't look there).
- **Mac**, macOS 11 or later, Apple Silicon and Intel: `LOAF-BREAKER-VST-…-Mac.pkg`. VST3, AU and the program without a
  DAW, for everybody on the Mac or only for you.
- Then scan your plugins again and load **LOAF BREAKER** (by FLEXOR) on a MIDI track.

An update takes the older one's place, one copied by hand too. To take it off: Windows' list of apps, or the uninstaller in
Applications › LOAF BREAKER on a Mac. Your kicks, presets, projects and settings are never touched.

**It is free and not signed**, so your system asks the first time. Windows: *More info*, then *Run anyway* (Smart App
Control, on some Windows 11 PCs, doesn't let it through). macOS: it refuses; open *System Settings › Privacy & Security*,
scroll down, *Open Anyway*. `SHA256SUMS.txt` is there to check a file.

By hand: the `.zip` files, their README.txt says where each thing goes.

## Credits

LOAF BREAKER by FLEXOR, after [CHOPPAH](https://github.com/profikid/fm1-break-choppah) (Laurens Profittlich), on
fm1-base (Charles Vestal), MPL-2.0. The plugin uses [JUCE](https://juce.com). Barlow Condensed (OFL). Every
licence in full: [dist/THIRD-PARTY.txt](dist/THIRD-PARTY.txt), in every package too.
