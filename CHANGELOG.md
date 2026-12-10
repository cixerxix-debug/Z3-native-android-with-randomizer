# Changelog

Each version lists what players see first, then the technical details for picking work back up.
Release builds are on the [Releases page](https://github.com/cixerxix-debug/Z3-native-android-with-randomizer/releases).

## v1.8 (2026-12-09)

### What changed for players
- **Randomizer, Misery Mire and Turtle Rock:** the symbol on the ground at each entrance now shows the medallion that opens it in your seed (Bombos, Ether or Quake), as on alttpr.com. Before, it always showed the original game's medallion, even when the seed needed a different one.

### Technical details
| Commit | Change | Files |
|---|---|---|
| `9922f4d` | `Decomp_bg` calls `Rando_PatchBgSheet`, which XORs a 48-byte delta into the two symbol tiles of bg sheet 50 (Mire, tiles 0x2c/0x3c, Ether in vanilla) or 96 (Turtle Rock, tiles 0x1e/0x1f, Quake in vanilla) when the seed's medallion differs. Deltas come from z3randomizer's `99ff1_*.gfx`/`a6fc4_*.gfx` (MIT). | `load_gfx.c`, `rando.c/.h` |

## v1.7 (2026-12-06)

### What changed for players
- **Randomizer, Beginner mode:** a new game mode, "Randomizer (Beginner)", with alttpr.com's Beginner settings. The game starts like the original (rain, your uncle, the castle escape), but Link already has his sword and the uncle hands over a random item. Every location can be reached, items are never hidden behind tricks like dark rooms without the lamp, and you'll need the Tempered Sword and silver arrows for Ganon. There are no hint tiles. Existing randomizer files stay as they are.
- **Randomizer, dialogue:** randomizer saves use the alttpr.com text. Item pickups, Zelda's escort chatter, shopkeepers' thank-yous and about 150 other messages no longer open a text box, and most NPCs say alttpr's short, silly lines. Each seed picks its own uncle, Blind, tavern man, Ganon and Triforce lines. Sahasrahla says which dungeon holds the green pendant, and the bomb shop says where crystals 5 and 6 are. Original-game saves keep the original text.
- **Randomizer, pedestal and tablets:** reading the Master Sword pedestal or the Ether/Bombos tablet with the Book of Mudora tells you, in alttpr's words, what item is there.
- **Hammer and bow:** fixed a bug where Link could get stuck in the hammer or bow animation in builds made with newer compilers. The released Android app was not affected.

### Technical details
| Commit | Change | Files |
|---|---|---|
| `88ea4c2` | Beginner preset. `tools/gen_vt_logic.py` builds the rules of both presets (`World/Open.php` with the Default config, `World/Standard.php` with the Beginner config: basic placement, `locations` accessibility, assured weapons, `requireBetterBow/Sword`, `forceSkullWoodsKey`) into `kVtRegionTables`/`kVtLocationTables`, after checking that both worlds have the same regions and locations. `kVtRegions`/`kVtLocations` are macros for the current preset's table (`VtGen_SetPreset`). `VtGen_Generate` takes a preset: Beginner doesn't precollect RescueZelda, precollects UncleSword (+50 rupees in the junk pool), puts health/armor with the required items, requires the tempered sword, forces KeyD3 into the Pinball Room and skips the hints. Both presets now precollect alttpr's 3 starting hearts, 10 bombs and 3x10 arrows of capacity (Beginner's `HasHealth(7)` rules need them; Default never checks them). The preset is in save byte `0x4fb` (0 = Default, also for older saves). Runtime: Beginner keeps the original opening with the fighter's sword; the uncle also sets the escape progress. `Rando_StoryPastMasterSword()` keeps Zelda's cell and the sanctuary priest working when the uncle hands out a progressive sword. The throne room mantle no longer needs the lamp in randomizer saves. With hints off, the sign north of Link's house (msg 59) gets alttpr's text. | `tools/gen_vt_logic.py`, `rando_vt_logic.c`, `rando_vt_ids.h`, `rando_vt.h`, `rando_vt_gen.c`, `rando_vt_logic_helpers.h`, `rando.c/.h`, `rando_menu.c`, `sprite_main.c`, `rando_vt_text.c/.h`, `rando_vt_text_data.c`, `tools/gen_vt_text.py`, `tools/vt_*.c` |
| `49ad96c` | `tools/gen_vt_text.py` turns alttpr-vt `Text.php` (`en()`, `removeUnwanted()`), `strings/*.txt` and the pedestal/tablet `getItemText()` switches into `rando_vt_text_data.c`. Text.php entry N = message N+1 for N < 10, N+3 after; entries past 396 are alttpr-only. It needs a dump of the US ROM's dialogue (zelda3-0.3 `text_compression.py`) to keep messages whose choice commands differ (pond of wishing; 2 with kana). `rando_vt_text.c` ports `Dialog::convertDialogCompressed` to the US format: alttpr's `0xFE xx` command bytes are the US command codes, `{NOTEXT}` = window type 4. The US font is variable width and the game draws choice arrows with its own cursor messages (1/2, 6-10, 11/12), so option lines are respaced (`    > Yes` / `       No`, menus `> X` / `   X`) and never get a key wait between them. Hooked in `Text_LoadCharacterBuffer` via `Rando_LoadDialogue` (hint tiles first). `VtGen_Texts` runs after `VtGen_Hints`, so old seeds keep items and hints. | `rando_vt_text.c/.h`, `rando_vt_text_data.c`, `messaging.c`, `rando.c/.h`, `rando_vt.h`, `rando_vt_gen.c`, `tools/gen_vt_text.py`, `tools/vt_text_test.c` |
| `479d31c` | `kHammerAnimDelays` and `kBowDelays` were read at index 3, past their end. Clang 23 drops the end-of-animation branch after that read. Padded with a 4th entry. | `player.c` |

### Testing notes
- `tools/vt_check.c` takes a preset as its third argument (`vt_check 1 2000 1` for Beginner) and fails a Beginner seed when any location is unreachable. Default seeds must stay identical after generator changes, because saves rebuild their items from the seed. Compare placements, hints and texts with a build of the previous commit.
- `tools/vt_text_test.c` prints every replaced message of a seed as the game decodes it. Build it with `-iquote app/jni/src/src`, not `-I`: the game's `features.h` hides glibc's. `vt_test`/`vt_check` now also need `rando_vt_text.c` and `rando_vt_text_data.c`.

## v1.6 (2026-12-03)

### What changed for players
- **Randomizer, Link sprites:** copy `.zspr` sprite files (the alttpr.com sprite format) into the app's `sprites` folder (`Android/data/com.cixerxix.z3randomizer/files/sprites/`). New randomizer files then get a Link Sprite page after the game mode page. It shows each sprite's name and author and a walking preview in green, blue and red mail. ◀▶ choose, L/R skip 10, B goes back. Each file keeps its own sprite, also on the file select screen. With an empty folder the page is skipped. No sprites come with the app.
- **Randomizer, standing items:** an item lying on the floor could show another item's picture in its own colours. In the cave that holds both Cave 45 and the Graveyard Ledge item, Ten Arrows could look like a blue heart container. You always got the right item; now it also looks right.

### Technical details
| Commit | Change | Files |
|---|---|---|
| `727bf18` | All randomizer standing items decode into the item tile slot (char 0x24, RAM 0xBD40). `SpriteDraw_RandoItem` decoded before the on-screen check, so an off-screen item in the same room (room 0x11b: Cave 45 and Graveyard Ledge) overwrote the visible one every frame. It now decodes only after `Sprite_PrepOamCoordOrDoubleRet` (more than 64 px off-screen returns early). Two different items on screen together would still share the slot. | `sprite.c` |
| `f6a9bf0` | New `rando_sprite.c`. The folder path comes from `SDL_AndroidGetExternalStoragePath()` because the app's working directory is `/`. The scan reads only the first 512 bytes of each file (ZSPR header, UTF-16 name and author). Save 0x440 holds a 32-bit FNV-1a hash of the file name, 0 = default Link. `RandoSprite_Update` (each frame, before `ZeldaRunFrame`) applies the loaded save's sprite to `kLinkGraphics`, `kPalette_ArmorAndGloves` and `kGlovesColor`, and reloads the mail palette in modules >= 5. Mail colours a file lacks stay the default ones. The preview draws pose 5 (head 0x40, bodies 0x4c0/0x500/0x540). File select: Links use chars 0/2, 5/7 and 9/0xC, filled by `RandoSprite_FileSelectTiles` after `ZeldaRunFrame`, so after the NMI uploads (pose 0x116: head 0xc0, body 0x3d00). `Palette_LoadForFileSelect_Armor` takes each file's colours. | `rando_sprite.c/.h`, `rando_menu.c`, `select_file.c`, `load_gfx.c`, `main.c`, `rando.c/.h` |

### Testing notes
- The app's working directory on the device is `/`. A relative path fails without an error, so build every path from `SDL_AndroidGetExternalStoragePath()`.
- Copy sprite files in through `/sdcard/Download` and `cp` on the device. Files pushed straight into `Android/data` with adb belong to root and the app may not be able to read them.
- Item graphics can be checked off-device: port `DecodeItemGfxTo` to Python and feed it sprite sheets 0x5a-0x5d, decompressed from the US ROM at the SNES addresses in `kCompSpritePtrs` (`assets_extract.c`).

## v1.5 (2026-11-30)

### What changed for players
- **Randomizer, capacity upgrades:** bomb and arrow capacity upgrades have their own icons, a bomb or arrow marked "+5" or "+10". The Lake Hylia Capacity Upgrade shop shows them. A chest holding a capacity upgrade now raises capacity and refills bombs or arrows (this doesn't come up in the Default preset).
- **Randomizer, item menu:** a small green Y button appears on the corner of an item box when Y swaps it with a second item you own: bow/silver bow, blue/red boomerang, mushroom/powder, shovel/flute. It's hidden when the SwitchLR option is on, because Y reorders items then.
- **Randomizer, map screen:** the tracker has the item menu's green border, with the tabs listed along the top so it's clear what L and R lead to. The spot under the cursor is described on a line below the map instead of over it.
- **Randomizer, map button:** in a dungeon it opens the game's dungeon map, as in the original game. The dungeon map is now one of the tracker's tabs: L or R there switches to the tracker. Elsewhere the map button opens the map of the world Link is in.
- **Randomizer, Link on the map:** a flashing white square shows where Link is. Inside a house, cave or dungeon it shows where he went in.
- **File select:** the seed of a randomizer file (and "JP 1.0" for JP files) is shown in the game's small font just under the file's hearts. Before, it could cover the second row of hearts. The new game menu no longer darkens the screen behind it.

### Technical details
| Commit | Change | Files |
|---|---|---|
| `281e177` | New `rando_itemgfx.c`. `RandoItemGfx_Build` makes the icons for items 0x51-0x54 at runtime, so no art ships with the app: the bomb (gfx 0x13) or arrow (0x33) icon plus HUD digit tiles 0x90-0x99 from sheet 0x6b and a drawn "+". Text colours are the lightest and darkest colours of sprite palette 2. The items use new `kReceiveItemGfx` codes 0x39-0x3c (`kRandoItemGfx_First`), handled in `DecodeItemGfxTo` and `DecodeAnimatedSpriteTile_variable`. Items 0x51-0x54 are 16x16, palette 2, messages 0x96/0x97. `Rando_CapacityUpgrade` is shared by the shop and chest pickup. `RandoInvBadges_Draw` is a frame overlay: it finds each box through `Hud_ItemBoxTilemapOffset` and the PPU's BG3 scroll (the menu tilemap is at VRAM 0x6800). It's coloured from HUD palette 7 (Y box border) and shown when `Rando_CanInventorySwap` is true. | `rando_itemgfx.c`, `load_gfx.c`, `misc.c`, `ancilla.c`, `sprite_main.c`, `rando.c/.h`, `hud.c/.h`, `main.c` |
| `c5ce1aa` | Tracker inside `Rd_DrawMenuFrame` (HUD tiles 0xfb/0xfc/0xf9, palette 7). The frame is drawn first because its black inner half would clip content. Tab strip drawn on the top edge (widest 243 px). Map is 192 px at (32, 15) with a status line below it. Dungeon rows are 15 px from y=17. Tabs are `kTab_*`; `kTab_DungeonMap` exists while `CanOpenDungeonMap()` (the game's own check). Entering the map from the tracker sets `INIDISP_copy = 1` so `DungMap_Backup` skips its fade-out. L/R in `DungeonMap_HandleInput` call `RandoTracker_ReopenAfterDungeonMap`, and `DungMap_RestoreOld` skips its fade-in while a reopen is pending. `RandoTracker_CoverScreen` blacks out the frames in between. `RandoTracker_Tick` (every frame) records Link's last overworld position for indoors. `g_trk.frames` is the blink timer, because `frame_counter` is paused while the tracker is open. main.c masks buttons held when the tracker closes until they're released. | `rando_tracker.c`, `rando_gamefont.c`, `rando_draw.h`, `messaging.c`, `main.c`, `rando.h` |
| `015e5b3` | `Rd_DrawSmallText` draws the game's 8x8 text: letters A-Z from HUD sheet 0x69 tiles 0x50-0x69 (the item menu font), digits from sheet 0x6b tiles 0x10-0x19 (HUD digits), and '.' from tile 0x6a moved down 2 px. The file select labels are at (144, 88 + 32 * slot), the free row under the hearts; the hearts are BG tiles at x 144-223, y 72-87 for file 1. `RandoMenu_Draw` no longer calls `Rd_DarkenAll`. | `rando_gamefont.c`, `rando_draw.h`, `rando_menu.c` |

### Testing notes
- To test the icon builder without the game, compile `rando_itemgfx.c` with the NDK aarch64 clang against stubs for `DecodeItemGfxTo` / `Decomp_spr`, and run it from `/data/local/tmp`. Include `app/jni/SDL2/include` and add `#undef main` after including SDL.
- To preview the tracker without the game, compile all of `src/*.c` and `snes/*.c` except `main.c`, `opengl.c` and `glsl_shader.c`. Add a harness that loads `zelda3_assets.dat`, calls `Rando_InitNewSave` on `g_ram + 0xF000`, sets the module and coordinates, and writes `RandoTracker_Draw` output to a PPM. Stub SDL_RW*, opus and `ZeldaApuLock`, link with `-llog`, and run it from `/data/local/tmp`. Delete the copied assets file afterwards.

## v1.4 (2026-11-30)

### What changed for players
- **Randomizer, chests:** a chest holding a Progressive Sword gave the Cane of Byrna instead when Link already had a sword (seed R2310750, Hookshot Cave). Other randomizer-only chest items, such as bomb and arrow capacity upgrades, could also turn into the wrong item. Chests now give the item that's placed there.

### Technical details
| Commit | Change | Files |
|---|---|---|
| `2f6b3d8` | `Link_PerformOpenChest` indexed `kReceiveItemAlternates` (76 entries, items 0-0x4b) with randomizer items past its end. Item 0x50 (Master Sword, from a Progressive Sword) read 0x18 (Byrna) and was swapped in because the sword slot was non-zero. Items past the table now have no alternate. The "no item" check tests for 0xff instead of the sign bit, so items 0x80-0xaf aren't dropped. | `player.c` |

### Testing notes
- Room flags in a save are stored shifted: the in-room `dung_savegame_state_bits` value is `(save_dung_info[room] & 0xff0) << 4`, so NPC bit 0x4000 is 0x400 in the save word.

## v1.3 (2026-11-29)

### What changed for players
- **Randomizer, boss items:** after picking up a boss item that isn't a heart container, Link stayed frozen and couldn't walk to the pendant or crystal. Fixed.
- **Randomizer, crystals:** picking up a crystal locked the game with Link holding it up. Crystals now work like pendants: Link holds the crystal until the victory fanfare finishes, then returns to the entrance.
- **Randomizer, pause menu:** pressing Y to swap shovel/flute (or boomerangs, bows, mushroom/powder) froze the game with the menu scrolling endlessly. Fixed.

### Technical details
| Commit | Change | Files |
|---|---|---|
| `56471e1` | Boss heart pickup (receipt method 2) only cleared `flag_is_link_immobilized` for item 0x3e, so a randomized boss item left Link frozen; now cleared for any item in a boss heart room (`Rando_IsBossHeartRoom`). Crystals set the immobilize flag to 2, which makes `Ancilla22_ItemReceipt` skip its timer and wait for the maiden cutscene that the randomizer skips; now 1, and the receipt waits for the fanfare (APUI00) like pendants. The menu Y swap called `Hud_RefreshIcon`, which resets `overworld_map_state` (the menu state) to 0 and restarts the slide-in; now `Hud_UpdateEquippedItem`. | `ancilla.c`, `misc.c`, `hud.c`, `rando.c/.h` |

### Testing notes
- Found from a live RAM dump of the frozen game on the device (root, `/proc/<pid>/mem`). Dump to a file on the device and `adb pull` it; piping `su -c dd` through `adb exec-out` mangles the bytes.

## v1.2 (2026-11-29)

### What changed for players
- **New game mode, Original (JP 1.0).** New files can be Original (US), Original (JP 1.0), Randomizer or Randomizer (debug). JP 1.0 files are labelled on the file select screen.
- **JP 1.0 minor glitches** work in JP 1.0 and randomizer files: item dash / spin speed / superspeed (hookshot and hammer dash), fake flippers, and mirror block erase. Original (US) files keep the US fixes.
- **JP 1.0 chest game:** the first chest can't be the heart piece, as in JP 1.0.
- **JP 1.0 text speed:** text draws a little faster, roughly matching the shorter Japanese text.
- **Randomizer, Graveyard Ledge:** the item shown and the item received could differ (seed r2310750 showed a red rupee and gave 20 rupees with the Hookshot graphic). Fixed.
- **Randomizer, digging game and chest game:** the first dig and the first chest give the prize until it has been collected.
- **Randomizer (debug):** the warp menu has a Flippers On/Off row for practising fake flippers.
- **GitHub:** bug report issue form.

### Technical details
| Commit | Change | Files |
|---|---|---|
| `e266e63` | Bug report issue form | `.github/ISSUE_TEMPLATE/` |
| `465a877` | Heart piece pickup looked up the item by Link's X instead of the sprite's X, so touching the Graveyard Ledge item from the Cave 45 side of X bit 8 gave Cave 45's item. Randomizer: the first dig and the first chest pay out until the prize is collected. | `sprite_main.c`, `player.c`, `dungeon.c` |
| `a3f1ed5` | The US ROM patched out item dash / spin speed / superspeed, fake flippers and mirror block erase. Each US fix is skipped when JP 1.0 glitches are on. Checked against the JP 1.0 ROM at 07:81B0, 07:964E and 07:A955. Debug warp menu Flippers row (item + swim ability). | `player.c`, `features.h`, `config.c`, `rando_menu.c`, `zelda3.ini` |
| `381651d` | Original (JP 1.0) game mode. JP 1.0 saves are the unmodified game marked `JP` at the randomizer magic offset. The glitches now follow the loaded save (JP 1.0 and randomizer files) rather than an ini option; the `Jp10Glitches` ini option was removed. | `rando.c/.h`, `rando_menu.c`, `zelda_rtl.c`, `features.h`, `config.c`, `zelda3.ini` |
| `522eb93` | Chest game: JP 1.0 text boxes leave `$C8` at 7, so JP 1.0 files roll the first chest with that value. Text: JP 1.0 files draw one extra character per frame for every ~6.5 drawn (an approximation; scrolling and waits unchanged). | `dungeon.c`, `messaging.c` |
| `658c122` | versionCode 3, versionName 1.2 | `app/build.gradle` |

### Testing notes
- Text speed can only be checked on the device. Message boxes don't render in the headless harness.
- The release APK is signed with the same key as v1.1, so it upgrades in place and keeps saves.

## v1.1 (2026-11-29)
- Waterfall of Wishing: two chests restored, with randomized items (alttpr `Rom::setWishingWellChests`).
- Pyramid Fairy: both chests open and give their items.
- Fairy fountains: no "throw something in?" menu; the fairy takes the first empty bottle (z3randomizer `Restrict_Ponds`).
- Lake Hylia fountain is alttpr's Capacity Upgrade shop: +5 bombs / +5 arrows for 100 rupees each, up to 7 times (alttpr `Rom::setHyliaFairyShop`).
- Blacksmith: the frog can be brought home without the Mirror; save & quit converts him to the dwarf in the Light World (z3randomizer `DoWorldFix`). The smiths give their item as soon as the dwarf is home, with no dialogue or payment.
- Sanctuary: a follower no longer turns into Zelda.

## v1.0 (2026-11-29)
- First release (tag `alttp`, pre-release).

---

## Never commit or upload
These must never go into git or a release. `.gitignore` blocks them and a pre-commit hook rejects them, but check anyway before pushing or attaching files to a release:
- **Game data:** ROMs (`*.sfc`, `*.smc`), `zelda3_assets.dat` / `.bps`, saves (`*.sav`, `*.srm`, `sram.dat`), music (`*.spc`), spoiler logs (`spoilers/`). The APK must contain only code, `gamecontrollerdb.txt` and `zelda3.ini`.
- **`bugs.txt`:** the private bug notes.
- **Signing keys:** `*.jks`, `*.keystore`, `local.properties`.
