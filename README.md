# Dungeon Craft

Dungeon Craft is a Windows dungeon crawler editor and standalone player for first-person dungeon RPGs. Paint a level on a grid, check the view from the party's square, add events and tactical encounters, then export a game that players can run without the editor.

![Dungeon Craft editor showing The Chapel, its map, wall slots and first-person preview](docs/screenshots/editor.png)

## Download and play

In the repository's **Releases** section, open **Dungeon Craft 1.0.0** and download **DungeonCraft-FOSS-RC3-Portable.zip** for the editor, original-game starter and *The Hollow Crypt*. To play the demonstration alone, download **DungeonCraft-FOSS-RC3-Player.zip**. [Download Dungeon Craft 1.0.0](https://github.com/bonebrah/DungeonCraft/releases/tag/v1.0.0)

1. In Windows File Explorer, right-click the ZIP, select **Extract All…**, then open the extracted folder. Choose a location where Windows allows you to save changes.
2. Double-click **Open Editor.cmd** to open the editable *Hollow Crypt* design. Choose **File → New** to create your own adventure from the starter.
3. Double-click **Play Hollow Crypt Classic.cmd** or **Play Hollow Crypt Expanded.cmd** to play. Press Enter at the title screen, then choose **Load Game**, slot **A**, for the supplied party. Use a different slot for your progress.

The three launchers, `README.txt` and the supporting folders belong together. An incomplete extraction produces a message naming the missing application or data file. The `Player` edition contains the two game launchers.

## Explore and author

The Classic and Expanded editions use the same adventure with different exploration layouts. Integer display scaling keeps pixel artwork crisp. The player's **Display** menu offers automatic fit, smoothing and borderless fullscreen. **Alt+Enter** switches display mode.

| Explore the chapel | Fight a tactical encounter |
| --- | --- |
| ![Expanded first-person view of the stone chapel, party roster and exploration controls](docs/screenshots/exploration.png) | ![Classic tactical battle with the four adventurers facing skeletons](docs/screenshots/combat.png) |

The editor supports linked events and dialogue, monster, item and spell databases, zone editing, artwork and audio, animated spell effects and a perspective wall atlas generator. Whole-game validation checks a design before standalone export. [Make your first adventure](docs/AUTHORING.md) · [Screenshot credits](docs/SCREENSHOTS.md)

## Release and development

Distribution **1.0.0** uses the accepted RC3 native Win32 editor and SDL3 player, built for x86 Windows with LLVM-MinGW. Tag `v1.0.0` includes the corrected Expanded demo frame. The programs retain their original in-application version numbers. [Release notes, checksums and known limitations](docs/RELEASE-NOTES.md)

| For | Read |
| --- | --- |
| Build the editor, player and SDL runtime | [Build instructions and binary hashes](docs/BUILD.md) |
| Understand what an exported game contains | [Commercial distribution guidance](docs/DISTRIBUTION.md) |
| Review dependencies, scanner findings and attribution | [Licensing audit and reproducible checks](docs/LICENSING-AUDIT.md) · [Reviewed component inventory](docs/sbom/RC3-reviewed.cdx.json) |
| Report a bug or submit a change | [Contributor guide](CONTRIBUTING.md) |

## Project and credits

This project independently continues Dungeon Craft, originally known as Unlimited Adventures Forever (UAF). Richard Turner founded the project, Paul R. Stevens led development, and manikus managed the project and led scripting. The UAF Development Team and individual contributors are credited in the source. This release derives from upstream revision `4a4f3a29ba1e80f8548e4268d35592d4e23e5bda`. [Original project](https://uaf.sourceforge.net/) · [Upstream source](https://github.com/grannypron/uaf)

Dungeon Craft is generally licensed under GPL version 2 or later. The component notices identify other grants and exceptions. The demonstration uses DENZI artwork under CC0 1.0 and CC BY-SA 3.0. [GPL](LICENSE) · [Editor notices](docs/foss/EDITOR_NOTICES.md) · [Player notices](docs/foss/OPEN_PLAYER_NOTICES.md) · [Additional licenses](docs/license-audit/notices) · [DENZI credits](demos/HollowCrypt/Notices/NOTICE-DENZI.txt)
