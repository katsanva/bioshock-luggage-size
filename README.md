# Believable Suitcase Size

`BioshockLuggageSize.asi` is an ASI plugin for BioShock Remastered that brings its oversized suitcases down to a
believable size, and the loose party masks of the Kashmir Restaurant and the Gene Banks with them. It works on its own
and beside the BioShock VR mod. Player instructions are in
[dist/README.txt](dist/README.txt).

## What it changes

The levels place the suitcase meshes (`debris_luggageA` to `E`, `suitcaseopen`, `suitcaseclosed`) mostly at
`DrawScale` 1.0. At 100 units to the metre the largest is 1.66 m long, about twice a real one. The plugin lowers every
movable suitcase above the scale in its ini to that scale, 0.7 by default. Copies the levels already made smaller, steamer
trunks (1.09 m tall) and briefcases (0.56 m wide) keep their size. So do six suitcases that cannot shrink: three are
fixed scenery (two in a pile of rubble in `4-Recreation`, one in `ChallengeRoomElectric`), and three in `6-Slums` cover
gaps in the floor and would fall through them.

`src/map_scale.cpp` lists the scale each map gives its suitcases. A saved game stores the changed scale, so the plugin
compares with the map's: raising the scale in the ini makes cases in existing saves grow again.

`src/placement.cpp` works out where each resized case goes. It shrinks towards the spot the case stands on, or grows
from it. A case on top of another follows that case, and a leaning case keeps touching what it leans on. The three
cases by the first Vita-Chamber touch a railing at full size and would stand in the way at a smaller one, so they move
up to it, unless the player carried them over a metre away.

`src/main.cpp` replaces one virtual function of `PhysicalReactiveActor`, the one that builds an actor's Havok body.
When the first suitcase of the wrong size in a level, or one that belongs by the railing, is about to get its body, the
plugin changes the scale and location of all of them, so the engine builds each body at the new size. It then wakes the
bodies, so the cases settle on what is really under them.

The addresses are fixed RVAs of one build: the Steam "Legacy Edition" of 2026-12-11 (PE `TimeDateStamp` `0x6B1C5B22`,
`SizeOfImage` `0x01B94000`). On another build, or when another mod already replaced the function, the plugin changes
nothing. `BioshockLuggageSize.log`, next to the plugin, records what happened.

A saved game stores the scale and location of each actor, so levels visited with the plugin keep their small suitcases
without it.

## Masks

The Kashmir Restaurant in `1-Welcome` has eight loose party masks (`dyn_weldingmask`) at `DrawScale` 1.25, where splicers
wear the same meshes at 1.0. Their eye holes are 10 to 11 cm apart, against about 6 cm on a face. `Scale` under
`[Masks]` sets their size, 0.8 by default. The masks hung up in other levels are decoration and are left alone.

## Gene Banks

The Gene Bank (`plasmid_equip_machine`) is 1.6 m wide and 2.4 m tall. `Scale` under `[GeneBanks]` sets its size, 0.8 by
default, which is what `ChallengeRoomCombat` gives its own. The machine keeps its back on the wall and its lower edge at
the same height. The plugin does this in the same virtual function, replaced for `PlasmidEquipStation` too. The menu
keeps its size, and so does the shadow that some levels have baked into the wall around the machine.

## Build

Windows, Visual Studio 2022 and CMake 3.20 or newer:

```
cmake -S . -B build -A Win32
cmake --build build --config Release
ctest --test-dir build -C Release
cpack --config build/CPackConfig.cmake -C Release -B build
```

The last step writes `build/BioshockLuggageSize-X.Y.Z.zip`, which unpacks into the game folder. The placement maths has
no Windows dependency, so `tests/placement_test.cpp` also builds and runs on other systems.

## Checked

In a simulated headset at scale 0.7, on fresh levels and, in Welcome to Rapture, on existing saves: every resized
suitcase stays in its level and comes to rest in `0-Lighthouse`, `1-Welcome`, `4-Recreation`, `6-Slums` and
`7-Gauntlet`. The suitcases' size and their move to the railing were also judged in a real headset. The other levels
have not been looked at.

The masks at scale 0.8, only in a simulated headset: all eight come to rest in place on a fresh level and on existing
saves, stay there when saved and loaded again, and return to 1.25 when the ini says so.

The Gene Banks at scale 0.8 were judged in a real headset. In a simulated one, each hangs on its wall in every story
level. In `2-Fisheries` the machine opens its menu, shrinks on an existing save, stays the same when saved and loaded
again, and returns to 1.0 when the ini says so.

## Releases

A tag `vX.Y.Z` runs `.github/workflows/release.yml`, which builds the plugin and attaches
`BioshockLuggageSize-X.Y.Z.zip` to a GitHub release.

## License

MIT, see [LICENSE](LICENSE).
