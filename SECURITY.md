# Security policy

## Supported versions

Only the [latest release](https://github.com/mizuiroame/kaijam/releases/latest)
gets security fixes. Please check that a problem still happens with it before
reporting.

## Reporting a vulnerability

Please don't open a public issue for a security problem. Report it privately
instead: on this repository's **Security** tab, choose **Report a
vulnerability**. Say which version you used, what you did and what happened,
and, if you can, attach the file that shows it (a settings file, a language
file, a background picture).

KaiJam is a hobby project kept by one person. Reports are read and answered as
time allows; once a fix is released, the report can be made public, and you're
credited in the release notes unless you'd rather not be.

## Scope

In scope: KaiJam's own code and how it uses its libraries. For instance, a file
on the SD card that can crash KaiJam or make it run code or write files
outside its folder, or any way the microphone is open, or its sound kept, when
it shouldn't be.

Also in scope: the update check, for instance an answer that could make KaiJam
download from another address, or replace any file but its own NRO.

Out of scope: kaiHEN, the console's system software, GitHub itself, and bugs
that belong to a bundled library alone (please report those upstream too).

## The microphone

- It's **open only in the Tuner tab**, after a notice you accept the first
  time, and after a third of a second there. Leaving the tab, opening a menu
  or leaving KaiJam closes it. A red dot and *Microphone on* show while it is.
- **With HOME** (or the console asleep) the console pauses KaiJam, so KaiJam
  can't close the microphone at that moment: it closes it as soon as it runs
  again, and throws away what it had.
- Its sound stays in memory, in a ring of 1.4 seconds that is written over, and
  is wiped when it closes. **Nothing is saved or sent.** A check in the tests
  (`tests/checks.sh`) fails if the code that sound goes through opens a file or a
  connection, or if the update check's code includes the microphone's.
- What's kept on screen are numbers: the note, its frequency and its level, and
  in **Settings > About > Diagnostics**, how long it was open and its errors.

## What else KaiJam reads and writes

- **The network: one request, at most once a day.** When KaiJam starts, if a
  day has passed since it last asked (and *Look for new versions* in
  Settings > About is on, as it is at first), it asks GitHub's API for KaiJam's
  latest release: one HTTPS GET to
  `api.github.com/repos/mizuiroame/kaijam/releases/latest`, with KaiJam's
  version in the User-Agent and nothing else about you or your console. A on
  **New version** asks again. The certificate is checked, and only https is
  followed. **Nothing else leaves the console**: no statistics, no sound, no
  settings. The network isn't started at all until that check (or A) needs it.
- **Installing a new version** happens only when you press A on *New version*
  and KaiJam runs as `KaiJam.nro` in `sdmc:/switch/`: it downloads that
  release's `KaiJam.nro` from GitHub (only an address of the form
  `github.com/mizuiroame/kaijam/releases/download/<version>/KaiJam.nro` is
  accepted), checks its size and the SHA-256 GitHub gives for it, and only then
  puts it in place of **its own NRO, never another file**. Installed from
  Brewstore, KaiJam only says a new version is out: Brewstore updates it. The
  releases aren't signed: the check trusts GitHub.
- It writes only in its own folder: `settings.txt`, an empty `lang` folder for
  translations, and `error.txt` if it can't start; and, when you install a new
  version, its own `KaiJam.nro` (with `KaiJam.nro.new` while it downloads).
- It reads `settings.txt`, translations and background pictures from there. Each
  value is kept within its range, a file name can't leave the folder, a
  translation can't change what a text prints, and pictures have a size limit.
  The tests run with the address, undefined-behavior and thread sanitizers.
