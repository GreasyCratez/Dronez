# GreasyCratez Dronez 0.1.2

![Dronez](docs/screenshots/dronez.png)

Standalone instrument • own skin • standard MIDI

A drone machine you can play like a weather system. Press a key, let go, and it lives by itself. Four stations of two reeds,
tuned in pure ratios, and a Weather section that keeps pitch, level and colour on the move.

Our own design and our own code. No samples: all sound is worked out while you play. In the spirit of hand-played drone boxes,
subharmonic machines and drone lutes; it copies none of them.

## Status (honest)

- **Tested on an MPC Key 61 (MPC OS 3.11.0.12).** The figures below were measured on a PC (2026-12-23).
- Tuning: the 29 ratios within 0.5 cent; the pitch of the ten kinds within 1 cent, except String (up to 8 cents at A2) and Wind
  (noise, within 4 cents measured over long takes). Beat set in Hz is the beat heard (0.5, 2 and 7 Hz at three pitches).
- Aliasing with one station modulating another at full: -83 to -52 dB off the harmonics (C3, C5). The **whole ring at full** turns into
  noise by design (a chaotic loop), so aliasing cannot be separated there.
- Cross, Feed, Repeats, Haze, Resonance and Drive all at 100 % for a minute: bounded, DC under 0.002, Still ends it.
- Ten programs ran five minutes each: none grew by more than 2 dB or faded away, and all were still changing.
- Same Season, same result, sample for sample, whatever the block size.
- 64 programs levelled by measurement: 57 near -17 dB RMS; the seven with hard struck or plucked starts are -20 to -23 dB, held down
  so their peaks stay under 0.9.
- CPU on the PC: about 2 to 4 % of one core, up to about 6 % with four Under or Endless stations. The MPC's processor is several times slower;
  no hardware figure is claimed.
- Does not run on the MPC Sample (that one takes effects only). No MPE, no BENT page, no own layout for the MPC desktop software.

## How to play it

1. It is silent until you press a key. With **Hold** on (the default) the key starts it; letting go changes nothing. The same key again lets
   it die over Fall. Another key moves the drone there (Glide).
2. **STILL** fades everything out, floors and tails too. All-notes-off and all-sound-off do the same.
3. **Tap a tube** to shut or open its station. The two filaments show the two reeds: how loud, and how fast they beat.
4. **The weather glass**: across = Wander, up = more Cross (or Feed: GLASS UP on KEYS). The needle and mist are the slow chaos at work.
5. **Pressure** (channel or poly aftertouch) swells level, colour and the wheel's buzz. **Mod wheel**: Feed, Cross, Colour, Tide, Haze or Filter.

## Pages

| Key | Page | What is on it |
|---|---|---|
| 1 | **PLAY** / **TUNE** | The four tubes, weather glass, STILL, HOLD; Root, Ratio Set, Rise, Fall, Drift, Cross, Colour, Haze. TUNE: Source, Ratio, Octave, Beat per station |
| 2 | **REEDS** / **CROSS** | Colour, Level, Drift, Floor per station. FM into each, Cross, Feed, Routing; Buzz, Pluck, Strikes, Stair, Spread, Under, Focus, Bellows |
| 3 | **WEATHER** | Season, Drift, Tide, Wander, Gather, Pace, Cross Talk, Swell |
| 4 | **FILTER** / **DELAY** | Filter pair (Low, Band, Twin), sweep, throat. Two bending cross-fed lines; Drive, Fold, Rust, Top |
| 5 | **SPACE** | Hall, Haze with FREEZE, Volume, Width, Low Cut, Tone |
| 6 | **KEYS** | Keys (Root, Chord, Stations), Glide, Bend, Hold, Velocity, Wheel, Glass Up, Still |

**Sources**: Reed (triangle to square), Hum (two warm saws), Pipe (narrow pulse with fixed peaks), String (plucked, with a buzzing
bridge, four plucks a cycle), Wheel (bowed saw; a buzz wakes past Buzz 35 % or with pressure), Bowl (eight long modes, struck by
chance), Wind (noise through two bands), Swarm (seven detuned), Endless (octaves that only rise or only fall), Under (undertones /1 to /8).

**Floor** is how loud a station stays after it has been let go. It is only heard after a first key.

## Install

Copy `GreasyCratez - VST - Dronez` into a folder called `VST2 Plugins` on a drive of the MPC. Needs MPC OS 3.10.1 or later, with
Preferences → Enhancements (Beta) → Enable Enhancements and External Plugin Support on.

## Build

`python tools/build_all.py` (parameters, programs, tests, skin, all targets). The plates come from Blender: `python tools/panel_paint.py`,
then `blender -b -P tools/render_plates.py -- --all`.

## Changes

- **0.1.2**: factory preset volumes evened out, so this plugin matches the other GreasyCratez instruments. Saved projects keep their volume. Tested on the MPC Key 61 (MPC OS 3.11.0.12).
- **0.1.1** (2026-12-28): switching presets quickly is much lighter on the MPC. A pick no longer clears the long sound memories in one go, and only the knobs that changed are sent to the screen, once you stop on a preset. The sound, the parameters and the presets are the same.
- **0.1.0** (2026-12-23): first public release.

## Contact

Found a bug? Open an issue here with the plugin version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf) ·
[Reddit u/GreasyCratez](https://www.reddit.com/user/GreasyCratez/),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez) and [mpcplug.com](https://mpcplug.com).
The plugins are free. [Leave a tip](https://ko-fi.com/greazy).

## Licence

MIT, Copyright (c) 2026 GreasyCratez. Fonts: Barlow Semi Condensed and Titillium Web (SIL Open Font License, see
`tools/fonts/`).
