// Randomizer runtime (alttpr.com Default and Beginner presets): per-save item
// tables and the item receipt rules.
#include "rando.h"
#include "config.h"
#include "rando_vt.h"
#include "variables.h"
#include "zelda_rtl.h"
#include "hud.h"
#include "load_gfx.h"
#include "overworld.h"
#include "misc.h"
#include "player.h"
#include <string.h>
#include <stdio.h>
#ifdef __ANDROID__
#include "android_logging.h"
#endif

static VtResult g_result;
static bool g_result_valid;
static int32 g_loaded_seed;
static uint8 g_loaded_preset;
static bool g_loaded;

#define SAVE(off) (g_ram[0xF000 + (off)])

static bool SaveHasRando(const uint8 *save) {
  return save[kRandoSave_Magic] == 'R' && save[kRandoSave_Magic + 1] == 'Z' &&
         save[kRandoSave_Version] == kRandoSaveVersion;
}

static int32 ReadSeed(const uint8 *save) {
  return (int32)(save[kRandoSave_Seed] | save[kRandoSave_Seed + 1] << 8 |
                 save[kRandoSave_Seed + 2] << 16 | (uint32)save[kRandoSave_Seed + 3] << 24);
}

void Rando_MarkJp10Save(uint8 *sram) {
  sram[kRandoSave_Magic] = 'J';
  sram[kRandoSave_Magic + 1] = 'P';
}

bool Rando_SaveHasRando(const uint8 *save) {
  return SaveHasRando(save);
}

bool Rando_SaveIsJp10(const uint8 *save) {
  return save[kRandoSave_Magic] == 'J' && save[kRandoSave_Magic + 1] == 'P';
}

bool Rando_WantsJp10Glitches(void) {
  const uint8 *save = &g_ram[0xF000];
  return Rando_SaveIsJp10(save) || SaveHasRando(save);
}

bool Rando_IsActive(void) {
  const uint8 *save = &g_ram[0xF000];
  if (!SaveHasRando(save))
    return false;
  int32 seed = ReadSeed(save);
  uint8 preset = save[kRandoSave_Preset];
  if (!g_loaded || seed != g_loaded_seed || preset != g_loaded_preset) {
    g_loaded = true;
    g_loaded_seed = seed;
    g_loaded_preset = preset;
    g_result_valid = preset < kVtNumPresets && VtGen_Generate(seed, preset, &g_result);
    if (!g_result_valid)
      fprintf(stderr, "Rando: failed to generate seed %d (preset %d)\n", seed, preset);
  }
  return g_result_valid;
}

bool Rando_IsStandard(void) {
  return Rando_IsActive() && g_result.preset == kVtPreset_Beginner;
}

bool Rando_StoryPastMasterSword(void) {
  if (Rando_IsActive() && sram_progress_indicator < 2)
    return false;
  return link_sword_type >= 2;
}

static int LocationItem(const char *name) {
  int l = VtGen_FindLocation(name);
  return l >= 0 ? g_result.loc_item[l] : I_NONE;
}

// Palace index (cur_palace_index_x2 >> 1) of the current dungeon; sewers and
// Hyrule Castle count as the same dungeon.
static int CurrentPalace(void) {
  int p = BYTE(cur_palace_index_x2);
  if (p == 0xff)
    return -1;
  p >>= 1;
  return p == 1 ? 0 : p;
}

// Dungeon item ids (z3randomizer numbering): maps 0x70-0x7F, compasses
// 0x80-0x8F, big keys 0x90-0x9F (palace = 15 - low nibble), small keys
// 0xA0-0xAF (palace = low nibble).
static int DungeonItemPalace(uint8 item) {
  int p = (item >= 0xa0) ? (item & 0xf) : 15 - (item & 0xf);
  return p == 1 ? 0 : p;
}

// Converts progressive items to the concrete item for the current inventory,
// and dungeon items of the current dungeon to the plain key/map/etc.
static uint8 ResolveItem(uint8 item) {
  switch (item) {
  case 0x5e: {  // progressive sword
    int cur = link_sword_type == 0xff ? SAVE(kRandoSave_SmithSword) : link_sword_type;
    static const uint8 kSwords[4] = {0x49, 0x50, 0x02, 0x03};
    return kSwords[cur < 4 ? cur : 3];
  }
  case 0x5f: {  // progressive shield
    static const uint8 kShields[3] = {0x04, 0x05, 0x06};
    return kShields[link_shield_type < 3 ? link_shield_type : 2];
  }
  case 0x60:  // progressive armor
    return link_armor == 0 ? 0x22 : 0x23;
  case 0x61:  // progressive glove
    return link_item_gloves == 0 ? 0x1b : 0x1c;
  case 0x64:  // progressive bow
    return link_item_bow == 0 ? 0x3a : 0x3b;
  case 0x5a:  // nothing
    return 0x34;
  }
  if (item >= 0x70 && item < 0xb0 && DungeonItemPalace(item) == CurrentPalace()) {
    static const uint8 kGeneric[4] = {0x33, 0x25, 0x32, 0x24};
    return kGeneric[(item - 0x70) >> 4];
  }
  return item;
}

uint8 Rando_ItemAt(uint32 addr, uint8 vanilla) {
  if (!Rando_IsActive())
    return vanilla;
  for (int l = 0; l < kVtNumLocations; l++) {
    if (kVtLocations[l].address == addr) {
      int byte = VtItemByte(g_result.loc_item[l]);
      return byte >= 0 ? ResolveItem((uint8)byte) : vanilla;
    }
  }
  return vanilla;
}

// Rooms of the ROM chest table (0xE96C, 3 bytes per chest; item byte at
// 0xE96E + 3 * k). As in z3randomizer/alttpr, the unused entries 6/7 belong to
// the Pyramid Fairy (0x116) and 22/33 to the Waterfall Fairy (0x114).
static const uint16 kRomChestRooms[168] = {
  0x032, 0x055, 0x071, 0x0a8, 0x113, 0x0a9, 0x116, 0x116, 0x037, 0x036, 0x10b, 0x073,
  0x067, 0x07e, 0x058, 0x058, 0x057, 0x057, 0x01f, 0x07e, 0x09e, 0x077, 0x114, 0x0b9,
  0x074, 0x0b8, 0x104, 0x0fe, 0x075, 0x10c, 0x068, 0x085, 0x103, 0x114, 0x02e, 0x12d,
  0x0b3, 0x03f, 0x05f, 0x0ae, 0x087, 0x108, 0x106, 0x11c, 0x10a, 0x0aa, 0x027, 0x027,
  0x059, 0x0db, 0x0db, 0x0dc, 0x0cb, 0x065, 0x044, 0x045, 0x0b6, 0x024, 0x0b7, 0x0b7,
  0x0d6, 0x014, 0x0d5, 0x0d5, 0x0d5, 0x0d5, 0x004, 0x03a, 0x02a, 0x02a, 0x01a, 0x01a,
  0x01a, 0x00a, 0x06a, 0x06a, 0x02b, 0x019, 0x019, 0x009, 0x0c2, 0x0a2, 0x0c1, 0x0c3,
  0x0c3, 0x0d1, 0x0b3, 0x10d, 0x10d, 0x012, 0x0f8, 0x0f8, 0x105, 0x105, 0x105, 0x117,
  0x02f, 0x02f, 0x02f, 0x02f, 0x02f, 0x028, 0x046, 0x034, 0x035, 0x076, 0x076, 0x066,
  0x0d0, 0x0e0, 0x07b, 0x07b, 0x07b, 0x07b, 0x07c, 0x07c, 0x07c, 0x07c, 0x07d, 0x08b,
  0x08c, 0x08c, 0x08c, 0x08c, 0x08d, 0x09d, 0x09d, 0x09d, 0x09d, 0x01c, 0x01c, 0x01c,
  0x05b, 0x03d, 0x03d, 0x03d, 0x04d, 0x080, 0x072, 0x11d, 0x11d, 0x11d, 0x11d, 0x11d,
  0x11e, 0x11e, 0x11e, 0x11e, 0x0ef, 0x0ef, 0x0ef, 0x0ef, 0x0ef, 0x0ff, 0x0ff, 0x124,
  0x123, 0x123, 0x123, 0x123, 0x120, 0x03c, 0x03c, 0x03c, 0x03c, 0x011, 0x011, 0x011
};

uint8 Rando_ChestItem(int room, int ordinal, uint8 vanilla) {
  for (int k = 0; k < 168; k++) {
    if (kRomChestRooms[k] == room && ordinal-- == 0)
      return Rando_ItemAt(0xE96E + k * 3, vanilla);
  }
  return vanilla;
}

uint8 Rando_HeartPieceIndoorItem(uint16 room, uint16 link_x, uint8 vanilla) {
  uint32 a;
  switch (room) {
  case 0xe1: a = 0x180000; break;  // Lost woods hideout
  case 0xe2: a = 0x180001; break;  // Lumberjack tree
  case 0xea: a = 0x180002; break;  // Spectacle rock cave
  case 0x11b: a = (link_x >> 8 & 1) ? 0x180004 : 0x180003; break;  // Graveyard ledge / Cave 45
  case 0x126: a = 0x180005; break;  // Checkerboard cave
  case 0x127: a = 0x180006; break;  // Hammer pegs
  default: return vanilla;
  }
  return Rando_ItemAt(a, vanilla);
}

uint8 Rando_HeartPieceOutdoorItem(uint16 area, uint16 link_x, uint8 vanilla) {
  uint32 a;
  switch (area) {
  case 0x03: a = (link_x >= 0x762) ? 0x180140 : kRL_EtherTablet; break;
  case 0x05: a = 0x180141; break;  // Floating island
  case 0x28: a = 0x180142; break;  // Maze race
  case 0x2a: a = kRL_HauntedGrove; break;
  case 0x30: a = (link_x < 0x200) ? 0x180143 : kRL_BombosTablet; break;
  case 0x35: a = 0x180144; break;  // Lake hylia island
  case 0x3b: a = 0x180145; break;  // Sunken treasure
  case 0x42: case 0x4a: a = 0x180146; break;  // Bumper cave
  case 0x5b: a = 0x180147; break;  // Pyramid
  case 0x68: a = 0x180148; break;  // Digging game
  case 0x81: a = 0x180149; break;  // Zora's ledge
  default: return vanilla;
  }
  return Rando_ItemAt(a, vanilla);
}

static const uint16 kBossHeartRooms[10] = {0xc8, 0x33, 0x07, 0x5a, 0x06, 0x29, 0xac, 0xde, 0x90, 0xa4};

uint8 Rando_BossHeartItem(uint16 room, uint8 vanilla) {
  for (int i = 0; i < 10; i++)
    if (kBossHeartRooms[i] == room)
      return Rando_ItemAt(0x180150 + i, vanilla);
  return vanilla;
}

bool Rando_IsBossHeartRoom(uint16 room) {
  for (int i = 0; i < 10; i++)
    if (kBossHeartRooms[i] == room)
      return true;
  return false;
}

uint8 Rando_KeyDropItem(uint16 room, uint8 vanilla) {
  switch (room) {
  case 0x73: return Rando_ItemAt(kRL_DesertTorch, vanilla);
  case 0x8c: return Rando_ItemAt(kRL_GanonsTowerTorch, vanilla);
  case 0x87: return Rando_ItemAt(kRL_HeraBasementCage, vanilla);
  }
  return vanilla;
}

bool Rando_NpcFlag(int which) {
  return (SAVE(kRandoSave_NpcFlags) & which) != 0;
}
void Rando_SetNpcFlag(int which) {
  SAVE(kRandoSave_NpcFlags) |= which;
}
bool Rando_NpcFlag2(int which) {
  return (SAVE(kRandoSave_NpcFlags2) & which) != 0;
}
void Rando_SetNpcFlag2(int which) {
  SAVE(kRandoSave_NpcFlags2) |= which;
}

int Rando_HeartBeepTimer(void) {
  return 32;
}

// Store |level| into |*slot| unless that would be a downgrade.
static void NoDowngrade(uint8 *slot, uint8 level) {
  if (*slot < level)
    *slot = level;
}

static void SwordUpgrade(uint8 level) {
  // 0xff means the smiths are holding the sword.
  if (link_sword_type == 0xff || link_sword_type < level)
    link_sword_type = level;
}

// Bomb capacity 10..40 in steps of 5, then 50 (kMaxBombsForLevel); arrows
// 30..70. The hex values are for the decimal number in messages 0x96/0x97.
void Rando_CapacityUpgrade(bool bombs, int steps) {
  static const uint8 kMaxBombsHex[8] = {0x10, 0x15, 0x20, 0x25, 0x30, 0x35, 0x40, 0x50};
  static const uint8 kMaxArrowsHex[8] = {0x30, 0x35, 0x40, 0x45, 0x50, 0x55, 0x60, 0x70};
  uint8 *level = bombs ? &link_bomb_upgrades : &link_arrow_upgrades;
  *level = (*level + steps > 7) ? 7 : *level + steps;
  if (bombs)
    dialogue_number[0] = link_bomb_filler = kMaxBombsHex[*level];
  else
    dialogue_number[0] = link_arrow_filler = kMaxArrowsHex[*level];
  Hud_RefreshIcon();
}

static uint16 DungeonMask(int palace) {
  return palace < 2 ? 0xc000 : 0x8000 >> palace;
}

bool Rando_HandleReceiveItem(uint8 j) {
  uint8 *swap = &SAVE(kRandoSave_InvSwap), *swap2 = &SAVE(kRandoSave_InvSwap2);
  if (j >= 0x70 && j < 0xb0) {
    // Dungeon item for a dungeon other than the current one.
    int p = DungeonItemPalace(j);
    switch ((j - 0x70) >> 4) {
    case 0: link_dungeon_map |= DungeonMask(p); break;
    case 1: link_compass |= DungeonMask(p); break;
    case 2: link_bigkey |= DungeonMask(p); break;
    case 3: link_keys_earned_per_dungeon[p]++; break;
    }
    Hud_RefreshIcon();
    return true;
  }
  switch (j) {
  case 0x00: case 0x49:
    SwordUpgrade(1);
    return true;
  case 0x01: case 0x50:
    SwordUpgrade(2);
    Overworld_SetSongList();
    return true;
  case 0x02: SwordUpgrade(3); return true;
  case 0x03: SwordUpgrade(4); return true;
  case 0x04: NoDowngrade(&link_shield_type, 1); return true;
  case 0x05: NoDowngrade(&link_shield_type, 2); return true;
  case 0x06: NoDowngrade(&link_shield_type, 3); return true;
  case 0x22: NoDowngrade(&link_armor, 1); return true;
  case 0x23: NoDowngrade(&link_armor, 2); return true;
  case 0x1b: case 0x1c:
    NoDowngrade(&link_item_gloves, j == 0x1b ? 1 : 2);
    Palette_UpdateGlovesColor();
    return true;
  case 0x0b: case 0x3a:
    *swap2 |= 0x80;
    NoDowngrade(&link_item_bow, link_num_arrows ? 2 : 1);
    return true;
  case 0x3b:
    *swap2 |= 0x40;
    NoDowngrade(&link_item_bow, link_num_arrows ? 4 : 3);
    return true;
  case 0x0c: case 0x2a:
    *swap |= (j == 0x0c) ? 0x80 : 0x40;
    if (!link_item_boomerang)
      link_item_boomerang = (j == 0x0c) ? 1 : 2;
    return true;
  case 0x29: case 0x0d:
    *swap |= (j == 0x29) ? 0x20 : 0x10;
    if (!link_item_mushroom)
      link_item_mushroom = (j == 0x29) ? 1 : 2;
    Hud_RefreshIcon();
    return true;
  case 0x13:
    *swap |= 0x04;
    if (!link_item_flute)
      link_item_flute = 1;
    return true;
  case 0x14: case 0x4a:
    *swap |= (j == 0x14) ? 0x02 : 0x01;
    if (link_item_flute != 1)
      NoDowngrade(&link_item_flute, j == 0x14 ? 2 : 3);
    return true;
  case 0x4c:
    link_bomb_upgrades = 7;
    link_bomb_filler = 50;
    return true;
  case 0x4d:
    link_arrow_upgrades = 7;
    link_arrow_filler = 70;
    return true;
  case 0x51: case 0x52:  // bomb capacity +5 / +10
    Rando_CapacityUpgrade(true, j == 0x51 ? 1 : 2);
    return true;
  case 0x53: case 0x54:  // arrow capacity +5 / +10
    Rando_CapacityUpgrade(false, j == 0x53 ? 1 : 2);
    return true;
  case 0x4e: case 0x4f:
    NoDowngrade(&link_magic_consumption, j == 0x4e ? 1 : 2);
    link_magic_filler = 0x80;
    return true;
  case 0x17:
    sound_effect_2 = 0x2d | Link_CalculateSfxPan();  // heart piece chime
    // The 4th piece is turned into a heart container by Ancilla22_ItemReceipt.
    link_heart_pieces = (link_heart_pieces + 1) & 3;
    return true;
  }
  return false;
}

bool Rando_CanInventorySwap(uint8 hud_slot) {
  if (!Rando_IsActive())
    return false;
  uint8 swap = SAVE(kRandoSave_InvSwap), swap2 = SAVE(kRandoSave_InvSwap2);
  switch (hud_slot) {
  case 1: return (swap2 & 0xc0) == 0xc0;            // bow / silver bow
  case 2: return (swap & 0xc0) == 0xc0;             // blue / red boomerang
  case 5: return (swap & 0x30) == 0x30;             // mushroom / powder
  case 13: return (swap & 0x04) && (swap & 0x03);   // shovel / flute
  }
  return false;
}

bool Rando_InventorySwap(uint8 hud_slot) {
  if (!Rando_CanInventorySwap(hud_slot))
    return false;
  uint8 swap = SAVE(kRandoSave_InvSwap);
  switch (hud_slot) {
  case 1:  // bow
    link_item_bow = ((link_item_bow - 1) ^ 2) + 1;
    return true;
  case 2:  // boomerang
    link_item_boomerang ^= 3;
    return true;
  case 5:  // mushroom / powder
    link_item_mushroom ^= 3;
    return true;
  case 13:  // shovel / flute
    if (link_item_flute != 1)
      link_item_flute = 1;
    else
      link_item_flute = (swap & 0x01) ? 3 : 2;
    return true;
  }
  return false;
}

// ---------------------------------------------------------------------------
// Dungeon prizes. Pendants and crystals can be in any of the 10 dungeons.
static const char *const kPrizeLocations[14] = {
  NULL, NULL, "Eastern Palace - Prize", "Desert Palace - Prize", NULL,
  "Swamp Palace - Prize", "Palace of Darkness - Prize", "Misery Mire - Prize",
  "Skull Woods - Prize", "Ice Palace - Prize", "Tower of Hera - Prize",
  "Thieves' Town - Prize", "Turtle Rock - Prize", NULL,
};

// Returns the prize of a dungeon: bit in link_which_pendants (crystal=false)
// or link_has_crystals (crystal=true). Returns 0 if not randomized.
static uint8 PrizeOf(int palace, bool *crystal) {
  *crystal = false;
  if (palace < 0 || palace >= 14 || !kPrizeLocations[palace] || !Rando_IsActive())
    return 0;
  int it = LocationItem(kPrizeLocations[palace]);
  switch (it) {
  case I_PendantOfCourage: return 4;
  case I_PendantOfWisdom: return 1;
  case I_PendantOfPower: return 2;
  }
  *crystal = true;
  switch (it) {
  case I_Crystal1: return 0x02;
  case I_Crystal2: return 0x10;
  case I_Crystal3: return 0x40;
  case I_Crystal4: return 0x20;
  case I_Crystal5: return 0x04;
  case I_Crystal6: return 0x01;
  case I_Crystal7: return 0x08;
  }
  *crystal = false;
  return 0;
}

// Randomizer games skip the crystal maiden cutscene in every dungeon.
bool Rando_SkipCrystalCutscene(void) {
  return Rando_IsActive() && player_is_indoors;
}

bool Rando_PrizeOwned(int palace, bool vanilla) {
  bool crystal;
  uint8 bit = PrizeOf(palace, &crystal);
  if (!bit)
    return vanilla;
  return ((crystal ? link_has_crystals : link_which_pendants) & bit) != 0;
}

uint8 Rando_CrystalBit(int palace, uint8 vanilla) {
  bool crystal;
  uint8 bit = PrizeOf(palace, &crystal);
  return bit ? (crystal ? bit : 0) : vanilla;
}

// Index into kFallingItem_Type for a boss prize.
uint8 Rando_BossFallingPrize(int palace, uint8 vanilla) {
  bool crystal;
  uint8 bit = PrizeOf(palace, &crystal);
  if (!bit)
    return vanilla;
  if (crystal)
    return 6;
  return bit == 4 ? 1 : bit == 2 ? 2 : 3;  // green 0x37, blue 0x39, red 0x38
}

// World map: the map lists dungeons by their vanilla prize bit. Returns true
// if the prize of that dungeon has been collected.
bool Rando_MapPrizeCollected(bool crystal_list, uint8 vanilla_bit, bool vanilla) {
  extern const uint8 kDungeonCrystalPendantBit[];
  if (!Rando_IsActive())
    return vanilla;
  static const uint8 kCrystalPalaces[7] = {5, 6, 7, 8, 9, 11, 12};
  static const uint8 kPendantPalaces[3] = {2, 3, 10};
  const uint8 *list = crystal_list ? kCrystalPalaces : kPendantPalaces;
  for (int i = 0; i < (crystal_list ? 7 : 3); i++)
    if (kDungeonCrystalPendantBit[list[i]] == vanilla_bit)
      return Rando_PrizeOwned(list[i], vanilla);
  return vanilla;
}

bool Rando_MedallionOpens(int area, uint8 medallion) {
  if (!Rando_IsActive())
    return area == 0x70 ? medallion == 0x10 : medallion == 0x11;
  int it = LocationItem(area == 0x70 ? "Misery Mire Medallion" : "Turtle Rock Medallion");
  return VtItemByte(it) == medallion;
}

// Entrance symbols of Misery Mire (bg sheet 50, Ether in vanilla) and Turtle
// Rock (bg sheet 96, Quake in vanilla) show the seed's medallion, as on
// alttpr. Each variant is stored as an XOR delta over the two 8x8 symbol
// tiles (3bpp, 24 bytes each), from the alternate sheets of z3randomizer
// (MIT licence, (c) Equilateral IT).
static const uint8 kMedallionSymbolDelta[4][48] = {
  // Mire, Bombos
  {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x78, 0x00, 0x9c, 0x00, 0x34,
   0x00, 0x00, 0x00, 0x00, 0x00, 0x78, 0x9c, 0x34, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x07,
   0x00, 0x05, 0x00, 0x07, 0x00, 0x02, 0x00, 0x04, 0x00, 0x00, 0x02, 0x07, 0x05, 0x07, 0x02, 0x04},
  // Mire, Quake
  {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0xc8,
   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0xc8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01,
   0x00, 0x03, 0x00, 0x03, 0x00, 0x01, 0x00, 0x08, 0x00, 0x00, 0x01, 0x01, 0x03, 0x03, 0x01, 0x08},
  // Turtle Rock, Bombos
  {0x00, 0x00, 0x00, 0x00, 0x03, 0x03, 0x06, 0x06, 0x06, 0x06, 0x04, 0x04, 0x03, 0x03, 0x0c, 0x0c,
   0x00, 0x00, 0x03, 0x06, 0x06, 0x04, 0x03, 0x0c, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
   0x00, 0x00, 0x78, 0x78, 0x8c, 0x8c, 0xfc, 0xfc, 0x00, 0x00, 0x00, 0x00, 0x00, 0x78, 0x8c, 0xfc},
  // Turtle Rock, Ether
  {0x00, 0x00, 0x00, 0x00, 0x01, 0x01, 0x01, 0x01, 0x03, 0x03, 0x03, 0x03, 0x01, 0x01, 0x08, 0x08,
   0x00, 0x00, 0x01, 0x01, 0x03, 0x03, 0x01, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
   0x00, 0x00, 0x00, 0x00, 0x10, 0x10, 0xc8, 0xc8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0xc8},
};

void Rando_PatchBgSheet(uint8 *dst, int gfx, int len) {
  if ((gfx != 50 && gfx != 96) || len != 0x600 || !Rando_IsActive())
    return;
  bool mire = (gfx == 50);
  int it = LocationItem(mire ? "Misery Mire Medallion" : "Turtle Rock Medallion");
  int v;
  if (it == I_Bombos)
    v = mire ? 0 : 2;
  else if (mire && it == I_Quake)
    v = 1;
  else if (!mire && it == I_Ether)
    v = 3;
  else
    return;  // vanilla medallion (or none): sheet is already right
  static const uint8 kTiles[2][2] = {{0x2c, 0x3c}, {0x1e, 0x1f}};
  const uint8 *d = kMedallionSymbolDelta[v];
  for (int t = 0; t < 2; t++)
    for (int i = 0; i < 24; i++)
      dst[kTiles[!mire][t] * 24 + i] ^= d[t * 24 + i];
}

// Six-byte object swaps of alttpr, undone again for non-randomizer saves:
// Pyramid Fairy gets two chests (z3randomizer), and the Capacity Upgrade
// fountain loses its two statues to make room for the shop (Rom::setHyliaFairyShop).
static const struct { uint16 room; uint8 orig[6], rando[6]; } kRoomObjectPatches[] = {
  {0x116, {0xA8, 0xB8, 0x3D, 0xD0, 0xB8, 0x3D}, {0xB1, 0xC6, 0xF9, 0xC9, 0xC6, 0xF9}},
  {0x115, {0xFC, 0x94, 0xE4, 0xFD, 0x34, 0xE4}, {0x1A, 0x1E, 0x01, 0x1A, 0x1E, 0x01}},
};

void Rando_PatchRoomObjects(int room, uint8 *data, size_t max_len) {
  int p = 0;
  while (kRoomObjectPatches[p].room != room)
    if (++p == sizeof(kRoomObjectPatches) / sizeof(kRoomObjectPatches[0]))
      return;
  bool rando = Rando_IsActive();
  const uint8 *from = rando ? kRoomObjectPatches[p].orig : kRoomObjectPatches[p].rando;
  const uint8 *to = rando ? kRoomObjectPatches[p].rando : kRoomObjectPatches[p].orig;
  for (size_t i = 0; i + 6 <= max_len; i++) {
    if (!memcmp(data + i, from, 6)) {
      memcpy(data + i, to, 6);
      return;
    }
    if (!memcmp(data + i, to, 6))
      return;
  }
}

// Waterfall of Wishing (room 0x114): alttpr's Rom::setWishingWellChests remodels
// the room to hold two chests. Stored as edits of the original 205-byte layout
// (offsets into the original; |old| is checked before anything is changed).
typedef struct { uint8 pos, del, ins; uint8 old[6], new_[6]; } RoomEdit;
static const RoomEdit kWaterfallEdits[] = {
  {12, 1, 1, {0xb0}, {0xb1}},
  {16, 1, 1, {0x01}, {0x81}},
  {18, 1, 1, {0xd2}, {0xda}},
  {20, 3, 0, {0xfc, 0xbd, 0x05}, {0}},
  {30, 1, 1, {0xb0}, {0xb1}},
  {33, 1, 1, {0xd2}, {0xda}},
  {37, 4, 1, {0x03, 0xfd, 0x1d, 0x07}, {0x83}},
  {59, 6, 6, {0x28, 0xb8, 0x3d, 0x50, 0xb8, 0x3d}, {0x31, 0xc6, 0xf9, 0x49, 0xc6, 0xf9}},
  {75, 1, 1, {0xe1}, {0xe8}},
  {78, 1, 1, {0xe1}, {0xe8}},
  {191, 0, 6, {0}, {0xfc, 0xbd, 0x85, 0xfd, 0x1d, 0x87}},
};
enum { kWaterfallRoomLen = 205 };

const uint8 *Rando_RoomLayout(int room, const uint8 *data, size_t max_len) {
  static uint8 patched[kWaterfallRoomLen];
  static int state;  // 0 untried, 1 ok, -1 layout did not match
  if (room != 0x114 || !Rando_IsActive())
    return data;
  if (state == 0) {
    state = -1;
    if (max_len < kWaterfallRoomLen || data[kWaterfallRoomLen - 2] != 0xff || data[kWaterfallRoomLen - 1] != 0xff)
      return data;
    size_t n = 0, src = 0;
    for (size_t e = 0; e < sizeof(kWaterfallEdits) / sizeof(kWaterfallEdits[0]); e++) {
      const RoomEdit *ed = &kWaterfallEdits[e];
      if (memcmp(data + ed->pos, ed->old, ed->del))
        return data;
      memcpy(patched + n, data + src, ed->pos - src);
      n += ed->pos - src;
      memcpy(patched + n, ed->new_, ed->ins);
      n += ed->ins;
      src = ed->pos + ed->del;
    }
    memcpy(patched + n, data + src, kWaterfallRoomLen - src);
    n += kWaterfallRoomLen - src;
    if (n != kWaterfallRoomLen)
      return data;
    state = 1;
  }
  return state == 1 ? patched : data;
}

// The room chest table (kDungeonRoomChests: room word, item) only has the
// original game's chests. Randomizer saves add the two Pyramid Fairy and the
// two Waterfall Fairy chests; their items come from Rando_ChestItem.
const uint8 *Rando_RoomChestTable(const uint8 *table, int size, int *out_size) {
  static uint8 buf[600];
  static const uint8 kExtra[] = {0x16, 0x01, 0x08, 0x16, 0x01, 0x25, 0x14, 0x01, 0x12, 0x14, 0x01, 0x12};
  *out_size = size;
  if (!Rando_IsActive() || size + (int)sizeof(kExtra) > (int)sizeof(buf))
    return table;
  memcpy(buf, table, size);
  memcpy(buf + size, kExtra, sizeof(kExtra));
  *out_size = size + sizeof(kExtra);
  return buf;
}

// Initial save contents for a new randomizer file. Default preset: Open mode,
// after the escape. Beginner: the original opening, with the uncle's sword
// from the start (mode.weapons = assured). |debug| (Default only) gives Link
// every item (dungeon prizes and keys still have to be found).
void Rando_InitNewSave(uint8 *sram, int32 seed, int preset, bool debug) {
  sram[kRandoSave_Magic] = 'R';
  sram[kRandoSave_Magic + 1] = 'Z';
  sram[kRandoSave_Version] = kRandoSaveVersion;
  sram[kRandoSave_Seed + 0] = seed;
  sram[kRandoSave_Seed + 1] = seed >> 8;
  sram[kRandoSave_Seed + 2] = seed >> 16;
  sram[kRandoSave_Seed + 3] = seed >> 24;
  sram[kRandoSave_Preset] = preset;
  if (preset == kVtPreset_Beginner) {
    sram[kRandoSave_Flags] = 0;
    sram[0x359] = 1;  // fighter's sword
    return;
  }
  sram[kRandoSave_Flags] = debug ? kRandoFlag_Debug : 0;
  sram[0x280 + 0x1b] |= 0x20;  // castle gate open
  sram[0x3c5] = 2;             // progress: after the escape
  sram[0x3c6] = 0x14;          // uncle left the house, zelda in sanctuary
  sram[0x3c8] = 1;             // starting entrance
  if (debug) {
    static const struct { uint16 offs; uint8 val; } kItems[] = {
      {0x340, 4},     // silver bow (with arrows)
      {0x341, 2},     // red boomerang
      {0x342, 1},     // hookshot
      {0x343, 50},    // bombs
      {0x344, 2},     // magic powder
      {0x345, 1}, {0x346, 1},              // fire rod, ice rod
      {0x347, 1}, {0x348, 1}, {0x349, 1},  // bombos, ether, quake
      {0x34a, 1}, {0x34b, 1},              // lamp, hammer
      {0x34c, 3},     // active flute
      {0x34d, 1}, {0x34e, 1},              // net, book
      {0x34f, 1},     // selected bottle
      {0x350, 1}, {0x351, 1}, {0x352, 1},  // somaria, byrna, cape
      {0x353, 2},     // mirror
      {0x354, 2},     // titan's mitt
      {0x355, 1}, {0x356, 1}, {0x357, 1},  // boots, flippers, moon pearl
      {0x359, 3},     // tempered sword
      {0x35a, 3},     // mirror shield
      {0x35b, 2},     // red mail
      {0x35c, 3}, {0x35d, 3}, {0x35e, 6}, {0x35f, 6},  // bottles: red potions, fairies
      {0x36c, 0xa0}, {0x36d, 0xa0},        // 20 hearts
      {0x36e, 0x80},  // magic
      {0x370, 7}, {0x371, 7},              // max bomb / arrow capacity
      {0x377, 70},    // arrows
      {0x37b, 2},     // quarter magic
      {0x379, 0xfe},  // abilities incl. dash and swim
      {0x412, 0xf7}, {0x414, 0xc0},        // item swap: own everything
    };
    for (size_t i = 0; i < sizeof(kItems) / sizeof(kItems[0]); i++)
      sram[kItems[i].offs] = kItems[i].val;
    WORD(sram[0x360]) = 999;  // rupees
    WORD(sram[0x362]) = 999;
  }
}

bool Rando_IsDebug(void) {
  if (g_config.rando_disable_debug)
    return false;
  return Rando_IsActive() && (SAVE(kRandoSave_Flags) & kRandoFlag_Debug);
}

// Called once per frame while playing a debug save: Link can't run out of
// health or magic.
void Rando_DebugTick(void) {
  if (!Rando_IsDebug())
    return;
  if (link_health_current && link_health_current < link_health_capacity)
    link_health_current = link_health_capacity;
  link_magic_power = 0x80;
}

// Dungeon warp (debug saves): same transition as walking through the door.
void Rando_WarpToEntrance(uint8 entrance, bool dark_world) {
  savegame_is_darkworld = dark_world ? 0x40 : 0;
  follower_indicator = 0;
  which_entrance = entrance;
  link_auxiliary_state = 0;
  link_incapacitated_timer = 0;
  main_module_index = 15;
  saved_module_for_menu = 6;
  submodule_index = 0;
  subsubmodule_index = 0;
}

// ---------------------------------------------------------------------------
// Hints on telepathic tiles

static const char *HintFor(int msg) {
  if (!Rando_IsActive())
    return NULL;
  if (msg == kRandoMsg_PondNoBottle)
    return "Whoa, bucko!\nNo empty bottles.";
  for (int i = 0; i < kVtNumHintTiles; i++)
    if (g_result.hint_msg[i] == msg && g_result.hint_text[i][0])
      return g_result.hint_text[i];
  return NULL;
}

// Encodes one character in the US text alphabet. Returns bytes written.
static int EncodeChar(const char *s, int *consumed, uint8 *dst) {
  unsigned char c = (unsigned char)s[0];
  *consumed = 1;
  if (c >= 'A' && c <= 'Z') return dst[0] = c - 'A', 1;
  if (c >= 'a' && c <= 'z') return dst[0] = 26 + c - 'a', 1;
  if (c >= '0' && c <= '9') return dst[0] = 52 + c - '0', 1;
  switch (c) {
  case '!': return dst[0] = 62, 1;
  case '?': return dst[0] = 63, 1;
  case '-': return dst[0] = 64, 1;
  case '.':
    if (s[1] == '.' && s[2] == '.') return *consumed = 3, dst[0] = 67, 1;
    return dst[0] = 65, 1;
  case ',': return dst[0] = 66, 1;
  case '>': return dst[0] = 74, dst[1] = 75, 2;  // Link's face
  case '(': return dst[0] = 69, 1;
  case ')': return dst[0] = 70, 1;
  case '"': return dst[0] = 76, 1;
  case '\'': return dst[0] = 81, 1;
  case ' ': return dst[0] = 89, 1;
  case '<': return dst[0] = 90, 1;
  }
  return 0;
}

// alttpr.com's NPC text for randomizer saves (rando_vt_text.c). Returns the
// length of the US-format message written to out, or 0 for the game's text.
int Rando_LoadDialogue(int msg, uint8 *out, int out_size) {
  if (!Rando_IsActive())
    return 0;
  return VtText_ForMessage(&g_result, msg, out, out_size);
}

// Fills the decoded text buffer for a hint message. Returns false if this
// message has no hint.
bool Rando_LoadHintText(int msg, uint8 *dst) {
  const char *text = HintFor(msg);
  if (!text)
    return false;
  // Word wrap to 19 columns like Dialog::convertDialogCompressed.
  char lines[16][24];
  int nlines = 0;
  const char *p = text;
  while (*p && nlines < 16) {
    const char *eol = strchr(p, '\n');
    int len = eol ? (int)(eol - p) : (int)strlen(p);
    while (len > 0 && nlines < 16) {
      int take = len;
      if (take > 19) {
        take = 19;
        while (take > 0 && p[take] != ' ') take--;
        if (take == 0) take = 19;
      }
      memcpy(lines[nlines], p, take);
      lines[nlines][take] = 0;
      nlines++;
      p += take, len -= take;
      while (len > 0 && *p == ' ') p++, len--;
    }
    p = eol ? eol + 1 : p + len;
    if (!eol) break;
  }
  uint8 *d = dst;
  for (int i = 0; i < nlines; i++) {
    if (i == 1) *d++ = 0x75;
    else if (i == 2) *d++ = 0x76;
    else if (i >= 3) *d++ = 0x73;
    for (const char *s = lines[i]; *s;) {
      int used;
      d += EncodeChar(s, &used, d);
      s += used;
    }
    if ((i + 1) % 3 == 0 && i + 1 < nlines)
      *d++ = 0x7e;
  }
  *d = 0x7f;
  return true;
}

// World map: icon of the prize held by a dungeon, or false if there is none
// or it has been collected. Uses the original game's map icons
// (0x6038 green pendant, 0x6032 red, 0x6034 blue, 0x6434 crystal).
bool Rando_MapPrizeIcon(int palace, uint8 *chr, uint8 *attr) {
  bool crystal;
  uint8 bit = PrizeOf(palace, &crystal);
  if (!bit || ((crystal ? link_has_crystals : link_which_pendants) & bit))
    return false;
  if (crystal) {
    *chr = 0x34;
    *attr = 0x64;
  } else {
    *chr = bit == 4 ? 0x38 : bit == 1 ? 0x32 : 0x34;  // courage / wisdom / power
    *attr = 0x60;
  }
  return true;
}


// ---------------------------------------------------------------------------
// Tracker support: which locations have been checked and which are reachable.

// Room flags in the in-room layout (dung_savegame_state_bits): chests 0x100-0x2000,
// heart pieces/keys 0x2000/0x4000, boss 0x8000. The saved copy is the same bits >> 4.
static uint16 RoomBits(int room) {
  if (player_is_indoors && dungeon_room_index == room)
    return dung_savegame_state_bits;
  return (save_dung_info[room] & 0xff0) << 4;
}

static bool CheckedBit(int idx) {
  return (SAVE(kRandoSave_Checked + (idx >> 3)) >> (idx & 7)) & 1;
}

void Rando_MarkChecked(uint32 addr) {
  if (!Rando_IsActive())
    return;
  for (int l = 0; l < kVtNumLocations; l++)
    if (kVtLocations[l].address == addr)
      SAVE(kRandoSave_Checked + (l >> 3)) |= 1 << (l & 7);
}

// Returns true if the location's item has been collected.
static bool LocationChecked(int l) {
  static const uint16 kChestOpenMasks[6] = {0x100, 0x200, 0x400, 0x800, 0x1000, 0x2000};
  uint32 a = kVtLocations[l].address;
  if (CheckedBit(l))
    return true;
  int type = kVtLocations[l].type;
  if (type == LT_Prize_Crystal || type == LT_Prize_Pendant) {
    for (int p = 0; p < 14; p++)
      if (kPrizeLocations[p] && !strcmp(kPrizeLocations[p], kVtLocations[l].name))
        return Rando_PrizeOwned(p, false);
    return false;
  }
  if (a >= 0xE96E && a < 0xE96E + 168 * 3 && (a - 0xE96E) % 3 == 0) {
    int k = (a - 0xE96E) / 3, room = kRomChestRooms[k], ordinal = 0;
    for (int i = 0; i < k; i++)
      ordinal += kRomChestRooms[i] == room;
    return ordinal < 6 && (RoomBits(room) & kChestOpenMasks[ordinal]);
  }
  if (a >= 0x180150 && a <= 0x180159) {
    static const uint16 kRooms[10] = {0xc8, 0x33, 0x07, 0x5a, 0x06, 0x29, 0xac, 0xde, 0x90, 0xa4};
    return (RoomBits(kRooms[a - 0x180150]) & 0x8000) != 0;
  }
  if (a >= 0x180140 && a <= 0x180149) {
    static const uint8 kAreas[10] = {0x03, 0x05, 0x28, 0x30, 0x35, 0x3b, 0x4a, 0x5b, 0x68, 0x81};
    return (save_ow_event_info[kAreas[a - 0x180140]] & 0x40) != 0;
  }
  switch (a) {
  case 0x180000: return (RoomBits(0xe1) & 0x6000) != 0;
  case 0x180001: return (RoomBits(0xe2) & 0x6000) != 0;
  case 0x180002: return (RoomBits(0xea) & 0x6000) != 0;
  case 0x180003: return (RoomBits(0x11b) & 0x4000) != 0;
  case 0x180004: return (RoomBits(0x11b) & 0x2000) != 0;
  case 0x180005: return (RoomBits(0x126) & 0x6000) != 0;
  case 0x180006: return (RoomBits(0x127) & 0x6000) != 0;
  case kRL_Uncle: return (sram_progress_flags & 1) != 0;
  case kRL_BottleVendor: return (sram_progress_indicator_3 & 2) != 0;
  case kRL_PurpleChest: return (sram_progress_indicator_3 & 0x10) != 0;
  case kRL_Hobo: return (sram_progress_indicator_3 & 1) != 0;
  case kRL_Sahasrahla: return Rando_NpcFlag(kRandoNpc_Sahasrahla);
  case kRL_FluteBoy: return Rando_NpcFlag(kRandoNpc_TreeKid);
  case kRL_SickKid: return Rando_NpcFlag(kRandoNpc_SickKid);
  case kRL_Catfish: return Rando_NpcFlag(kRandoNpc_Catfish);
  case kRL_KingZora: return Rando_NpcFlag(kRandoNpc_ZoraKing);
  case kRL_OldMan: return Rando_NpcFlag(kRandoNpc_OldMan);
  case kRL_Library: return Rando_NpcFlag(kRandoNpc_Library);
  case kRL_Pedestal: return (save_ow_event_info[0x80] & 0x40) != 0;
  case kRL_Blacksmith: return Rando_NpcFlag2(kRandoNpc2_SmithSword);
  case kRL_Mushroom: return Rando_NpcFlag2(kRandoNpc2_Mushroom);
  case kRL_Witch: return Rando_NpcFlag2(kRandoNpc2_Powder);
  case kRL_MagicBat: return Rando_NpcFlag2(kRandoNpc2_MagicBat);
  case kRL_EtherTablet: return Rando_NpcFlag2(kRandoNpc2_EtherTablet);
  case kRL_BombosTablet: return Rando_NpcFlag2(kRandoNpc2_BombosTablet);
  case kRL_RupeeNpcMoldormCave: return (RoomBits(0x123) & 0x4000) != 0;
  case kRL_RupeeNpcSwampCave: return (RoomBits(0x11e) & 0x4000) != 0;
  }
  return false;
}

// The logical inventory, built from what Link actually has.
static void BuildHave(int16 *have) {
  memset(have, 0, sizeof(int16) * I_COUNT);
  uint8 swap = SAVE(kRandoSave_InvSwap);
  int sword = link_sword_type == 0xff ? SAVE(kRandoSave_SmithSword) : link_sword_type;
  have[I_ProgressiveSword] = sword > 4 ? 4 : sword;
  if (g_result.preset == kVtPreset_Beginner && sword > 0) {
    // The first sword is the uncle's (precollected UncleSword).
    have[I_UncleSword] = 1;
    have[I_ProgressiveSword]--;
  }
  have[I_ProgressiveShield] = link_shield_type;
  have[I_ProgressiveArmor] = link_armor;
  have[I_ProgressiveGlove] = link_item_gloves;
  have[I_ProgressiveBow] = link_item_bow >= 3 ? 2 : link_item_bow ? 1 : 0;
  have[I_Hookshot] = link_item_hookshot != 0;
  have[I_FireRod] = link_item_fire_rod != 0;
  have[I_IceRod] = link_item_ice_rod != 0;
  have[I_Bombos] = link_item_bombos_medallion != 0;
  have[I_Ether] = link_item_ether_medallion != 0;
  have[I_Quake] = link_item_quake_medallion != 0;
  have[I_Lamp] = link_item_torch != 0;
  have[I_Hammer] = link_item_hammer != 0;
  have[I_BugCatchingNet] = link_item_bug_net != 0;
  have[I_BookOfMudora] = link_item_book_of_mudora != 0;
  have[I_CaneOfSomaria] = link_item_cane_somaria != 0;
  have[I_CaneOfByrna] = link_item_cane_byrna != 0;
  have[I_Cape] = link_item_cape != 0;
  have[I_MagicMirror] = link_item_mirror >= 2;
  have[I_PegasusBoots] = link_item_boots != 0;
  have[I_Flippers] = link_item_flippers != 0;
  have[I_MoonPearl] = link_item_moon_pearl != 0;
  have[I_Shovel] = (swap & 0x04) || link_item_flute == 1;
  have[I_OcarinaActive] = (swap & 0x01) || link_item_flute == 3;
  have[I_OcarinaInactive] = (swap & 0x02) || link_item_flute == 2;
  have[I_Mushroom] = (swap & 0x20) || link_item_mushroom == 1;
  have[I_Powder] = (swap & 0x10) || link_item_mushroom == 2;
  have[I_HalfMagic] = link_magic_consumption >= 1;
  have[I_QuarterMagic] = link_magic_consumption >= 2;
  for (int i = 0; i < 4; i++)
    have[I_Bottle] += link_bottle_info[i] != 0;
  // All heart containers, including the three Link starts with (precollected).
  have[I_BossHeartContainer] = link_health_capacity / 8;
  have[I_PieceOfHeart] = link_heart_pieces;
  have[I_RescueZelda] = g_result.preset != kVtPreset_Beginner || sram_progress_indicator >= 2;
  have[I_DefeatAgahnim] = sram_progress_indicator >= 3;
  have[I_DefeatAgahnim2] = (save_ow_event_info[0x5b] & 0x20) != 0;
  static const struct { int16 item; uint8 crystal, bit; } kPrizes[10] = {
    {I_PendantOfCourage, 0, 4}, {I_PendantOfWisdom, 0, 1}, {I_PendantOfPower, 0, 2},
    {I_Crystal1, 1, 0x02}, {I_Crystal2, 1, 0x10}, {I_Crystal3, 1, 0x40}, {I_Crystal4, 1, 0x20},
    {I_Crystal5, 1, 0x04}, {I_Crystal6, 1, 0x01}, {I_Crystal7, 1, 0x08},
  };
  for (int i = 0; i < 10; i++)
    have[kPrizes[i].item] = ((kPrizes[i].crystal ? link_has_crystals : link_which_pendants) & kPrizes[i].bit) != 0;
}

static uint8 g_tracker_state[kVtNumLocations];

// Recomputes the status of every location (kTrack_*).
void Rando_TrackerUpdate(void) {
  if (!Rando_IsActive())
    return;
  memcpy(g_vt.loc_item, g_result.loc_item, sizeof(g_vt.loc_item));
  BuildHave(g_vt.have);
  bool checked[kVtNumLocations];
  for (int l = 0; l < kVtNumLocations; l++) {
    checked[l] = LocationChecked(l);
    // Dungeon items are tracked by where they were found (keys get used up).
    int it = g_result.loc_item[l];
    if (checked[l] && it >= 0 && (kVtItems[it].flags & (IC_KEY | IC_BIGKEY | IC_MAP | IC_COMPASS)))
      g_vt.have[it]++;
  }
  g_vt.epoch++;
  for (int l = 0; l < kVtNumLocations; l++) {
    int type = kVtLocations[l].type;
    if (type == LT_Medallion || type == LT_Fountain || type == LT_Trade || type == LT_Prize_Event)
      g_tracker_state[l] = kTrack_Hidden;
    else if (checked[l])
      g_tracker_state[l] = kTrack_Checked;
    else
      g_tracker_state[l] = VtLocCanAccess(l) ? kTrack_Available : kTrack_Unavailable;
  }
}

int Rando_TrackerState(int loc) {
  return g_tracker_state[loc];
}

int Rando_TrackerItem(int loc) {
  return g_result.loc_item[loc];
}
