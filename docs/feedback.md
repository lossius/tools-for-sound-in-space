# Feedback log

Things noticed while using the plugins. Collect first, fix later: nothing here is changed until the
notes have been reviewed together, since several small irritations often share one cause.

## How to add a note

Tell Claude what you noticed, however vague ("that felt wrong" is enough), with a screenshot if it helps.
Claude logs it here in your words, asks at most one question, and does not change any code.

Each note: date, what was noticed, and, if known, what you were doing and what you expected.
Status: **open** (not reviewed), **planned**, **done** or **dropped**. Screenshots go in `docs/feedback/`.

## General (more than one plugin)

* 2026-12-30, **planned**: With many commercial surround plug-ins (Blackhole Immersive, Exponential Audio reverbs, Penteo, APL Virtuoso) it is difficult to understand, configure and verify the channel in/out sequence in Reaper, which works with a number of channels on the track rather than declared channel configurations. My plugins work well here, perhaps because I designed them: sources and speakers/microphones are clearly numbered, and Mute, Solo and level metering help to visualise and test. Review whether this can be improved further. Agreed: channel labels, channel order in the preset menu and a channel-count warning (step 1, see docs/superpowers/specs/2026-12-30-setups-design.md); a test signal as its own step.

## TriPan

_No notes yet._

## DistPan

_No notes yet._

## VecPan

_No notes yet._

## ViMiC

* **done**: When I open Reaper, the plugin very seldom is set how I'm planning to use the plugin, in terms of of microphones and how they are poaitioned initially right now on a track with 16 channels: The first two microphones are sensibly placed, but the rest of them are all at the centre. I'm wondering if this should be addressed with adding presets to the plug-ins. I'mj also wondering if the default setup should be responsive to the number of channels on the track.
* **done**: because of this, the furst I have to do is to import a microphone setup from disk, but I always find it a bit difficult to find you the import button. The way it is currently designed look nice within the GUI, but it just difficult to find that one button, which is quite critical.
* When I clicked the import button, I get a Finder window to select a file, but this window always starts from the ~/Documents folder rather than starting from a dedicated folder where these microphone presets are meant to be installed. This makes me wonder if we should create a proper installer for these plug-insthat also included the presets for microphone and speaker layouts. If we do this, then when I'm building locally on my computer, the presets for microphones or speakers should be copied across to the folder whether they're expected to be found by the user, so that the plug-in can go there by default when importing setups.
* Within the repository, microphone and speaker setup folders could be assembled within one folder, to simplify the top folder structure of the repo.
* **dropped** (2026-12-30: speaker and microphone files already share one format): I'm also wondering if it is the best idea to maintain separate files and file formats for mics and speakers, or if we would be better off by using the same file format for both? Currently, we might have double up of copies of some of the same layouts for speakers and mics, just because one plug-in asks for microphones and the other ones ask for speakers. That's not DRY. I might be wrong about this, however, if the parameters differ som much between TriPan/DistPan/VecPan and ViMiC that their configuration files any way are not compatible.
* **done**: Should common source/mic/speaker layouts be available from a pop-up-memu, so we don't have to open a file?
* **done**: At my studio, I currently have a 7.1.4 Dolby Atmos setup, and this is not served well by the plug-in current, as I don't see how I can add an LFE channel to the setup. Furthermore, the microphone preset files are all missing an LFE channel where relevant. It should be possible to position a mic for LFE within the setup, or alternatively, set it to be disabled. LFE is supported in the other plugins.
* **done**: If I open a Table and it shows on top of the plugin, it is hard to tell where the border of the tables view are, for instance if I want to enlarge or diminish the size of it.
* **done**: Microphone pattern should be displayed in the table as well.
* **done**: In the Table, coordinate values can be altered scrolling up or down, but this is not indicated with arrows the way it is in the Selection section of the main window. GUIs for the same parameter should be consistent throughout interfaces.
* **done**: In the selection view, the various parameters are not grouped in any way that communicates which relate to each other. x-y-height relate, giving position. yaw-picth-pattern relate. Trim - mute - solo relate (I think)
* **done**: It seems obvious that I should be able to rotate the microphone in the horizontal from the polar pattern display
* **done**: There is no visual indication in the table wether its parameters are in Edit or View mode. The choice between edit and view should be aailable int he table as well.
* **done**: The Table seems to be wider than needed. creating larger distance between parameters than necsessary. The same also feels like being the case in the Selection, if I want to alter X, Y or height, there is moure mouse movement required to do so due to the distance between the parameters within the layout.
* **done**: When hints are showing up, they are in the bottom left part, which is fine (I love the design of this). But the Hints toggle is in the far right lower edge of the plugin. I'm thinking that it should be relocated t the lower left edge of the XY pad (as the only parameter permitted to reside inside the XY pad)
* **done**: I don't connect hints shown as a one-liner at the bottom to the hints pop-up display, rpobably because of inconsistency in terms of their backgrond (dark blue vs. black)
* **done**: Compared to its initials settings, pad size can be increase from the dial, but not by using the "zoom out" button. I love how the initial press o fthe zoom-in button brings into focus the section of the pad actually being used, but at the same time I alos wonder why zoom in/out can't give access all the way up to the maximum pad size?
* **dropped**: Is "depth" the right word for that parameter, or would "Length" be better? Somehow "Depth" seems less intuitive than "Width" and "Height"
* **open**: With this plugin wich actually operates in three dimensions in spite of the twodimentionality of the current interface, I like that I am able to switch between X/Y/Z and azi/horisontal-distance/height, but the latter is not really a true polar coordinate system in 3D. In the future, I want to develop versions of these plugins that operate in 3D. When doing so, a true 3D polar mode needs to be added with azi/ele/distance. Still, I also want to keep the azi-distance-heigh, as often, speaker setups are configured within a room with several vertical rings, where speakers within each ring are at the same height. I'm asking myself whether such a coordinate system should use distance from centre to microphone/source, or if it rather should use distance from centre to the microphone/sources projection in the horizontal.
* **done**: When showing mic levels, the dB range is so small that several mics show up as silent, when they indeed do receive audio. I1m thinking that maybe we need a to be able to set what the range should be within which levels are shown.
* **done**: The sourc and microphone exponent parameters seems so artistically powerful that i'm thinking that they should be set on a per-source and per-mic basis rather than globally. And why are these parameters Int rather than float?
* **done**: Can the sliders wihtin the Settings menu indicate their defaul values with a slight vertical line or similar?
* **done**: Parameters within the Settings menu should have hints., making it easier to understand wat they do. Shoulds this be a fiedl at the bottom of the Settings window, with a design consistent with what we have within the main window? If so, it is less important what interaction patterns are, and more importsnt what the parameter does.
* **done**: In the main window, in the Selection section, if Hints are active, they refer to interaction within the XY pad, rather than explaining the parameter within the Selection section that I am currently hovering over.
* **done**: If I'm hovering somewhere where nothing can be controlled, should Hints then become invisible, and show up again when I move the mouse somewhere were I can interact?
* **done**: The ViMiC title could be a tad larger, it does not currently dstand out
* **done**: Should Restrict Polarity also be set per microphone/source?
* **done**: If I turn on Mic levels, all microphones initially display full volume, before it fades away for the ones with little or no sound
