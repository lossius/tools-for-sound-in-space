#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Trond Lossius
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Makes the macOS installer of all plug-ins from a Release build: dist/ToolsForSoundInSpace-<version>-macOS.pkg.

The user picks formats and plug-ins; a bundle is installed if both are ticked. Without identities the result is unsigned,
which is only good for trying it out. Called by scripts/release.sh; see RELEASING.md.
"""

import argparse
import plistlib
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from xml.sax.saxutils import quoteattr

ROOT = Path(__file__).resolve().parent.parent
PREFIX = "no.trondlossius.toolsforsoundinspace"
PLUGINS = ["TriPan", "DistPan", "VecPan", "ViMiC", "ChannelCheck", "ChannelOrder", "ChannelMeter"]

# id, title in the installer, folder in the artefacts, extension, where it goes, ticked to begin with
FORMATS = [
    ("vst3", "VST3", "VST3", ".vst3", "/Library/Audio/Plug-Ins/VST3", True),
    ("au", "Audio Unit (AU)", "AU", ".component", "/Library/Audio/Plug-Ins/Components", True),
    ("standalone", "Standalone applications", "Standalone", ".app", "/Applications/Tools for Sound in Space", True),
]  # no AAX until it is signed by Avid's PACE: Pro Tools would not load it


def run(*command):
    """Runs a command and stops the script if it fails."""
    subprocess.run([str(part) for part in command], check=True)


def bundles(build_dir):
    """Every (plug-in, format, bundle) to install; stops if one is not in the build folder."""
    found, missing = [], []
    for plugin in PLUGINS:
        for format_ in FORMATS:
            key, _, folder, extension = format_[:4]
            bundle = build_dir / plugin / f"{plugin}_artefacts" / "Release" / folder / (plugin + extension)
            (found if bundle.is_dir() else missing).append((plugin, format_, bundle))
    if missing:
        sys.exit("Not in the build folder:\n" + "\n".join(f"  {bundle}" for _, _, bundle in missing))
    return found


def component_package(work, plugin, format_, bundle, version, sign_identity):
    """Copies a bundle, signs the copy and wraps it in a package of its own. Returns (identifier, file name)."""
    key, _, _, _, location, _ = format_
    root = work / "roots" / f"{plugin}-{key}"
    copy = root / bundle.name
    shutil.copytree(bundle, copy, symlinks=True)

    if sign_identity:
        entitlements = ["--entitlements", ROOT / "resources" / "Standalone.entitlements"] if key == "standalone" else []
        run("codesign", "--force", "--timestamp", "--options", "runtime", *entitlements, "--sign", sign_identity, copy)
        run("codesign", "--verify", "--strict", copy)

    # Install where we say, not where another copy of the bundle happens to be, and replace whatever version is there.
    components = work / f"{plugin}-{key}.plist"
    run("pkgbuild", "--analyze", "--root", root, components)
    with components.open("rb") as file:
        items = plistlib.load(file)
    for item in items:
        item["BundleIsRelocatable"] = False
        item["BundleIsVersionChecked"] = False
        item["BundleOverwriteAction"] = "upgrade"
    with components.open("wb") as file:
        plistlib.dump(items, file)

    identifier = f"{PREFIX}.{plugin}.{key}"
    name = f"{plugin}-{key}.pkg"
    run("pkgbuild", "--root", root, "--component-plist", components, "--install-location", location,
        "--identifier", identifier, "--version", version, work / "packages" / name)
    return identifier, name


def distribution(packages, version):
    """The installer's description: two visible lists (formats, plug-ins) and one hidden choice per package."""
    outline, choices = [], []

    for group, title, items in [("formats", "Formats", [(k, t, on) for k, t, _, _, _, on in FORMATS]),
                                ("plugins", "Plug-ins", [(p, p, True) for p in PLUGINS])]:
        outline.append(f'<line choice="{group}">')
        choices.append(f'<choice id="{group}" title="{title}"/>')
        for key, item_title, on in items:
            outline.append(f'<line choice="{group}.{key}"/>')
            choices.append(f'<choice id="{group}.{key}" title={quoteattr(item_title)} start_selected="{str(on).lower()}"/>')
        outline.append("</line>")

    for plugin, key, identifier, name in packages:
        choice = f"package.{plugin}.{key}"
        selected = f"choices['formats.{key}'].selected &amp;&amp; choices['plugins.{plugin}'].selected"
        outline.append(f'<line choice="{choice}"/>')
        choices.append(f'<choice id="{choice}" title="{plugin}" visible="false" selected="{selected}">'
                       f'<pkg-ref id="{identifier}"/></choice>')
        choices.append(f'<pkg-ref id="{identifier}" version="{version}">{name}</pkg-ref>')

    return "\n".join(['<?xml version="1.0" encoding="utf-8"?>',
                      '<installer-gui-script minSpecVersion="2">',
                      "<title>Tools for Sound in Space</title>",
                      '<options customize="always" require-scripts="false" hostArchitectures="arm64,x86_64"/>',
                      '<domains enable_anywhere="false" enable_currentUserHome="false" enable_localSystem="true"/>',
                      "<choices-outline>", *outline, "</choices-outline>", *choices,
                      "</installer-gui-script>", ""])


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--build-dir", required=True, type=Path)
    parser.add_argument("--version", required=True)
    parser.add_argument("--sign-identity", help="'Developer ID Application: ...', for the bundles")
    parser.add_argument("--installer-identity", help="'Developer ID Installer: ...', for the package")
    parser.add_argument("--notary-profile", help="keychain profile of notarytool; notarizes and staples the package")
    args = parser.parse_args()
    if args.notary_profile and not (args.sign_identity and args.installer_identity):
        parser.error("notarization needs both identities")

    found = bundles(args.build_dir.resolve())
    output = ROOT / "dist" / f"ToolsForSoundInSpace-{args.version}-macOS.pkg"
    output.parent.mkdir(exist_ok=True)

    with tempfile.TemporaryDirectory() as temporary:
        work = Path(temporary)
        (work / "packages").mkdir()
        packages = [(plugin, format_[0], *component_package(work, plugin, format_, bundle, args.version, args.sign_identity))
                    for plugin, format_, bundle in found]
        description = work / "distribution.xml"
        description.write_text(distribution(packages, args.version), encoding="utf-8")
        signing = ["--sign", args.installer_identity, "--timestamp"] if args.installer_identity else []
        run("productbuild", "--distribution", description, "--package-path", work / "packages", *signing, output)

    if args.notary_profile:
        run("xcrun", "notarytool", "submit", output, "--keychain-profile", args.notary_profile, "--wait")
        run("xcrun", "stapler", "staple", output)
        run("xcrun", "stapler", "validate", output)
        run("spctl", "--assess", "--type", "install", "--verbose", output)
    if not args.installer_identity:
        print("UNSIGNED package: good for trying out, not for release.")
    print(output)


if __name__ == "__main__":
    main()
