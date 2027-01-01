# Installers Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans. Steps use checkbox (`- [ ]`) syntax.

**Goal:** One installer per platform for all plug-ins.

**Architecture:** On both platforms two independent lists, formats and plug-ins; a file is installed if both its format and
its plug-in are ticked. macOS: one component package per (plug-in, format), hidden, selected by the two visible choices.
Windows: Inno Setup components `formats\*` and `plugins\*`, combined with `and`.

**Tech Stack:** Python 3 (standard library), pkgbuild, productbuild, notarytool, Inno Setup 6, GitHub Actions.

**Spec:** `docs/superpowers/specs/2027-01-01-installers-design.md`

## Global Constraints
- VST3, AU and Standalone ticked; AAX unticked, labelled `AAX (unsigned: loads only in Pro Tools Developer)`.
- No AAX for ChannelOrder and ChannelMeter.
- Files `ToolsForSoundInSpace-<version>-macOS.pkg` and `ToolsForSoundInSpace-<version>-Windows.exe` in `dist/`.
- System-wide folders as in the spec. Identifier prefix `no.trondlossius.toolsforsoundinspace`.
- Nothing is published, pushed or installed on this Mac by the trial.

## Review Focus
- A copy of a bundle elsewhere on the disk: the installer must not move the install there (`BundleIsRelocatable` false).
- An installed bundle with the same or a newer version number: it is still replaced (`BundleIsVersionChecked` false).
- A bundle missing from the build folder: the script fails and names it, it does not make a smaller installer.
- No installer certificate: a release check fails; a trial makes a package that says it is unsigned.
- A format unticked: none of its files are installed, whatever the plug-in list says.

---

### Task 1: macOS package
**Files:** Create `scripts/make_macos_installer.py`.
**Interfaces:** `make_macos_installer.py --build-dir DIR --version X.Y.Z [--sign-identity S] [--installer-identity S] [--notary-profile P]`
writes `dist/ToolsForSoundInSpace-X.Y.Z-macOS.pkg`. It signs copies of the bundles, never the build folder's.
- [ ] Build from an existing Release build without identities.
- [ ] Check with `pkgutil --expand` (26 component packages, no relocation) and `installer -showChoiceChangesXML -pkg <pkg> -target /`
  (AAX off, the rest on). Missing bundle: exit status not 0.

### Task 2: Windows installer and CI
**Files:** Create `installer/windows.iss`; modify `.github/workflows/build.yml`.
**Interfaces:** `ISCC /DVersion=X.Y.Z /DBuildDir=<abs build dir> installer\windows.iss` writes `dist\ToolsForSoundInSpace-X.Y.Z-Windows.exe`.
- [ ] Windows job: `-DTLOS_ENABLE_AAX=ON -DTLOS_INSTALL_AAX=OFF`, build the five `_AAX` targets, make and upload the installer.
- [ ] Release job attaches the installer only. Verified by the CI run of a pull request, not on this Mac.

### Task 3: Release script and documentation
**Files:** Modify `scripts/release.sh`, `RELEASING.md`, `README.md`, `CLAUDE.md`.
- [ ] `release.sh`: check for a `Developer ID Installer` certificate; build with AAX; replace the per-plug-in loop by the script of
  Task 1; checksums and release upload of the `.pkg`.
- [ ] Documentation: certificate step, what users do, folders to delete to uninstall on macOS.
- [ ] `sh -n scripts/release.sh`; `scripts/release.sh check` reports the missing certificate.

### Task 4: Trial
- [ ] Universal Release build with AAX in `build-release`, all tests, the package of Task 1 signed with the Application
  certificate, then the checks of Task 1 again.
