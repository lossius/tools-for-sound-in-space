; SPDX-FileCopyrightText: 2026 Trond Lossius
; SPDX-License-Identifier: AGPL-3.0-or-later
;
; The Windows installer of all plug-ins (Inno Setup 6). The user picks formats and plug-ins; a file is installed if both are ticked.
; Made by the GitHub build:
;   ISCC /DVersion=0.4.0 /DBuildDir=C:\path\to\build installer\windows.iss
; writes dist\ToolsForSoundInSpace-0.4.0-Windows.exe. The macOS counterpart is scripts/make_macos_installer.py.

#ifndef Version
  #error Give the version: /DVersion=x.y.z
#endif
#ifndef BuildDir
  #error Give the build folder: /DBuildDir=...
#endif

[Setup]
AppId={{7E0B5C2A-94C1-4F57-9B53-0E6B1D7A4C12}
AppName=Tools for Sound in Space
AppVersion={#Version}
AppPublisher=Trond Lossius
AppPublisherURL=https://trondlossius.no
DefaultDirName={autopf}\Tools for Sound in Space
DisableDirPage=yes
DefaultGroupName=Tools for Sound in Space
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename=ToolsForSoundInSpace-{#Version}-Windows
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Types]
; One type that the user edits; a component that names it is ticked to begin with.
Name: "custom"; Description: "Choose formats and plug-ins"; Flags: iscustom

[Components]
Name: "formats"; Description: "Formats"; Types: custom
Name: "formats\vst3"; Description: "VST3"; Types: custom
Name: "formats\standalone"; Description: "Standalone applications"; Types: custom
; No AAX until it is signed by Avid's PACE: Pro Tools would not load it.
Name: "plugins"; Description: "Plug-ins"; Types: custom
Name: "plugins\tripan"; Description: "TriPan"; Types: custom
Name: "plugins\distpan"; Description: "DistPan"; Types: custom
Name: "plugins\vecpan"; Description: "VecPan"; Types: custom
Name: "plugins\vimic"; Description: "ViMiC"; Types: custom
Name: "plugins\channelcheck"; Description: "ChannelCheck"; Types: custom
Name: "plugins\channelorder"; Description: "ChannelOrder"; Types: custom
Name: "plugins\channelmeter"; Description: "ChannelMeter"; Types: custom

; The compiler stops if a source is missing, so no installer is made with a plug-in left out.
#define Art(str Plugin) BuildDir + "\" + Plugin + "\" + Plugin + "_artefacts\Release"

#define VST3(str Plugin) \
  'Source: "' + Art(Plugin) + '\VST3\' + Plugin + '.vst3\*"; DestDir: "{commoncf64}\VST3\' + Plugin + '.vst3"; ' + \
  'Flags: recursesubdirs ignoreversion; Components: formats\vst3 and plugins\' + LowerCase(Plugin)
#define Standalone(str Plugin) \
  'Source: "' + Art(Plugin) + '\Standalone\' + Plugin + '.exe"; DestDir: "{app}"; ' + \
  'Flags: ignoreversion; Components: formats\standalone and plugins\' + LowerCase(Plugin)
#define Shortcut(str Plugin) \
  'Name: "{group}\' + Plugin + '"; Filename: "{app}\' + Plugin + '.exe"; Components: formats\standalone and plugins\' + LowerCase(Plugin)

[Files]
{#VST3("TriPan")}
{#VST3("DistPan")}
{#VST3("VecPan")}
{#VST3("ViMiC")}
{#VST3("ChannelCheck")}
{#VST3("ChannelOrder")}
{#VST3("ChannelMeter")}
{#Standalone("TriPan")}
{#Standalone("DistPan")}
{#Standalone("VecPan")}
{#Standalone("ViMiC")}
{#Standalone("ChannelCheck")}
{#Standalone("ChannelOrder")}
{#Standalone("ChannelMeter")}

[Icons]
{#Shortcut("TriPan")}
{#Shortcut("DistPan")}
{#Shortcut("VecPan")}
{#Shortcut("ViMiC")}
{#Shortcut("ChannelCheck")}
{#Shortcut("ChannelOrder")}
{#Shortcut("ChannelMeter")}
