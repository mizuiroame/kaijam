# Legal notice and licenses

[Back to the README](../README.md)

## Legal notice

- **Independent project.** KaiJam is not affiliated with, endorsed by or
  sponsored by Nintendo Co., Ltd. or its subsidiaries, or by any maker of
  instruments.
- **Trademarks.** "Nintendo", "Nintendo Switch" and "Switch 2" are trademarks
  of their owners. They are used here only to say which hardware this program
  works with. Instruments are named only by their kind.
- **No Nintendo material.** This repository and its releases contain no
  Nintendo code, SDK, firmware, cryptographic keys, games, or graphics or audio
  assets. KaiJam is built only with open-source tools and libraries.
- **Sounds.** Every click, tone, piano and drum sound is made by KaiJam's own
  code. It has no recordings, samples or SoundFonts. MIDI files are played
  with these same instruments; KaiJam includes no MIDI files, and the ones you
  play are yours.
- **MIDI.** "MIDI" names the file format only (Standard MIDI Files); KaiJam
  isn't certified by or connected to The MIDI Association. The General MIDI
  list of instrument families and drum notes is followed so files sound as
  their authors meant.
- **The microphone.** KaiJam listens only in the Tuner, after asking, and
  doesn't save or send any sound. See [Security](../SECURITY.md#the-microphone).
- **The network.** KaiJam's only connection is to GitHub, at most once a day,
  to ask for its latest version (and, if you install it, to download it). It
  sends nothing about you. See [Security](../SECURITY.md#what-else-kaijam-reads-and-writes).
- **User responsibility.** Running homebrew (kaiHEN) can put your console at
  risk, can affect its warranty and can go against the manufacturer's terms of
  service. You do it at your own risk.
- **No warranty.** The software is provided "as is", without warranty of any
  kind. See [LICENSE](../LICENSE).

This notice is not legal advice.

## Licenses

KaiJam is released under the [MIT License](../LICENSE). The interface it
shares with KaiPlayer, KaiRadio and KaiVideo comes from them (MIT, by the same
author), and so does the update check (as in KaiCards, by the same author;
KaiCards' own license doesn't apply to these parts, which are the author's
own and given here under MIT). Japanese, Chinese and Korean text is drawn with the console's own
fonts, which aren't part of KaiJam. Versions and sources are in
[third_party/VERSIONS.md](../third_party/VERSIONS.md).

| Part | What it does | License |
|------|--------------|---------|
| [stb](https://github.com/nothings/stb) | Images and fonts | Public domain or MIT |
| [OunceVK](https://github.com/ouncebrew/ouncevk) (Mesa) | Drawing on the GPU (EGL and OpenGL ES) | [MIT](../third_party/Mesa-MIT.txt) ([Mesa's notes](../third_party/Mesa-license.rst)) |
| [zlib](https://zlib.net/) | Compression, inside OunceVK and for curl | [zlib](../third_party/zlib-LICENSE.txt) |
| [curl](https://curl.se/) (libcurl) | The update check's HTTPS request | [curl](../third_party/curl-LICENSE.txt) |
| [cJSON](https://github.com/DaveGamble/cJSON) | Reading GitHub's answer | [MIT](../third_party/cJSON-LICENSE.txt) |
| libounce (libnx fork) | Switch 2 system library | ISC ([libounce](../third_party/libounce-ISC.txt), [libnx](../third_party/libnx-ISC.txt)) |
| Noto Sans | KaiJam's font | [OFL](../third_party/NotoSans-OFL.txt) |

The tuner's pitch detection is KaiJam's own code, after P. McLeod and
G. Wyvill, "A smarter way to find pitch" (2005). The MIDI file reader and
the instruments (two-operator FM, after J. Chowning's 1973 paper, and drums of
filtered noise and swept tones) are KaiJam's own code too, under MIT.
