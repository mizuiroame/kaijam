# KaiJam

A musician's app for **Switch 2** homebrew
([kaiHEN](https://github.com/ouncebrew/kaihen)), in the spirit of the other
Kai apps. Work in progress: nothing has been released.

- **Metronome**: 20 to 300 beats per minute, bars of 1 to 16 beats of any note (the tempo
  counts the bar's note), subdivisions, four accents for each beat, and
  the tempo by tapping. Each click is at its exact sample.
- **Tones**: reference tones for every note and for an instrument's strings
  (guitar, bass, ukulele, violin... and your own tuning), A4 from 415 to 466 Hz.
- **Tuner**, for **plucked strings**: the console's microphone takes held
  sounds away, so it reads the start of each note. A bow, a wind instrument, a
  held voice or a tuning fork may not be heard. The microphone is open only in
  that tab, and no sound is saved or sent.

Every control works with buttons and by touch. English and Spanish. Every
sound is made by KaiJam itself.

## Building

```sh
docker build -t kaijam-devkit docker   # once, from ounce-devkit:20261127
.\build.ps1                            # KaiJam.nro
.\build.ps1 test                       # host tests, with sanitizers
.\build.ps1 preview                    # screenshots, and checks of every touch target
python tools/lang_check.py data/lang_es.txt
```

`make -C tests accuracy` runs the tuner on every instrument's strings, through
a made-up microphone like the console's.

## License

[MIT](LICENSE). Third-party parts: [third_party/VERSIONS.md](third_party/VERSIONS.md).
Not affiliated with Nintendo or any maker of instruments. The software comes
without warranty; running homebrew is at your own risk.
