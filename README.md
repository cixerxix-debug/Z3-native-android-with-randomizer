# zelda3 randomizer for Android

An offline **A Link to the Past randomizer** built into the
[zelda3](https://github.com/snesrev/zelda3) PC port, packaged for Android
handhelds (developed on an Anbernic RG Rotate, arm64, Android 14).

It follows the **alttpr.com "Default" preset**: open world, no glitches
required, randomized weapons, normal item pool, standard dungeon items, 7
crystals for Ganon's Tower and Ganon. The item placement logic is translated
from the alttpr.com source (sporchia/alttp_vt_randomizer).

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

* After naming a new file, choose **Randomizer** or **Original**.
* The map button opens an item tracker instead of the world map (L/R switch
  between Light World, Dark World and the dungeon list).
* Hint tiles give alttpr-style hints.
* A spoiler log for each seed is written to `Android/data/com.cixerxix.z3randomizer/files/spoilers/`.
* The seed of each randomizer file is shown on the file select screen.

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

* `gen_vt_logic.py`, `gen_vt_hints.py`: regenerate `rando_vt_logic.c`,
  `rando_vt_ids.h` and `rando_vt_hints_data.c` from an alttp_vt_randomizer checkout.
* `gen_assets_recipe.py`: regenerates `assets_recipe.h` (asset names, ROM
  offsets/sizes and sound-bank address ranges; no data) from the upstream zelda3
  `assets/` folder, a ROM and a reference `zelda3_assets.dat`.
* `vt_test.c`, `vt_check.c`, `vt_hints_test.c`: generate many seeds and check that
  they are beatable / print hints. Build them together with `app/jni/src/src/rando_vt*.c`.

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
