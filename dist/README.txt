BioshockLuggageSize
===================

Brings the oversized suitcases of BioShock Remastered down to a believable size. The game places most of them
about twice as large as real ones, which stands out in VR. The plugin works with and without a VR mod.

Suitcases stay where the game put them: on the floor, on each other, against the wall they lean on.
The three by the first Vita-Chamber move up to the railing, out of the way.
Their physics shapes shrink with them. Steamer trunks and briefcases have a believable size already and
are left alone, and so are six suitcases that are fixed scenery or cover a gap in the floor. No game file
is changed.

Requirements
------------
- BioShock Remastered, Steam "Legacy Edition" build of 2026-12-11. Other builds are detected and left
  alone.
- BioShock: Legacy Edition Plugin Loader (dxgi.dll, or version.dll if you use ReShade).

Install
-------
1. Install the plugin loader into <game>\Build\Final\.
2. Unpack this archive into <game>\. The plugin lands in <game>\Build\Final\BioPlugins\.
   The fomod folder is only for mod managers and can be deleted.
3. Start the game. <game>\Build\Final\BioPlugins\BioshockLuggageSize.log says what the plugin did.

It works in new games and in existing saves.

Size
----
Scale under [Suitcases] in BioshockLuggageSize.ini, 0.7 by default. A new value applies the next time you start the game and
load a save or enter a level, also to suitcases that a save stored at another size. 1.0 is the game's own
size.

The Gene Banks get smaller too. Scale under [GeneBanks] sets their size, 0.8 by default; 1.0 is the game's own.
Some walls have the shadow of the full-size machine painted on them, so a dark outline stays around the smaller one.

The eight loose party masks in the Kashmir Restaurant get smaller too. Scale under [Masks] sets their size, 0.8
by default; 1.25 is the game's own. Masks on splicers, and masks hung up as decoration, are left alone.

Remove
------
Delete BioshockLuggageSize.asi and BioshockLuggageSize.ini from <game>\Build\Final\BioPlugins\. Levels you
already visited keep the smaller suitcases, masks and Gene Banks in your saves. To restore them, set Scale=1.0
under [Suitcases] and [GeneBanks] and Scale=1.25 under [Masks] before you delete the plugin, load the save and
save again; do this in each such level.
