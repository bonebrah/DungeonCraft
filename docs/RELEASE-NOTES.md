# Dungeon Craft 1.0.0

**Download `DungeonCraft-FOSS-RC3-Portable.zip` for the complete Windows editor and demonstration.** Extract it with File Explorer’s **Extract All…** and open one of the three root command files. The smaller `DungeonCraft-FOSS-RC3-Player.zip` includes the Classic and Expanded games.

This 1.0.0 distribution is tagged `v1.0.0`. Its Expanded edition of *The Hollow Crypt* joins the viewport frame to the dialogue divider. The 264×316 dungeon view, classic layout, combat frame and artwork keep their original dimensions. The change is confined to the demo’s configuration. [Expanded layout profile](https://github.com/bonebrah/DungeonCraft/blob/v1.0.0/demos/HollowCrypt/expanded/config.txt)

## What’s included

- **Adventure authoring.** The native Windows editor provides a level map and first-person preview, wall slots, events, databases, whole-game validation and standalone export. The wall atlas tool turns a texture into an aligned set of perspective views.
- **Exploration and combat.** Play the same *Hollow Crypt* campaign in Classic or Expanded layout. Its four original spells use the existing combat animation system and DENZI effects. Choose integer scaling, automatic fit or borderless fullscreen.
- **Gameplay stability.** Fixes cover persistent spell effects, item charges and overland movement. Recoverable save replacement protects an existing playable save when a new write fails. Editor saving also supports recovery and retry.
- **Open build.** LLVM-MinGW builds the Win32 editor and SDL3 standalone player. The distributed applications use the independent archive, graphics and crash diagnostic implementations. The old CDX, DirectDraw, MFC, ATL and historical StackWalker dependencies have been removed from these builds.
- **Source and notices.** Complete corresponding source includes selected dependency and runtime source, redistribution notices and reproducible assembly recipes. The licensing report covers the independent scanners, dependency tracing and the scope of the component inventories.

## Acceptance and verification

The maintainer reported **successful manual Windows Sandbox acceptance** of the preceding release-candidate portable ZIP (`62c7966bbafe4efd4c44849002ab58d352205f7e4f8587f5c2feb23720c6e129`). For the official 1.0.0 portable ZIP, native 640×480 captures from both editions verified exploration, dialogue and combat. The Expanded frame now touches the divider directly. Character and inventory screens matched their earlier captures.

Separate host checks exercised all three launchers after File Explorer extraction to paths containing spaces, verified the editor opened The Chapel and observed both game title screens. Independent offline verification reproduced the accepted editor, player and SDL3.dll. The package recipes reproduced the corrected runtime ZIPs byte-for-byte. Earlier automated regression coverage includes both campaigns, eight spell fixtures, save exchange with the reference player, editor authoring and export, a controlled crash probe and 16 CTest probes.

## Downloads

| File | Contents |
| --- | --- |
| DungeonCraft-FOSS-RC3-Portable.zip | Editor, starter, editable *Hollow Crypt* and both standalone editions |
| DungeonCraft-FOSS-RC3-Player.zip | Two standalone games, their launchers, resources and notices |
| DungeonCraft-FOSS-RC3-Public-Source.zip | Source tree matching the tagged Git commit and its file integrity manifest |
| DungeonCraft-FOSS-RC3-Corresponding-Source.zip | Tagged source plus selected dependencies, build scripts, linked runtime sources, editable game materials, notices and package recipes |
| DungeonCraft-Licensing-Evidence.zip | Reviewed license findings and supporting records |
| DungeonCraft-SBOMs.zip | Software bills of materials and the reviewed component inventory |
| RELEASE-NOTES.md, release-artifacts.json and SHA256SUMS.txt | Release notes, package identity and SHA-256 verification data |

Use PowerShell `Get-FileHash -Algorithm SHA256 .\DungeonCraft-FOSS-RC3-Portable.zip` to check the portable download against `60e251b68c1ea698794acc101d9cfa486fd835895cdcbc602c577eea8f1a855f`. The distributed `SHA256SUMS.txt` covers the other downloads.

## Known limitations

The player honors authored indexed TGA palettes. For a design that relied on the older decoder's palette behavior, convert the intended displayed colors to a truecolor PNG. Uncompressed pre-0.6991 characters with nonempty spell-effect lists could contain raw process pointers. The player rejects that specific import case. Windows fonts, imaging and audio services can affect presentation.

Git commit and tag dates and normalized archive times identify publication or packaging. Dates in original source notices, licensed vendor files and upstream provenance retain their historical meaning. [Build instructions and binary hashes](https://github.com/bonebrah/DungeonCraft/blob/v1.0.0/docs/BUILD.md) · [Licensing audit and verification commands](https://github.com/bonebrah/DungeonCraft/blob/v1.0.0/docs/LICENSING-AUDIT.md)
