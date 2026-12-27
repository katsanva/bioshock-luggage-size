BioshockLuggageSize
===================

Brings the oversized suitcases of BioShock Remastered down to life size. The game places most of them
about twice as large as real ones, which stands out in VR. The plugin works with and without a VR mod.

Suitcases stay where the game put them: on the floor, on each other, against the wall they lean on.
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
Scale in BioshockLuggageSize.ini, 0.5 by default. It only makes suitcases smaller: a saved game keeps the
size they had when it was saved, so a larger value shows in levels you have not visited yet.

Remove
------
Delete BioshockLuggageSize.asi and BioshockLuggageSize.ini from <game>\Build\Final\BioPlugins\. Levels you
already visited keep the smaller suitcases in your saves.
