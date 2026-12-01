# Vendored third-party code and fonts

Copied unmodified from the upstream commits below. `sh third_party/verify.sh`
checks them against their SHA-256 sums.

| File | Upstream | Commit | Version | License |
|------|----------|--------|---------|---------|
| `stb_image.h` | [nothings/stb](https://github.com/nothings/stb) | `9600522de53973336fa033a289858a4354cbb04c` | 2.32 | Public domain or MIT |
| `stb_truetype.h` | [nothings/stb](https://github.com/nothings/stb) | `9600522de53973336fa033a289858a4354cbb04c` | 1.28 | Public domain or MIT |
| `../data/font_regular.ttf` | [notofonts/notofonts.github.io](https://github.com/notofonts/notofonts.github.io) (`fonts/NotoSans/hinted/ttf/NotoSans-Regular.ttf`) | `cfa91e36c7240b622fa7fcd3a90eeff15e28ae1c` | Noto Sans | SIL OFL 1.1 |
| `../data/font_bold.ttf` | [notofonts/notofonts.github.io](https://github.com/notofonts/notofonts.github.io) (`fonts/NotoSans/hinted/ttf/NotoSans-Bold.ttf`) | `cfa91e36c7240b622fa7fcd3a90eeff15e28ae1c` | Noto Sans | SIL OFL 1.1 |
| `NotoSans-OFL.txt` | [notofonts/latin-greek-cyrillic](https://github.com/notofonts/latin-greek-cyrillic) (`OFL.txt`) | `ffaec0a756877220dbf718ce08b8479a0be82479` | - | - |

The fonts are renamed so that the build can embed them; they are otherwise
unchanged.

## Libraries linked into the .nro

| Library | Where from | License |
|---------|------------|---------|
| OunceVK (Mesa's NVK and Zink: EGL and OpenGL ES) | ounce-devkit 20261127 | MIT (`Mesa-MIT.txt`, `Mesa-license.rst`) |
| zlib (inside OunceVK) | ounce-devkit 20261127 | zlib (`zlib-LICENSE.txt`) |
| libounce (libnx fork) | ounce-devkit 20261127 | ISC (`libounce-ISC.txt`, `libnx-ISC.txt`) |

The interface shared with KaiPlayer and KaiRadio (also MIT, by Mizuiro) is
copied from KaiRadio.
