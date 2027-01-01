# Installers for macOS and Windows

## Why
A release has a zip per plug-in, format and platform (35 of them). A new user should get the whole family with one download.

## Goals
- One file per platform: `ToolsForSoundInSpace-<version>-macOS.pkg` and `ToolsForSoundInSpace-<version>-Windows.exe`.
- The user can untick formats and plug-ins. VST3, AU (macOS) and Standalone are ticked; **AAX is unticked**.
- A newer installer replaces an older installation.

Not a goal: publishing a release (a separate step the maintainer starts), Windows code signing, AAX signing through PACE,
VecPan3D (not on `main`).

## Approaches
1. **Native installers**, a `.pkg` (pkgbuild / productbuild) and an Inno Setup `.exe` (chosen): the system's own way, with
   choices and the right folders. Needs a second Apple certificate.
2. One zip per platform: little work and no certificate, but users still copy files into folders themselves.
3. A disk image to drag from: cannot put plug-ins into the plug-in folders well.

## Design
- Plug-ins: TriPan, DistPan, VecPan, ViMiC, ChannelCheck, ChannelOrder, ChannelMeter. AAX for all but ChannelOrder and
  ChannelMeter, which have no AAX build.
- System-wide folders, for all users (administrator password).

  | Format | macOS | Windows |
  |---|---|---|
  | VST3 | `/Library/Audio/Plug-Ins/VST3` | `Common Files\VST3` |
  | AU | `/Library/Audio/Plug-Ins/Components` | |
  | AAX | `/Library/Application Support/Avid/Audio/Plug-Ins` | `Common Files\Avid\Audio\Plug-Ins` |
  | Standalone | `/Applications/Tools for Sound in Space` | `Program Files\Tools for Sound in Space` |

- AAX is not signed through PACE, so only Pro Tools Developer loads it; the choice says so.
- macOS: each bundle signed with the Developer ID Application certificate (as today), the package with a
  **Developer ID Installer** certificate, notarized once and stapled. Made by `scripts/release.sh` on the maintainer's Mac.
- Windows: unsigned, made by GitHub's build with Inno Setup; it includes an uninstaller. macOS has none: README lists the folders.
- A release carries the two installers (and checksums), no longer the per-plug-in zips.
