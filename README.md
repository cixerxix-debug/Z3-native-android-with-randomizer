# zelda3 randomizer for Android

An offline **A Link to the Past randomizer** built into the
[zelda3](https://github.com/snesrev/zelda3) PC port, packaged for Android
handhelds (developed on an Anbernic RG Rotate, arm64, Android 14).

It follows the **alttpr.com "Default" preset**: open world, no glitches
required, randomized weapons, normal item pool, standard dungeon items, 7
crystals for Ganon's Tower and Ganon. The **"Beginner" preset** is offered too:
the original opening (rain, uncle, castle escape) with a sword from the start,
every location reachable, basic item placement and no hints. The item placement
logic is translated from the alttpr.com source (sporchia/alttp_vt_randomizer).

## No game data included

This app contains **no ROM data**: no graphics, music, text or levels. You must
provide your own copy of the US ROM:

    Legend of Zelda, The - A Link to the Past (USA).sfc
    SHA-1 6D4F10A8B10E10DBE624CB23CF03B88BB8252973   (a 512-byte copier header is fine)

On first launch the app asks you to pick the ROM with the Android file picker.
It checks the ROM, builds `zelda3_assets.dat` from it on the device (a C port
of the upstream `restool.py`, byte-identical output), stores that file in the
app's data folder and deletes its temporary copy of the ROM.

Alternatively copy the `.sfc` into `Android/data/com.cixerxix.z3randomizer/files/`
yourself; it is picked up on the next start.

Note: the zelda3 engine itself is the upstream reverse-engineered C source, which
contains game logic tables inline (enemy stats, animation offsets, etc.), exactly
as in the public snesrev/zelda3 repository.

## Playing

* After naming a new file, choose a game mode: **Randomizer**, **Randomizer
  (Beginner)**, **Original (US)** or **Original (JP 1.0)** (the unmodified game
  with the JP 1.0 glitches). Beginner is the gentler randomizer: the game starts
  like the original with your uncle and the castle escape, Link has his sword
  from the start, every location can be reached without tricks, and you need
  the Tempered Sword and silver arrows for Ganon. It has no hint tiles.
* **Link sprites:** copy `.zspr` sprite files (the format alttpr.com offers)
  into `Android/data/com.cixerxix.z3randomizer/files/sprites/`, using a file
  manager on the device. New randomizer files then get a Link Sprite page after
  the game mode page, with a walking preview of each sprite; ◀▶ choose, L/R
  skip 10. Each file keeps its own sprite, also on the file select screen. With
  no files in the folder the page is skipped. No sprites come with the app.
* **Map screen:** in randomizer files the map button opens a map that tracks
  items, framed like the game's own menus. L and R switch tabs: Light World,
  Dark World and Dungeons; the tab names along the top show what L and R lead
  to.
  * Each location is a coloured square: green means everything left there can
    be reached now, yellow some of it, red none of it, and grey means it's done.
  * Move the cursor over a location to see its name and how many items are
    left. A flashing white square marks Link; inside a house, cave or dungeon
    it marks the entrance he used.
  * The Dungeons tab lists every dungeon with its prize, boss, items left,
    small keys and big key, and the medallion needed for Misery Mire and
    Turtle Rock. The symbol on the ground at those entrances shows it too.
  * The map button opens the map of the world you're in. In a dungeon it opens
    the game's dungeon map, which is then one more tab: L or R there switches
    to the other maps.
* **Shared item slots:** Y in the item menu switches between the bows,
  boomerangs, mushroom and powder, or shovel and flute. A small green Y button
  on an item box shows that you own both items in that slot.
* **Capacity upgrades:** the Lake Hylia fairy fountain is a shop that sells +5
  bomb and +5 arrow capacity (100 rupees each, up to 7 times).
* Hint tiles give alttpr-style hints.
* A spoiler log for each seed is written to `Android/data/com.cixerxix.z3randomizer/files/spoilers/`.
* The seed of each randomizer file (and "JP 1.0" for JP files) is shown under
  its hearts on the file select screen.

## Settings (`Android/data/com.cixerxix.z3randomizer/files/zelda3.ini`)

```ini
[Randomizer]
# Offer "Randomizer (debug)" on new files: all items, invincible, L+R opens a
# dungeon warp menu. 0 hides it and disables debug powers on existing saves.
DebugMode = 1
```

All the usual zelda3 options (aspect ratio, controller mapping, audio, ...) are
in the same file.

## Building

Requirements: JDK 17, Android SDK (compileSdk 31), NDK 21.4.7075529.

```sh
./gradlew assembleRelease
adb install -r app/build/outputs/apk/release/app-release.apk
```

### Developer tools (`tools/`)

* `gen_vt_logic.py`, `gen_vt_hints.py`: regenerate `rando_vt_logic.c` (the rules
  of both presets), `rando_vt_ids.h` and `rando_vt_hints_data.c` from an
  alttp_vt_randomizer checkout.
* `gen_assets_recipe.py`: regenerates `assets_recipe.h` (asset names, ROM
  offsets/sizes and sound-bank address ranges; no data) from the upstream zelda3
  `assets/` folder, a ROM and a reference `zelda3_assets.dat`.
* `vt_test.c`, `vt_check.c`, `vt_hints_test.c`: generate many seeds and check that
  they are beatable / print hints (`vt_check <seed> <count> 1` checks Beginner,
  where every location must be reachable). Build them together with `app/jni/src/src/rando_vt*.c`.

## Feedback

This is a work in progress. Please open an issue with the seed (shown on the
file select screen, e.g. `R1234567`) and the spoiler log when reporting a
problem with item placement or logic.

## Credits and licenses

* [zelda3](https://github.com/snesrev/zelda3) by snesrev, MIT (`app/jni/src/LICENSE.txt`)
* zelda3-android by dishii (original Android port)
* [alttp_vt_randomizer](https://github.com/sporchia/alttp_vt_randomizer) by
  sporchia, MIT (`tools/LICENSE.alttpr-vt.txt`): item logic, hint texts
* Tracker map positions from alttprtracker.com
* Terminus font glyphs (SIL Open Font License 1.1)
* SDL2 / SDL2_mixer (zlib license)

This project is not affiliated with Nintendo. A Link to the Past is a trademark
of Nintendo.
