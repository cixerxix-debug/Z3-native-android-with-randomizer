// Item placement for the alttpr.com "Default" preset (Open world, no glitches,
// advanced item placement, standard dungeon items, items accessibility) and the
// "Beginner" preset (Standard world, basic placement, locations accessibility,
// assured weapons, no hints).
// The logic tables are generated from sporchia/alttp_vt_randomizer (MIT) by
// tools/gen_vt_logic.py; the fill algorithm is ported from Randomizer.php and
// Filler/RandomAssumed.php.
#ifndef ZELDA3_RANDO_VT_H_
#define ZELDA3_RANDO_VT_H_

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "rando_vt_ids.h"

enum {
  IC_KEY = 1 << 0,
  IC_BIGKEY = 1 << 1,
  IC_MAP = 1 << 2,
  IC_COMPASS = 1 << 3,
  IC_SWORD = 1 << 4,
  IC_BOTTLE = 1 << 5,
  IC_CRYSTAL = 1 << 6,
  IC_PENDANT = 1 << 7,
  IC_MEDALLION = 1 << 8,
  IC_EVENT = 1 << 9,
  IC_ARMOR = 1 << 10,
  IC_HEALTH = 1 << 11,
};

typedef struct VtItemInfo {
  const char *name;
  int16_t byte;          // item id used by the game (z3randomizer numbering)
  uint16_t flags;        // IC_*
  uint8_t health_quarters;
} VtItemInfo;

typedef struct VtRegion {
  const char *name;
  bool (*can_enter)(void);
  bool (*can_complete)(void);
  int16_t region_items[16];  // I_NONE terminated
} VtRegion;

typedef struct VtLocation {
  const char *name;
  uint32_t address;  // z3randomizer ROM address; identifies the location in game
  uint8_t region;
  uint8_t type;      // LT_*
  bool (*req)(void);
  bool (*fill)(int item);
  bool (*always)(int item);
  int16_t init_item;
} VtLocation;

extern const VtItemInfo kVtItems[I_COUNT];
// Per preset (kVtPreset_*): the same regions and locations, each with the
// preset's rules. kVtRegions/kVtLocations are those of the current preset.
extern const VtRegion kVtRegionTables[kVtNumPresets][kVtNumRegions];
extern const VtLocation kVtLocationTables[kVtNumPresets][kVtNumLocations];
extern const VtRegion *g_vt_regions;
extern const VtLocation *g_vt_locations;
#define kVtRegions g_vt_regions
#define kVtLocations g_vt_locations

// Generator state, used by the generated logic through the helpers below.
typedef struct VtState {
  int16_t loc_item[kVtNumLocations];
  int16_t have[I_COUNT];
  uint32_t epoch;
  uint32_t region_epoch[kVtNumRegions];
  bool region_value[kVtNumRegions];
  bool region_busy[kVtNumRegions];
} VtState;

extern VtState g_vt;

enum { kVtNumHintTiles = 15, kVtHintLen = 160, kVtNumSeedTexts = 12, kVtSeedTextLen = 256 };

typedef struct VtResult {
  int32_t seed;
  int preset;
  int16_t loc_item[kVtNumLocations];  // logical item per location (I_*)
  int16_t advancement[96];            // shuffled advancement items (for hints)
  int num_advancement;
  uint16_t hint_msg[kVtNumHintTiles];   // zelda3 dialogue index of each tile
  char hint_text[kVtNumHintTiles][kVtHintLen];
  uint16_t seed_text_msg[kVtNumSeedTexts];  // alttpr per-seed NPC text
  char seed_text[kVtNumSeedTexts][kVtSeedTextLen];
} VtResult;

// RNG of the generator (also used by the hint service).
int VtRandInt(int min, int max);
void VtGen_Hints(VtResult *r);
void VtGen_Texts(VtResult *r);  // rando_vt_text.c, after the hints
int VtText_ForMessage(const VtResult *r, int msg, uint8_t *out, int out_size);

// Selects the rules used by VtLocCanAccess (tracker) and the generator.
void VtGen_SetPreset(int preset);
// Generates a placement for a preset (kVtPreset_*), which it also selects.
// Returns false on failure (try another seed).
bool VtGen_Generate(int32_t seed, int preset, VtResult *out);
int VtGen_FindLocation(const char *name);
bool VtLocCanAccess(int l);
static inline int VtItemByte(int item) {
  return item >= 0 ? kVtItems[item].byte : -1;
}

#endif  // ZELDA3_RANDO_VT_H_
