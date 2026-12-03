# KaiJam

An **open-source musician's app** for **Switch 2** running
[kaiHEN](https://github.com/ouncebrew/kaihen): a **metronome**, **reference
tones** and a **tuner for plucked strings** that listens with the console's
microphone. A sibling of [KaiPlayer](https://github.com/mizuiroame/kaiplayer),
with nothing else to install.

| Metronome | Tones | Tuner |
|-----------|-------|-------|
| ![Metronome](docs/screenshots/metronome.png) | ![Tones](docs/screenshots/tones.png) | ![Tuner](docs/screenshots/tuner.png) |

| Any time signature | Your own tuning | Settings |
|--------------------|-----------------|----------|
| ![A bar of 7/8](docs/screenshots/signature.png) | ![My tuning](docs/screenshots/my_tuning.png) | ![Settings](docs/screenshots/settings.png) |

| Polyrhythms | Saved setups | A drone chord |
|-------------|--------------|---------------|
| ![Polyrhythm 4:3](docs/screenshots/polyrhythm.png) | ![Saved setups](docs/screenshots/setups.png) | ![A major chord](docs/screenshots/drone.png) |

> KaiJam is an independent project. It is not affiliated with, endorsed by or
> sponsored by Nintendo or any maker of instruments. See the
> [legal notice](docs/legal.md).

## What it can do

- **Metronome** from 20 to 300 beats per minute. Every click starts at its
  exact sample, so the tempo doesn't drift. **Time signatures** of 1 to 16
  beats over 1, 2, 4, 8 or 16 (the tempo counts the note below the line), four
  degrees of **accent** for each beat, beats split in 2, 3 or 4,
  **polyrhythms** against the bar (3:2, 4:3, 5:4...), and the tempo by
  **tapping**. The note the tempo counts is drawn next to it (♩ = 120).
  **Compound bars** (6/8, 9/8, 12/8...) can count dotted notes instead:
  6/8 at ♩. = 60 plays two pulses a bar, each in three eighths, and the taps
  and the speed trainer count the same note. The light can wait for a TV or
  Bluetooth headphones.
- **Saved setups**: the tempo, the time signature, its accents, the
  subdivision and the note counted under a name, up to 24, in the order of a set list (+ menu).
- **Tones** for every note from C1 to C8, and for the strings of guitars,
  basses, ukulele, violin, viola, cello, mandolin, banjo and **a tuning of your
  own**. A4 from 415 to 466 Hz. *Automatic* gives low notes the harmonics a
  small speaker needs; *Pure*, *Soft*, *Full* and *Tuning fork* too. A
  **drone** of the note alone, with its fifth, or a major or minor chord.
- **Tuner** for plucked strings (**work in progress**): the note, how many
  cents off it is and which way to turn. It reads the start of each note and
  keeps it on screen. [What it can't hear](#known-limitations)
- **Piano** of two octaves and **Pads** of 16 drums, played with several
  fingers at once (a finger can slide along the keys), or with the buttons.
  Six piano sounds, a sustain pedal, an acoustic and an electronic kit, and a
  **Lowest** latency (Settings > Sound) for them.
- **MIDI files** from the card (`.mid`, `.midi`, `.kar`): play, pause, a bar
  to jump anywhere, 10 seconds back and on, tempo from 25% to 200%, repeat,
  and each channel silenced or heard. They play on while you use the other
  tabs, so you can play along on the Piano or the Pads.
- **Private**: the microphone is open only in the Tuner, with a light while it
  is. No sound is saved or sent. The only use of the network is asking GitHub
  for the latest version, at most once a day (it can be turned off).
  [More](SECURITY.md#the-microphone)
- **Every sound is made by KaiJam itself**: no recordings or samples. MIDI
  files play with KaiJam's own instruments (no SoundFont is needed).
- **Practice**: the tempo's marking (*Andante*, *Allegro*...) under it, and
  while it plays, the bar it's in and the time since you started. A **speed
  trainer** that raises the tempo every few bars up to the one you choose,
  **silent bars** to keep the time alone, and a **count-in** bar before the
  metronome or a tone (Settings > Practice).
- **Touch and buttons** for every control. In English, Español, Deutsch,
  Français, Italiano, Português, 日本語, 한국어 and 简体中文 (Settings > Display >
  Language).
- **Updates**: once a day it asks GitHub whether there's a newer KaiJam. Run
  from `sdmc:/switch/`, Settings > About > **New version** installs it (checked
  against GitHub's SHA-256); installed from Brewstore, Brewstore updates it.

## Install

You need a Switch 2 with **kaiHEN** running (launch a game while holding
**R** to open hbmenu), and OunceShell's FTP server with an FTP client such as
[FileZilla](https://filezilla-project.org/) on a PC on the same Wi-Fi.

> **Don't take the microSD card out while kaiHEN is running.** Removing it
> means restarting the console, and kaiHEN has to be started again after
> that.

1. Download `KaiJam.nro` from the latest release on the
   **[Releases](../../releases)** page.
2. In hbmenu, open **OunceShell** and start its FTP server. It shows the
   console's address and port.
3. Connect to it from your PC, make a `kaijam` folder inside the `switch`
   folder and copy `KaiJam.nro` into it, so it is
   `sdmc:/switch/kaijam/KaiJam.nro`.
4. Open hbmenu and select **KaiJam**.

Settings are kept in `sdmc:/switch/kaijam/config/`. MIDI files go in
`sdmc:/switch/kaijam/config/midi/` (KaiJam makes the folder the first time the
MIDI tab opens). Give them plain names (A-Z, 0-9): the console hides names with
accents or other letters.

## Controls

A ring marks one control. **Left** and **right** change it; **up** and
**down** go to the next one. Everything can be touched too.

| Button | Metronome | Tones | Tuner | Piano | Pads | MIDI |
|--------|-----------|-------|-------|-------|------|------|
| **A** | Start, stop (on the beats: how loud) | Play, stop | Freeze the reading | Play the key (held) | Hit the pad | Play, pause (on a channel: silence it) |
| **X** | Time signature, and back to the tempo | Instrument | Instrument | Sound | Kit | Repeat |
| **Y** | Tap the tempo | Sound | | Sustain pedal | | From the start |
| **L** / **R** | 10 beats per minute less, more | A4 | | Octave down, up | | 10 seconds back, on |
| **B** | Back to the tempo | Back to the note | | | | Back to the files |
| **−** | Start, stop | Metronome | Metronome | Metronome | Metronome | Metronome |
| **ZL** / **ZR** | Tabs | Tabs | Tabs | Tabs | Tabs | Tabs |
| **+** | Menu | Menu | Menu | Menu | Menu | Menu |

Drag the tempo left or right to change it, and tap a beat to change its accent.
The right stick moves like the d-pad.

## Known limitations

- **The Tuner is a work in progress.** The console cleans the microphone's
  sound for voice chat, and no known call turns that off. After the first
  pluck it silences a string plucked again and again (measured: nothing of it
  reaches the app) until it hears a voice: say a word, and the next pluck is
  heard. It takes held sounds away too: a bow, a wind instrument, a held voice
  or a tuning fork may not be read.
- The lowest strings come in faint. Choose the string instead of *Auto*, and
  play near the console. Notes under 35 Hz aren't read.
- **The console's speaker hardly gives notes under about 100 Hz** with a pure
  sound, and may give those up to 450 Hz faintly. *Automatic*, or headphones.
- Bluetooth headphones and TVs sound late. Set **Delay of the beat's light**.
- The Piano and the Pads sound some milliseconds after the touch: the screen,
  the sound buffers and the speaker each take theirs. Settings > About >
  Diagnostics shows KaiJam's own part. If **Lowest** latency cuts the sound,
  use **Low**.
- A touch has no strength: every key and pad plays equally loud.
- MIDI files play with KaiJam's own synthesized instruments, which sound
  simpler than a SoundFont. Files over 4 MB aren't opened.
- With HOME pressed the console pauses KaiJam, which closes the microphone when
  it comes back.
- Japanese, Korean and Chinese are drawn with the console's own fonts.

## Documentation

- [Building](docs/building.md)
- [Security and privacy](SECURITY.md)
- [Legal notice and licenses](docs/legal.md)

## License

KaiJam is released under the [MIT License](LICENSE). Copyright (c) 2026
Mizuiro. It uses stb, cJSON, curl, Mesa, zlib, libounce and the Noto Sans font; the full
list is in [docs/legal.md](docs/legal.md#licenses).
