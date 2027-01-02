# Publishing

This repository is prepared and audited locally. Creating the GitHub repository
and the first `push` need the maintainer's own account and are done by hand.

## Before the first push

1. Work from a fresh clone of the local repository, never from a folder that
   holds `roms/`, `generated/`, `build/` or `custom_audio/` files.
2. Commit only with the public identity: the GitHub `noreply` address of the
   account that pushes (Settings > Emails > "Keep my email addresses private"
   and "Block command line pushes that expose my email"):

   ```powershell
   git config user.name "TriUnit Recomp contributors"
   git config user.email "<id>+<login>@users.noreply.github.com"
   ```

   If a commit was made with another address, rewrite it before pushing:
   `git rebase --root --exec "git commit --amend --no-edit --reset-author"`.
3. Check the history:

   ```powershell
   python tools/publish/audit.py --all-objects
   git log --format="%an <%ae>%n%cn <%ce>" | sort -u
   ```

   The audit must report 0 findings and the log must show only the `noreply`
   identity.
4. Install the commit hook in every clone used for work:
   `python tools/publish/install_hooks.py`.

## First push

1. Create an empty **private** repository `triunit-recomp` (no README, licence
   or `.gitignore` from GitHub).
2. Enable private vulnerability reporting (Settings > Security), the channel
   `SECURITY.md` names.
3. Push `main`, wait for the `publication-audit` workflow to pass and review
   the tree on GitHub: no ROM, generated C++, CMOS seed, capture, music or art
   file, and no game mark outside `native/launcher/launcher_legal.hpp`,
   `README.md`, `DISCLAIMER.md` and `THIRD_PARTY_NOTICES.md`.
4. Only then make the repository public.

## Releases

A release contains only the setup, the launcher and the tools: the repository
tree, `TriUnit Setup.cmd` and a prebuilt launcher, `triunit.exe` on Windows and
`triunit` on Linux and macOS (built from the tagged tree with
`python tools/launcher/build.py`; it holds no game code). It never
contains generated code, a game executable, a launcher package
(`build/native/…/product`), a CMOS seed, ROM data, captures or music. The
game's C++ is always generated, compiled and installed on the user's machine by
`tools/setup/setup.py`, which the app runs.

Each system has its own asset, made on that system by
`python tools/publish/package.py <tag> <out_dir> --ref <tag>` (it prints the
asset's path and SHA-256):

| System | Asset | Contents |
|--------|-------|----------|
| Windows | `TriUnit-Recomp-<tag>-Windows-x64.zip` | The tree (`git archive`) and `triunit.exe` |
| Linux | `TriUnit-Recomp-<tag>-Linux-x64.tar.gz` | The tree, `triunit`, the static SDL3 the games are compiled against (`generated/tools/sdl3-<version>-linux/`) and the launcher shaders (`generated/tools/launcher-shaders/`) |
| macOS | `TriUnit-Recomp-<tag>-macOS-arm64.zip` | The same, with `triunit` universal (arm64 + x86_64) |

File modes are kept (`triunit` 0755) and every date is the commit's. The
`platforms` workflow (`.github/workflows/platforms.yml`) builds the Linux and
macOS assets on every push, named after the tag on a tag push, unpacks each as
a player gets it and starts it once without ROM files; download them from that
run and check their SHA-256 against its log. The published Windows zip is made
locally with MSYS2 g++. On a tag push (or by hand) the `Windows release candidate`
workflow (`.github/workflows/windows-release-candidate.yml`) also builds one, for
code signing later: it is unsigned and is not the published asset. It uses the
WinLibs g++ of `portable.ps1`, so its `triunit.exe` has other bytes than the local
one. The suite that needs the ROMs still runs on the PC, before the tag.
`.gitattributes` keeps `test_*.ps1` out of every asset (`export-ignore`):
in v0.53.0 VirusTotal's sandbox ran both `.ps1` files of the zip, and the test
compiles fake programs in Temp. `portable.ps1` still ships, so the Sigma rules about
PowerShell started from Temp are expected to stay; without arguments it must do
nothing. The antivirus detections are of `triunit.exe`, a separate matter.
`recomplauncher.json` sits at the top of every asset, next to the launcher (it
is in the tree). When a release changes what the setup produces
for players who already built (generators, acceptance digests, install
layout, or the game runtime: video, input, audio), raise `SETUP_VERSION` in
`tools/setup/setup.py`, `kSetupVersion` in `native/launcher/launcher_setup.hpp`
and the number in `prepare.done` in `recomplauncher.json` together (`tools/setup/test_setup.py`
checks they agree). The app then shows older builds as **Update**.
RecompLauncher runs setup on a release change. The launcher clears its receipt
before preparing and writes it only after every selected build succeeds.
Validate the manifest against [the current schema](https://recomplauncher.com/schema/recomplauncher.json)
before tagging. Match the PC catalog asset patterns above and upload only the
three complete packages. Keep the `saves` paths in
step with `tools/setup/install.py`. Its `config` entries are the per-game `launcher.ini` files and its
`settings` keys are the ones `Backend::readSettings` reads (Section/Key, values as
the launcher writes them): rename one there, rename it in the manifest too.

Before tagging, check that the Git archive holds no `roms/`, `generated/`,
`build/` or `logs/` files. Under `custom_audio/` ship only the tracked guides,
empty placeholders and the project's thunder effects pinned by path and SHA-256
in `tools/publish/allow.json`. Run `python tools/publish/audit.py` and require
zero findings.

The toolchain is not bundled: the setup records the identity (version and
SHA-256) of the compiler it used and compares the version with the validated
one of each system (`VALIDATED_CC` in `tools/setup/setup.py`: MSYS2 g++ 16.1.0
on Windows, g++ 13.3.0 on Linux, the CI's Apple clang 17.0.0 on macOS, never
run on a Mac). Bundling another compiler requires revalidating every route
first.

## Rights notices

1. A notice arrives through the private channel in `SECURITY.md`.
2. The same day, remove the item from `main` (a normal commit) and say so in
   the advisory. If the item is in an older commit and the notice requires it,
   rewrite the history and force-push, then ask GitHub support to purge cached
   views.
3. Review the notice and answer in the advisory with the outcome.

## Outside the scope of this repository

A formal trademark search (USPTO, INPI) for the name and a lawyer's opinion
are recommended before the repository is made public.
