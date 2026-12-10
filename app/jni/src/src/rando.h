// Randomizer runtime for zelda3 (alttpr.com Default preset).
//
// Everything about a randomized game is derived from a few bytes stored in the
// save file, so the item table is regenerated on demand after any load
// (file select, save state, ...). Nothing is active for "Original" saves.
#ifndef ZELDA3_RANDO_H_
#define ZELDA3_RANDO_H_

#include "types.h"
#include <stddef.h>

// Offsets inside the 0x500 byte save slot (== $7EF000 in WRAM). These are
// unused by the original game. 0x410-0x414 match later randomizer versions.
enum {
  kRandoSave_NpcFlags = 0x410,     // see kRandoNpc_*
  kRandoSave_NpcFlags2 = 0x411,    // see kRandoNpc2_*
  kRandoSave_InvSwap = 0x412,      // brmp-skf: boomerangs, mushroom, powder, shovel, flutes
  kRandoSave_InvSwap2 = 0x414,     // bs------: bow, silver bow
  kRandoSave_Magic = 0x4f0,        // 'R', 'Z'
  kRandoSave_Version = 0x4f2,
  kRandoSave_Seed = 0x4f4,         // int32 little endian
  kRandoSave_Flags = 0x4f9,
  kRandoSave_SmithSword = 0x4fa,   // sword level the smiths are holding
  kRandoSave_Preset = 0x4fb,       // kVtPreset_* (0 = Default, also for older saves)
  kRandoSave_Checked = 0x420,      // 32 bytes: locations checked without a game flag
  kRandoSave_Sprite = 0x440,       // uint32: Link sprite file (rando_sprite.c), 0 = default
};

enum {
  kRandoNpc_OldMan = 0x01,
  kRandoNpc_ZoraKing = 0x02,
  kRandoNpc_SickKid = 0x04,
  kRandoNpc_TreeKid = 0x08,
  kRandoNpc_Sahasrahla = 0x10,
  kRandoNpc_Catfish = 0x20,
  kRandoNpc_Library = 0x80,
};
enum {
  kRandoNpc2_EtherTablet = 0x01,
  kRandoNpc2_BombosTablet = 0x02,
  kRandoNpc2_SmithSword = 0x04,
  kRandoNpc2_FairySword = 0x08,
  kRandoNpc2_Mushroom = 0x10,
  kRandoNpc2_Powder = 0x20,
  kRandoNpc2_MagicBat = 0x80,
};

enum { kRandoSaveVersion = 2 };

// Location ids == addresses in the z3randomizer ROM (same as v7 for the
// locations they share).
enum {
  kRL_TreasureChestGame = 0xeda8,
  kRL_BottleVendor = 0x2eb18,
  kRL_Sahasrahla = 0x2f1fc,
  kRL_FluteBoy = 0x330c7,
  kRL_SickKid = 0x339cf,
  kRL_PurpleChest = 0x33d68,
  kRL_Hobo = 0x33e7d,
  kRL_Catfish = 0xee185,
  kRL_KingZora = 0xee1c3,
  kRL_OldMan = 0xf69fa,
  kRL_Uncle = 0x2df45,
  kRL_Pedestal = 0x289b0,
  kRL_Blacksmith = 0x18002a,
  kRL_WaterfallBottle = 0x348ff,
  kRL_PyramidBottle = 0x3493b,
  kRL_RupeeNpcMoldormCave = 0x180010,
  kRL_RupeeNpcSwampCave = 0x180011,
  kRL_Library = 0x180012,
  kRL_Mushroom = 0x180013,
  kRL_Witch = 0x180014,
  kRL_MagicBat = 0x180015,
  kRL_EtherTablet = 0x180016,
  kRL_BombosTablet = 0x180017,
  kRL_HauntedGrove = 0x18014a,
  kRL_DesertTorch = 0x180160,
  kRL_GanonsTowerTorch = 0x180161,
  kRL_HeraBasementCage = 0x180162,
};

bool Rando_IsActive(void);
// Item for the location with the given address, or |vanilla| when not
// randomized. Progressive items are already resolved for the current inventory.
uint8 Rando_ItemAt(uint32 addr, uint8 vanilla);
// Item placed in the |ordinal|-th chest of dungeon/cave room |room|.
uint8 Rando_ChestItem(int room, int ordinal, uint8 vanilla);
uint8 Rando_HeartPieceIndoorItem(uint16 room, uint16 link_x, uint8 vanilla);
uint8 Rando_HeartPieceOutdoorItem(uint16 area, uint16 link_x, uint8 vanilla);
uint8 Rando_BossHeartItem(uint16 room, uint8 vanilla);
bool Rando_IsBossHeartRoom(uint16 room);
// Torch dash keys (Desert, GT) and the Hera basement key.
uint8 Rando_KeyDropItem(uint16 room, uint8 vanilla);

bool Rando_NpcFlag(int which);
void Rando_SetNpcFlag(int which);
bool Rando_NpcFlag2(int which);
void Rando_SetNpcFlag2(int which);

// Item receipt support (called from AncillaAdd_ItemReceipt).
// Returns true if the generic "store value" step must be skipped.
bool Rando_HandleReceiveItem(uint8 item);
int Rando_HeartBeepTimer(void);  // 0 = no beep
// Inventory screen: Y pressed on the given item slot. Returns true if handled.
bool Rando_InventorySwap(uint8 hud_slot);
// True if both items of a shared slot are owned, i.e. Y swaps them.
bool Rando_CanInventorySwap(uint8 hud_slot);
// Capacity upgrade by |steps| levels of 5 (bombs) / 5 (arrows), refilled to
// the new maximum. Sets dialogue_number[0] for messages 0x96/0x97.
void Rando_CapacityUpgrade(bool bombs, int steps);

// rando_itemgfx.c: item graphics built at runtime (kReceiveItemGfx codes from
// kRandoItemGfx_First on) and the item menu's Y-button badges.
enum { kRandoItemGfx_First = 0x39 };
bool RandoItemGfx_Build(uint8 gfx, uint8 *dst);
void RandoInvBadges_Draw(uint8 *pixels, int pitch, int width, int height);

// Dungeon prizes (pendants/crystals can be in any dungeon).
bool Rando_PrizeOwned(int palace, bool vanilla);
bool Rando_SkipCrystalCutscene(void);

// Tracker
enum { kTrack_Hidden, kTrack_Checked, kTrack_Available, kTrack_Unavailable };
void Rando_MarkChecked(uint32 addr);
void Rando_TrackerUpdate(void);
int Rando_TrackerState(int loc);
int Rando_TrackerItem(int loc);
bool RandoTracker_IsOpen(void);
void RandoTracker_Open(void);
void RandoTracker_Update(uint16 joypad);
void RandoTracker_Draw(uint8 *pixels, int pitch, int width, int height);
// Every frame: remembers Link's overworld position and reopens the tracker
// after the game's dungeon map was left with L/R. Returns true if it opened.
bool RandoTracker_Tick(void);
// The game's dungeon map was closed with R (forward) or L.
void RandoTracker_ReopenAfterDungeonMap(bool forward);
bool RandoTracker_ReopenPending(void);
// Black frames hiding the game screen between the tracker and the dungeon map.
bool RandoTracker_CoverScreen(void);
void RandoTracker_DrawCover(uint8 *pixels, int pitch, int width, int height);
bool Rando_MapPrizeIcon(int palace, uint8 *chr, uint8 *attr);
uint8 Rando_CrystalBit(int palace, uint8 vanilla);
uint8 Rando_BossFallingPrize(int palace, uint8 vanilla);
bool Rando_MapPrizeCollected(bool crystal_list, uint8 vanilla_bit, bool vanilla);
bool Rando_MedallionOpens(int area, uint8 medallion);
void Rando_PatchBgSheet(uint8 *dst, int gfx, int len);
void Rando_PatchRoomObjects(int room, uint8 *data, size_t max_len);
const uint8 *Rando_RoomLayout(int room, const uint8 *data, size_t max_len);
const uint8 *Rando_RoomChestTable(const uint8 *table, int size, int *out_size);
enum { kRandoFlag_Debug = 1 };
void Rando_InitNewSave(uint8 *sram, int32 seed, int preset, bool debug);
// Beginner preset: Standard world (the original opening: rain, uncle, escape).
bool Rando_IsStandard(void);
// The original game takes "sword level >= 2" to mean the story is past the
// Master Sword (Zelda gone from her cell and the sanctuary, the priest dying).
// In the randomizer the uncle can hand over a progressive sword, so during
// the escape this is false whatever sword Link has.
bool Rando_StoryPastMasterSword(void);
bool Rando_IsDebug(void);
// "Original (JP 1.0)" saves: the unmodified game marked with 'J','P' at
// kRandoSave_Magic. They and randomizer saves get the JP 1.0 glitches.
void Rando_MarkJp10Save(uint8 *sram);
bool Rando_SaveIsJp10(const uint8 *save);
bool Rando_SaveHasRando(const uint8 *save);
bool Rando_WantsJp10Glitches(void);  // for the save in RAM
void Rando_DebugTick(void);
void Rando_WarpToEntrance(uint8 entrance, bool dark_world);
// Debug warp menu (L+R in a debug save).
bool RandoWarp_IsOpen(void);
void RandoWarp_Open(void);
void RandoWarp_Update(uint16 joypad);
void RandoWarp_Draw(uint8 *pixels, int pitch, int width, int height);
bool Rando_LoadHintText(int msg, uint8 *dst);
int Rando_LoadDialogue(int msg, uint8 *out, int out_size);
// Randomizer-only dialogue (ids past the original game's messages).
enum { kRandoMsg_PondNoBottle = 0x1f0 };

// Settings menu shown after naming a new file.
void RandoMenu_Open(int slot);
bool RandoMenu_IsOpen(void);
void RandoMenu_Update(uint16 joypad);  // SNES joypad bits as passed to ZeldaRunFrame
void RandoMenu_Draw(uint8 *pixels, int pitch, int width, int height);
void RandoMenu_DrawFileSelect(uint8 *pixels, int pitch, int width, int height);
// Text for the file select screen ("C1234567" etc). Empty for original saves.
const char *Rando_SlotLabel(int slot);

#endif  // ZELDA3_RANDO_H_
