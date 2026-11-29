// Telepathic tile hints. Port of alttp_vt_randomizer app/Services/HintService.php
// (spoil.Hints = on, which is part of the Default preset).
#include "rando_vt_hints.h"
#include <stdio.h>
#include <string.h>

typedef struct { int n; int16_t a[300]; } HList;

static void HShuffle(HList *l) {
  for (int i = l->n - 1; i >= 0; --i) {
    int r = VtRandInt(0, i);
    int16_t t = l->a[i];
    l->a[i] = l->a[r];
    l->a[r] = t;
  }
}

static int HPop(HList *l) {
  return l->n ? l->a[--l->n] : -1;
}

static const char *Pick(const VtHintText *t) {
  return t->n ? t->v[VtRandInt(0, t->n - 1)] : "";
}

// Location::getHint
static void LocationHint(const VtResult *r, int l, char *out) {
  int item = l >= 0 ? r->loc_item[l] : -1;
  if (item < 0) {
    out[0] = 0;
    return;
  }
  snprintf(out, kVtHintLen, "%s %s", Pick(&kVtHintItem[item]), Pick(&kVtHintLocation[l]));
  if (out[0] >= 'a' && out[0] <= 'z')
    out[0] -= 32;  // ucfirst
}

// LocationCollection::getHint for a pair of locations
static void PairHint(const VtResult *r, int l1, int l2, char *out) {
  if (l1 < 0 || l2 < 0) {
    out[0] = 0;
    return;
  }
  int prime = r->loc_item[l1] >= 0 ? l1 : l2;
  int n = (r->loc_item[l1] >= 0) + (r->loc_item[l2] >= 0);
  if (n == 0) {
    out[0] = 0;
    return;
  }
  if (n == 1) {
    LocationHint(r, prime, out);
    return;
  }
  char a[64], b[64];
  snprintf(a, sizeof(a), "%s", Pick(&kVtHintItem[r->loc_item[l1]]));
  snprintf(b, sizeof(b), "%s", Pick(&kVtHintItem[r->loc_item[l2]]));
  const VtHintText *ln = &kVtHintLocation[prime];
  snprintf(out, kVtHintLen, "%s and %s %s", a, b, ln->n ? ln->v[0] : "");
}

static bool IsExcludedLocation(int l) {
  int t = kVtLocations[l].type;
  return t == LT_Medallion || t == LT_Fountain || t == LT_Prize_Crystal || t == LT_Prize_Pendant ||
         t == LT_Prize_Event || t == LT_Trade;
}

void VtGen_Hints(VtResult *r) {
  // Telepathic tiles (text key -> zelda3 dialogue index).
  static const uint16_t kTiles[15] = {
    0xb4,   // telepathic_tile_eastern_palace
    0xb5,   // telepathic_tile_tower_of_hera_floor_4
    0xb8,   // telepathic_tile_spectacle_rock
    0xb9,   // telepathic_tile_swamp_entrance
    0xba,   // telepathic_tile_thieves_town_upstairs
    0xbb,   // telepathic_tile_misery_mire
    0xbf,   // telepathic_tile_palace_of_darkness
    0xc0,   // telepathic_tile_desert_bonk_torch_room
    0xc1,   // telepathic_tile_castle_tower
    0xc2,   // telepathic_tile_ice_large_room
    0xc3,   // telepathic_tile_turtle_rock
    0xc4,   // telepathic_tile_ice_entrace
    0xc5,   // telepathic_tile_ice_stalfos_knights_room
    0xc6,   // telepathic_tile_tower_of_hera_entrance
    0x179,  // telepathic_tile_south_east_darkworld_cave
  };
  HList tiles = {0};
  for (int i = 0; i < 15; i++) tiles.a[tiles.n++] = i;
  HShuffle(&tiles);
  int nout = 0;
  memset(r->hint_msg, 0, sizeof(r->hint_msg));

  // Hand-picked locations (pairs are encoded as second location + 1000 * (first + 1)).
  static const char *const kPicks[10][2] = {
    {"Sahasrahla", NULL}, {"Mimic Cave", NULL}, {"Catfish", NULL}, {"Graveyard Ledge", NULL},
    {"Purple Chest", NULL}, {"Tower of Hera - Big Key Chest", NULL}, {"Swamp Palace - Big Chest", NULL},
    {"Misery Mire - Big Key Chest", "Misery Mire - Compass Chest"},
    {"Swamp Palace - Big Key Chest", "Swamp Palace - West Chest"},
    {"Pyramid Fairy - Left", "Pyramid Fairy - Right"},
  };
  HList locs = {0};
  for (int i = 0; i < 10; i++) locs.a[locs.n++] = i;
  HShuffle(&locs);

  #define SET_HINT(text) do { \
      int tile = HPop(&tiles); \
      if (tile >= 0) { \
        r->hint_msg[nout] = kTiles[tile]; \
        snprintf(r->hint_text[nout], kVtHintLen, "%s", text); \
        nout++; \
      } \
    } while (0)

  char buf[kVtHintLen];
  // Pegasus Boots
  for (int l = 0; l < kVtNumLocations; l++) {
    if (r->loc_item[l] == I_PegasusBoots) {
      LocationHint(r, l, buf);
      SET_HINT(buf);
      break;
    }
  }
  // 5 of the hand-picked locations
  HList picks = {0};
  for (int i = 0; i < 10; i++) picks.a[picks.n++] = i;
  for (int i = 0; i < 5; i++) {
    HShuffle(&picks);
    int p = locs.a[HPop(&picks)];
    int l1 = VtGen_FindLocation(kPicks[p][0]);
    if (kPicks[p][1])
      PairHint(r, l1, VtGen_FindLocation(kPicks[p][1]), buf);
    else
      LocationHint(r, l1, buf);
    if (!buf[0])
      continue;
    SET_HINT(buf);
  }
  // Up to 4 advancement items
  HList hintables = {0};
  for (int i = 0; i < r->num_advancement; i++) {
    int it = r->advancement[i];
    int fl = kVtItems[it].flags;
    if (it == I_ProgressiveShield || (fl & (IC_KEY | IC_MAP | IC_COMPASS | IC_BIGKEY | IC_BOTTLE | IC_SWORD)))
      continue;
    if (it == I_TenBombs || it == I_HalfMagic || it == I_BugCatchingNet || it == I_Powder || it == I_Mushroom)
      continue;
    hintables.a[hintables.n++] = it;
  }
  HShuffle(&hintables);
  int nhints = hintables.n < tiles.n ? hintables.n : tiles.n;
  if (nhints > 4) nhints = 4;
  HList item_hint_locs = {0};
  for (int i = 0; i < nhints; i++) {
    HList cand = {0};
    for (int l = 0; l < kVtNumLocations; l++)
      if (r->loc_item[l] == hintables.a[i] && !IsExcludedLocation(l))
        cand.a[cand.n++] = l;
    if (cand.n)
      item_hint_locs.a[item_hint_locs.n++] = cand.a[VtRandInt(0, cand.n - 1)];
  }
  // Random other locations, then the item hints, popped from the end.
  HList with_item = {0};
  for (int l = 0; l < kVtNumLocations; l++) {
    int it = r->loc_item[l];
    if (it < 0 || IsExcludedLocation(l) || (kVtItems[it].flags & (IC_KEY | IC_MAP | IC_COMPASS | IC_BIGKEY)))
      continue;
    with_item.a[with_item.n++] = l;
  }
  int remaining = tiles.n - item_hint_locs.n;
  int lo = remaining / 2 - 1, hi = remaining - 1;
  if (lo < 0) lo = 0;
  int count = hi >= lo ? VtRandInt(lo, hi) : 0;
  HList hint_locs = {0};
  while (count-- > 0 && with_item.n > 0) {
    int i = VtRandInt(0, with_item.n - 1);
    hint_locs.a[hint_locs.n++] = with_item.a[i];
    memmove(&with_item.a[i], &with_item.a[i + 1], (with_item.n - i - 1) * sizeof(int16_t));
    with_item.n--;
  }
  for (int i = 0; i < item_hint_locs.n; i++) {
    bool dup = false;
    for (int j = 0; j < hint_locs.n; j++) dup |= hint_locs.a[j] == item_hint_locs.a[i];
    if (!dup) hint_locs.a[hint_locs.n++] = item_hint_locs.a[i];
  }
  while (tiles.n > 0) {
    int l = HPop(&hint_locs);
    if (l >= 0)
      LocationHint(r, l, buf);
    else
      snprintf(buf, sizeof(buf), "%s", kVtJokeHints[VtRandInt(0, kVtNumJokeHints - 1)]);
    SET_HINT(buf);
  }
  #undef SET_HINT
}
