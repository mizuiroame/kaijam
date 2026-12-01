# Building

[Back to the README](../README.md)

KaiJam is built in Docker, on top of the
[ounce-devkit](https://github.com/ouncebrew/ounce-devkit) image, 20261127 or
newer (its libounce reaches the microphone the way a Switch 2 game does):

```sh
docker build -t kaijam-devkit docker   # once, from ounce-devkit:20261127
.\build.ps1                            # KaiJam.nro
.\build.ps1 test                       # host tests, with sanitizers
.\build.ps1 preview                    # screenshots, and checks of every touch target
```

Without PowerShell, `make` in the image builds the `.nro`. In `tests`:

| Command | What it runs |
|---------|--------------|
| `make coverage` | The tests with the address and undefined-behavior sanitizers |
| `make tsan` | The threads together, with the thread sanitizer |
| `make accuracy` | The tuner on every instrument's strings, through a made-up microphone like the console's |
| `make weak` | How faint a string the tuner reads |
| `make levels` | The level of every note with every sound |
| `make -C preview` | Every screen, in `preview/build`, and its touch targets and buttons |
| `sh checks.sh` | The vendored files, the translation, and that the microphone's code writes nothing |

On every push and pull request, GitHub Actions runs `checks.sh`, the tests and
the preview in an image built from `tests/Dockerfile.host`
(`.github/workflows/tests.yml`).

`data/lang_es.txt` is the Spanish translation; its format is in
`source/lang.h`. `python tools/make_icon.py` draws the icon.
