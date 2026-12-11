# Create an adventure

In File Explorer, right-click **DungeonCraft-FOSS-RC3-Portable.zip** and choose **Extract All…**. Open the new writable folder containing the three command files and `README.txt`. **Open Editor.cmd** opens `Designs/The Hollow Crypt.dsn`. Keep a separate copy of that folder if you want to experiment with its maps, resources or events.

1. In the editor, choose **File → New** and create a design in a new directory. The portable editor uses `Editor/TemplateDesign.dsn` as its starter. Leave the template intact so you can create more adventures.
2. Open a level and select a wall slot. Use **Generate Wall from Texture…** in the wall selection dialog to turn a texture into the perspective wall sheet. Select the wall and paint edges on the map. Check the first-person preview as you edit.
3. Place an event on a map cell. An introductory text event is a convenient first test. Edit its text, choose when it should trigger, and place the party start near it. The spell, item and monster databases control the records used by characters and encounters.
4. Save, close and reopen the design. Check the party start, painted walls and event. Run **File → Validate Game…**, review reported problems and correct missing referenced records or resources.
5. Choose **File → Export Game…** and select a separate writable destination. Launch the exported game from that directory. Walk to the event, verify its text, save, quit, then restart and reload.

Keep each adventure's `Data`, `Resources` and `Saves` together. Use a copy when testing changes to an established game. The portable package's `Games/Classic` and `Games/Expanded` folders have separate playable editions of *The Hollow Crypt*. Use the player's **Display** menu to change scaling or switch between windowed and borderless fullscreen. Toggle fullscreen with **Alt+Enter**.

Include credit and license information for original or third-party assets that you distribute. The editor's package includes an example under `Distribution` and specific DENZI credits. Export produces a manifest identifying the companion player and copied files. The stock export notice calls for review of each independently authored game and its resources. [DENZI credits](../demos/HollowCrypt/Notices/NOTICE-DENZI.txt) · [Player notices](foss/OPEN_PLAYER_NOTICES.md)
