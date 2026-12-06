// Item placement for the alttpr.com Default and Beginner presets. Port of
// alttp_vt_randomizer: Randomizer::prepareWorld/fillPrizes/setMedallions/
// setFountains and Filler\RandomAssumed (MIT licensed).
#include "rando_vt.h"
#include <setjmp.h>
#include <string.h>

VtState g_vt;
const VtRegion *g_vt_regions = kVtRegionTables[kVtPreset_Default];
const VtLocation *g_vt_locations = kVtLocationTables[kVtPreset_Default];

void VtGen_SetPreset(int preset) {
  if (preset < 0 || preset >= kVtNumPresets)
    preset = kVtPreset_Default;
  g_vt_regions = kVtRegionTables[preset];
  g_vt_locations = kVtLocationTables[preset];
}

// ---------------------------------------------------------------------------
// RNG (xoshiro128**, seeded with splitmix64). alttpr.com uses random_int(),
// so seeds can't match the website anyway.
static uint32_t g_rng[4];

static uint64_t SplitMix(uint64_t *x) {
  uint64_t z = (*x += 0x9e3779b97f4a7c15ull);
  z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
  z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
  return z ^ (z >> 31);
}

static void RngSeed(uint32_t seed) {
  uint64_t x = seed;
  uint64_t a = SplitMix(&x), b = SplitMix(&x);
  g_rng[0] = (uint32_t)a, g_rng[1] = (uint32_t)(a >> 32), g_rng[2] = (uint32_t)b, g_rng[3] = (uint32_t)(b >> 32);
}

static uint32_t RngNext(void) {
  uint32_t *s = g_rng;
  uint32_t r = s[1] * 5;
  r = ((r << 7) | (r >> 25)) * 9;
  uint32_t t = s[1] << 9;
  s[2] ^= s[0], s[3] ^= s[1], s[1] ^= s[2], s[0] ^= s[3];
  s[2] ^= t;
  s[3] = (s[3] << 11) | (s[3] >> 21);
  return r;
}

// get_random_int($min, $max), inclusive.
int VtRandInt(int min, int max);
static int RandInt(int min, int max) {
  return VtRandInt(min, max);
}
int VtRandInt(int min, int max) {
  uint32_t range = (uint32_t)(max - min) + 1;
  uint32_t limit = 0xffffffffu - (0xffffffffu % range);
  uint32_t v;
  do {
    v = RngNext();
  } while (v >= limit);
  return min + (int)(v % range);
}

// ---------------------------------------------------------------------------
static jmp_buf g_fail;
static void Fail(void) {
  longjmp(g_fail, 1);
}

typedef struct List {
  int n;
  int16_t a[300];
} List;

static void ListAdd(List *l, int v) {
  if (l->n >= 300) Fail();
  l->a[l->n++] = (int16_t)v;
}
static void ListRemoveAt(List *l, int i) {
  memmove(&l->a[i], &l->a[i + 1], (l->n - i - 1) * sizeof(l->a[0]));
  l->n--;
}
static int ListPop(List *l) {
  return l->n ? l->a[--l->n] : I_NONE;
}
static void ListUnshift(List *l, int v) {
  if (l->n >= 300) Fail();
  memmove(&l->a[1], &l->a[0], l->n * sizeof(l->a[0]));
  l->a[0] = (int16_t)v;
  l->n++;
}
// fy_shuffle
static void Shuffle(List *l) {
  for (int i = l->n - 1; i >= 0; --i) {
    int r = RandInt(0, i);
    int16_t t = l->a[i];
    l->a[i] = l->a[r];
    l->a[r] = t;
  }
}
// Collection::randomCollection($n)
static void RandomCollection(const List *in, int n, List *out) {
  List old = *in;
  out->n = 0;
  while (n-- > 0 && old.n > 0) {
    int i = RandInt(0, old.n - 1);
    ListAdd(out, old.a[i]);
    ListRemoveAt(&old, i);
  }
}

// ---------------------------------------------------------------------------
// World state
#define LOC(l) (&kVtLocations[l])

static int16_t g_precollected[I_COUNT];
static bool g_collected[kVtNumLocations];

static void Touch(void) {
  g_vt.epoch++;
}

static void SetItem(int l, int item) {
  g_vt.loc_item[l] = (int16_t)item;
  Touch();
}

bool VtRegionCanEnter(int r) {
  const VtRegion *reg = &kVtRegions[r];
  if (!reg->can_enter)
    return true;
  if (g_vt.region_epoch[r] == g_vt.epoch)
    return g_vt.region_value[r];
  if (g_vt.region_busy[r])
    return false;  // recursion guard (never expected)
  g_vt.region_busy[r] = true;
  bool v = reg->can_enter();
  g_vt.region_busy[r] = false;
  g_vt.region_epoch[r] = g_vt.epoch;
  g_vt.region_value[r] = v;
  return v;
}

bool VtLocCanAccess(int l) {
  if (!VtRegionCanEnter(LOC(l)->region))
    return false;
  return !LOC(l)->req || LOC(l)->req();
}

static bool IsCollectable(int l) {
  return LOC(l)->type != LT_Medallion && LOC(l)->type != LT_Fountain;
}

static void AddHave(int item, int n) {
  if (item >= 0) {
    g_vt.have[item] += n;
    Touch();
  }
}

// World::collectOtherItems on the current g_vt.have, using g_collected.
static void CollectOtherItems(void) {
  bool found;
  do {
    found = false;
    int pending[kVtNumLocations], np = 0;
    for (int l = 0; l < kVtNumLocations; l++) {
      if (!IsCollectable(l) || g_vt.loc_item[l] == I_NONE || g_collected[l])
        continue;
      if (VtLocCanAccess(l))
        pending[np++] = l;
    }
    for (int i = 0; i < np; i++) {
      g_collected[pending[i]] = true;
      AddHave(g_vt.loc_item[pending[i]], 1);
      found = true;
    }
  } while (found);
}

// Sets g_vt.have = base + precollected, then collects everything reachable.
static void CollectItems(const int16_t *base) {
  memset(g_collected, 0, sizeof(g_collected));
  for (int i = 0; i < I_COUNT; i++)
    g_vt.have[i] = (base ? base[i] : 0) + g_precollected[i];
  Touch();
  CollectOtherItems();
}

// $location->canAccess($world->collectItems()) with the items placed so far.
bool VtLocCanAccessWithCollected(int l) {
  static int16_t saved_have[I_COUNT];
  static bool saved_collected[kVtNumLocations];
  memcpy(saved_have, g_vt.have, sizeof(saved_have));
  memcpy(saved_collected, g_collected, sizeof(saved_collected));
  CollectItems(NULL);
  bool r = VtLocCanAccess(l);
  memcpy(g_vt.have, saved_have, sizeof(saved_have));
  memcpy(g_collected, saved_collected, sizeof(saved_collected));
  Touch();
  return r;
}

static bool CheckWin(void) {
  // Assumes g_vt.have already contains collected items.
  return g_vt.have[I_Triforce] > 0;
}

static bool RegionCanFill(int region, int item) {
  int fl = kVtItems[item].flags;
  if (fl & (IC_KEY | IC_BIGKEY | IC_MAP | IC_COMPASS)) {
    for (const int16_t *p = kVtRegions[region].region_items; *p != I_NONE; p++)
      if (*p == item)
        return true;
    return false;
  }
  return true;
}

static bool CanFill(int l, int item, bool check_access) {
  int16_t old = g_vt.loc_item[l];
  SetItem(l, item);
  const VtLocation *loc = LOC(l);
  bool r = (loc->always && loc->always(item)) ||
           (RegionCanFill(loc->region, item) && (!loc->fill || loc->fill(item)) &&
            (!check_access || VtLocCanAccess(l)));
  SetItem(l, old);
  return r;
}

// ---------------------------------------------------------------------------
// Item pools (config/item.php, item.pool = normal)
typedef struct { int16_t item; uint8_t count; } PoolEntry;

static const PoolEntry kAdvancement[] = {
  {I_ProgressiveSword, 4}, {I_BossHeartContainer, 10}, {-2 /* BottleWithRandom */, 4},
  {I_Bombos, 1}, {I_BookOfMudora, 1}, {I_CaneOfSomaria, 1}, {I_Cape, 1}, {I_Ether, 1}, {I_FireRod, 1},
  {I_Flippers, 1}, {I_Hammer, 1}, {I_Hookshot, 1}, {I_IceRod, 1}, {I_Lamp, 1}, {I_MagicMirror, 1},
  {I_MoonPearl, 1}, {I_Mushroom, 1}, {I_OcarinaInactive, 1}, {I_PegasusBoots, 1}, {I_Powder, 1},
  {I_Quake, 1}, {I_Shovel, 1}, {I_ProgressiveGlove, 2}, {I_ProgressiveBow, 2}, {I_BugCatchingNet, 1},
  {I_ProgressiveShield, 3}, {I_CaneOfByrna, 1}, {I_TenBombs, 1}, {I_HalfMagic, 1},
};
static const PoolEntry kNice[] = {
  {I_HeartContainer, 1}, {I_ProgressiveArmor, 2}, {I_Boomerang, 1}, {I_RedBoomerang, 1},
  {I_OneHundredRupees, 1}, {I_ThreeHundredRupees, 5},
};
static const PoolEntry kJunk[] = {
  {I_PieceOfHeart, 24}, {I_Arrow, 1}, {I_TenArrows, 12}, {I_ThreeBombs, 16}, {I_OneRupee, 2},
  {I_FiveRupees, 4}, {I_TwentyRupees, 28}, {I_FiftyRupees, 7},
};
static const PoolEntry kDungeon[] = {
  {I_BigKeyA2, 1}, {I_BigKeyD1, 1}, {I_BigKeyD2, 1}, {I_BigKeyD3, 1}, {I_BigKeyD4, 1}, {I_BigKeyD5, 1},
  {I_BigKeyD6, 1}, {I_BigKeyD7, 1}, {I_BigKeyP1, 1}, {I_BigKeyP2, 1}, {I_BigKeyP3, 1},
  {I_KeyA2, 4}, {I_KeyD1, 6}, {I_KeyD2, 1}, {I_KeyD3, 3}, {I_KeyD4, 1}, {I_KeyD5, 2}, {I_KeyD6, 3},
  {I_KeyD7, 4}, {I_KeyA1, 2}, {I_KeyH2, 1}, {I_KeyP2, 1}, {I_KeyP3, 1},
  {I_MapA2, 1}, {I_MapD1, 1}, {I_MapD2, 1}, {I_MapD3, 1}, {I_MapD4, 1}, {I_MapD5, 1}, {I_MapD6, 1},
  {I_MapD7, 1}, {I_MapH2, 1}, {I_MapP1, 1}, {I_MapP2, 1}, {I_MapP3, 1},
  {I_CompassA2, 1}, {I_CompassD1, 1}, {I_CompassD2, 1}, {I_CompassD3, 1}, {I_CompassD4, 1},
  {I_CompassD5, 1}, {I_CompassD6, 1}, {I_CompassD7, 1}, {I_CompassP1, 1}, {I_CompassP2, 1}, {I_CompassP3, 1},
};

// World::getBottle
static int GetBottle(bool filled) {
  static const int16_t kBottles[7] = {
    I_Bottle, I_BottleWithRedPotion, I_BottleWithGreenPotion, I_BottleWithBluePotion,
    I_BottleWithBee, I_BottleWithGoldBee, I_BottleWithFairy,
  };
  return kBottles[RandInt(filled ? 1 : 0, 6)];
}

static void BuildPool(const PoolEntry *p, size_t n, List *out) {
  out->n = 0;
  for (size_t i = 0; i < n; i++)
    for (int j = 0; j < p[i].count; j++)
      ListAdd(out, p[i].item == -2 ? GetBottle(false) : p[i].item);
}

static void PoolCounts(const PoolEntry *p, size_t n, int16_t *counts) {
  for (size_t i = 0; i < n; i++)
    counts[p[i].item == -2 ? I_Bottle : p[i].item] += p[i].count;
}

int VtGen_FindLocation(const char *name) {
  for (int l = 0; l < kVtNumLocations; l++)
    if (!strcmp(kVtLocations[l].name, name))
      return l;
  return -1;
}

static int Loc(const char *name) {
  int l = VtGen_FindLocation(name);
  if (l < 0) Fail();
  return l;
}

// ---------------------------------------------------------------------------
// Randomizer::fillPrizes
static void FillPrizes(int attempts) {
  for (;;) {
    List prize_locs, all;
    all.n = 0;
    for (int l = 0; l < kVtNumLocations; l++)
      if (LOC(l)->type == LT_Prize_Crystal || LOC(l)->type == LT_Prize_Pendant ||
          LOC(l)->type == LT_Prize_Event)
        ListAdd(&all, l);
    RandomCollection(&all, 15, &prize_locs);
    List crystal_locs = {0}, pendant_locs = {0};
    for (int i = 0; i < prize_locs.n; i++) {
      if (LOC(prize_locs.a[i])->type == LT_Prize_Crystal) ListAdd(&crystal_locs, prize_locs.a[i]);
      if (LOC(prize_locs.a[i])->type == LT_Prize_Pendant) ListAdd(&pendant_locs, prize_locs.a[i]);
    }
    List place = {0};
    static const int16_t kPrizes[10] = {
      I_Crystal1, I_Crystal2, I_Crystal3, I_Crystal4, I_Crystal5, I_Crystal6, I_Crystal7,
      I_PendantOfCourage, I_PendantOfPower, I_PendantOfWisdom,
    };
    for (int i = 0; i < 10; i++) ListAdd(&place, kPrizes[i]);
    Shuffle(&place);

    // assumed base = dungeon pool + advancement pool
    static int16_t base[I_COUNT];
    bool failed = false;
    for (int pass = 0; pass < 2 && !failed; pass++) {
      List *locs = pass == 0 ? &crystal_locs : &pendant_locs;
      for (int i = 0; i < locs->n; i++) {
        int l = locs->a[i];
        if (g_vt.loc_item[l] != I_NONE)
          continue;
        int total = place.n, prize = I_NONE;
        for (int j = 0; j < total; j++) {
          prize = ListPop(&place);
          memset(base, 0, sizeof(base));
          PoolCounts(kDungeon, sizeof(kDungeon) / sizeof(kDungeon[0]), base);
          PoolCounts(kAdvancement, sizeof(kAdvancement) / sizeof(kAdvancement[0]), base);
          for (int k = 0; k < place.n; k++) base[place.a[k]]++;
          CollectItems(base);
          if (VtLocCanAccess(l))
            break;
          ListUnshift(&place, prize);
          prize = I_NONE;
        }
        if (total == place.n)
          continue;
        SetItem(l, prize);
        // checkWinCondition($assumed_items)
        static int16_t assumed[I_COUNT];
        memcpy(assumed, g_vt.have, sizeof(assumed));
        CollectItems(assumed);
        if (!CheckWin()) {
          failed = true;
          break;
        }
      }
      for (int i = 0; i < locs->n && !failed; i++)
        if (g_vt.loc_item[locs->a[i]] == I_NONE)
          failed = true;
    }
    if (!failed)
      return;
    if (attempts-- <= 0)
      Fail();
    for (int i = 0; i < all.n; i++)
      if (LOC(all.a[i])->type != LT_Prize_Event)
        SetItem(all.a[i], I_NONE);
  }
}

// ---------------------------------------------------------------------------
// Filler\RandomAssumed::fillItemsInLocations
static void FillItemsInLocations(const List *fill, const List *locations, const List *base_assumed) {
  int16_t remaining[I_COUNT];
  memset(remaining, 0, sizeof(remaining));
  int empty = 0;
  for (int i = 0; i < fill->n; i++) remaining[fill->a[i]]++;
  for (int i = 0; i < locations->n; i++) empty += g_vt.loc_item[locations->a[i]] == I_NONE;
  if (fill->n > empty)
    Fail();
  static int16_t start[I_COUNT];
  for (int i = 0; i < fill->n; i++) {
    int item = fill->a[i];
    remaining[item]--;
    memcpy(start, remaining, sizeof(start));
    if (base_assumed)
      for (int k = 0; k < base_assumed->n; k++) start[base_assumed->a[k]]++;
    CollectItems(start);

    List fillable = {0};
    for (int k = 0; k < locations->n; k++) {
      int l = locations->a[k];
      if (g_vt.loc_item[l] == I_NONE && CanFill(l, item, true))
        ListAdd(&fillable, l);
    }
    if (fillable.n == 0)
      Fail();
    int target = (kVtItems[item].flags & (IC_MAP | IC_COMPASS)) ? fillable.a[RandInt(0, fillable.n - 1)]
                                                                 : fillable.a[0];
    SetItem(target, item);
  }
}

static void FastFill(List *items, const List *locations) {
  for (int k = 0; k < locations->n; k++) {
    int l = locations->a[k];
    if (g_vt.loc_item[l] != I_NONE)
      continue;
    int item = ListPop(items);
    if (item == I_NONE)
      break;
    SetItem(l, item);
  }
}

static void EmptyLocations(const List *in, List *out) {
  out->n = 0;
  for (int i = 0; i < in->n; i++)
    if (g_vt.loc_item[in->a[i]] == I_NONE)
      ListAdd(out, in->a[i]);
}

// ---------------------------------------------------------------------------
bool VtGen_Generate(int32_t seed, int preset, VtResult *out) {
  // Beginner: basic item placement, Standard world, assured weapons, no hints.
  const bool beginner = preset == kVtPreset_Beginner;
  VtGen_SetPreset(preset);
  memset(&g_vt, 0, sizeof(g_vt));
  memset(g_precollected, 0, sizeof(g_precollected));
  g_vt.epoch = 1;
  RngSeed((uint32_t)seed);
  if (setjmp(g_fail))
    return false;
  for (int l = 0; l < kVtNumLocations; l++)
    g_vt.loc_item[l] = LOC(l)->init_item;
  Touch();

  // prepareWorld
  SetItem(Loc("Ganon"), I_Triforce);  // goal: ganon
  static List dungeon, advancement, nice, trash;
  BuildPool(kDungeon, sizeof(kDungeon) / sizeof(kDungeon[0]), &dungeon);
  BuildPool(kAdvancement, sizeof(kAdvancement) / sizeof(kAdvancement[0]), &advancement);
  BuildPool(kNice, sizeof(kNice) / sizeof(kNice[0]), &nice);
  BuildPool(kJunk, sizeof(kJunk) / sizeof(kJunk[0]), &trash);
  // Randomizer::__construct: the starting hearts and capacities.
  g_precollected[I_BossHeartContainer] += 3;
  g_precollected[I_BombUpgrade10] += 1;
  g_precollected[I_ArrowUpgrade10] += 3;
  if (!beginner)
    g_precollected[I_RescueZelda]++;  // mode.state != standard

  // setMedallions
  static const int16_t kMedallions[3] = {I_Ether, I_Bombos, I_Quake};
  for (int l = 0; l < kVtNumLocations; l++)
    if (LOC(l)->type == LT_Medallion && g_vt.loc_item[l] == I_NONE)
      SetItem(l, kMedallions[RandInt(0, 2)]);
  FillPrizes(5);
  // setFountains
  for (int l = 0; l < kVtNumLocations; l++)
    if (LOC(l)->type == LT_Fountain && g_vt.loc_item[l] == I_NONE)
      SetItem(l, GetBottle(true));
  SetItem(Loc("Pyramid Fairy - Bow"), I_BowAndArrows);

  // Take swords and bottles out of advancement; health and armor from nice/junk.
  List swords = {0}, bottles = {0}, health = {0}, armors = {0}, tmp;
  tmp = advancement, advancement.n = 0;
  for (int i = 0; i < tmp.n; i++) {
    int it = tmp.a[i];
    if (it == I_SilverArrowUpgrade) ListAdd(&nice, it);
    else if (kVtItems[it].flags & IC_SWORD) ListAdd(&swords, it);
    else if (kVtItems[it].flags & IC_BOTTLE) ListAdd(&bottles, it);
    else ListAdd(&advancement, it);
  }
  tmp = nice, nice.n = 0;
  for (int i = 0; i < tmp.n; i++) {
    int it = tmp.a[i];
    if (kVtItems[it].flags & IC_SWORD) ListAdd(&swords, it);
    else if (kVtItems[it].flags & IC_HEALTH) ListAdd(&health, it);
    else if (kVtItems[it].flags & IC_ARMOR) ListAdd(&armors, it);
    else ListAdd(&nice, it);
  }
  tmp = trash, trash.n = 0;
  for (int i = 0; i < tmp.n; i++) {
    int it = tmp.a[i];
    if (kVtItems[it].flags & IC_HEALTH) ListAdd(&health, it);
    else ListAdd(&trash, it);
  }
  // itemPlacement: basic puts health and armor with the required items.
  List *health_to = beginner ? &advancement : &nice;
  for (int i = 0; i < health.n; i++) ListAdd(health_to, health.a[i]);
  for (int i = 0; i < armors.n; i++) ListAdd(health_to, armors.a[i]);
  // mode.weapons: randomized (Default) / assured (Beginner: Link starts with
  // the uncle's sword and a 50 rupee item takes its place in the pool)
  if (swords.n) {
    ListPop(&swords);
    if (beginner) {
      g_precollected[I_UncleSword]++;
      ListAdd(&trash, I_FiftyRupees);
    } else {
      ListAdd(&advancement, I_UncleSword);
    }
  }
  if (swords.n) ListAdd(&advancement, ListPop(&swords));
  // region.requireBetterSword (basic placement): the tempered sword is required too
  if (beginner && swords.n) ListAdd(&advancement, ListPop(&swords));
  for (int i = 0; i < swords.n; i++) ListAdd(&nice, swords.a[i]);
  if (bottles.n) ListAdd(&advancement, ListPop(&bottles));
  for (int i = 0; i < bottles.n; i++) ListAdd(&nice, bottles.a[i]);
  // region.forceSkullWoodsKey (basic placement)
  if (beginner) {
    for (int i = 0; i < dungeon.n; i++) {
      if (dungeon.a[i] == I_KeyD3) {
        ListRemoveAt(&dungeon, i);
        SetItem(Loc("Skull Woods - Pinball Room"), I_KeyD3);
        break;
      }
    }
  }
  Shuffle(&advancement);
  Shuffle(&nice);
  Shuffle(&trash);
  out->num_advancement = advancement.n < 96 ? advancement.n : 96;
  memcpy(out->advancement, advancement.a, out->num_advancement * sizeof(int16_t));

  // RandomAssumed::fill
  List all = {0}, order, gt_empty, gt_locs, base;
  for (int l = 0; l < kVtNumLocations; l++)
    if (g_vt.loc_item[l] == I_NONE)
      ListAdd(&all, l);
  RandomCollection(&all, all.n, &order);
  base = advancement;
  for (int i = 0; i < nice.n; i++) ListAdd(&base, nice.a[i]);
  FillItemsInLocations(&dungeon, &order, &base);

  // GT junk: [0, floor(15 * crystals.tower / 7)]
  gt_empty.n = 0;
  int gt_region = -1;
  for (int r = 0; r < kVtNumRegions; r++)
    if (!strcmp(kVtRegions[r].name, "Ganons Tower")) gt_region = r;
  for (int l = 0; l < kVtNumLocations; l++)
    if (LOC(l)->region == gt_region && g_vt.loc_item[l] == I_NONE)
      ListAdd(&gt_empty, l);
  RandomCollection(&gt_empty, RandInt(0, 15), &gt_locs);
  Shuffle(&trash);
  List gt_trash = {0};
  int ntrash = gt_locs.n < trash.n ? gt_locs.n : trash.n;
  for (int i = 0; i < ntrash; i++) ListAdd(&gt_trash, trash.a[i]);
  for (int i = 0; i < ntrash; i++) ListRemoveAt(&trash, 0);
  FastFill(&gt_trash, &gt_locs);

  // required items into the remaining locations, in reverse order
  List rev = {0}, empties;
  EmptyLocations(&order, &empties);
  for (int i = empties.n - 1; i >= 0; i--) ListAdd(&rev, empties.a[i]);
  Shuffle(&advancement);
  FillItemsInLocations(&advancement, &rev, NULL);

  EmptyLocations(&rev, &empties);
  RandomCollection(&empties, empties.n, &order);
  Shuffle(&nice);
  FastFill(&nice, &order);
  EmptyLocations(&order, &empties);
  Shuffle(&trash);
  FastFill(&trash, &empties);

  // Every location must have an item and the game must be beatable.
  for (int l = 0; l < kVtNumLocations; l++)
    if (g_vt.loc_item[l] == I_NONE)
      Fail();
  CollectItems(NULL);
  if (!CheckWin())
    Fail();

  out->seed = seed;
  out->preset = preset;
  memcpy(out->loc_item, g_vt.loc_item, sizeof(out->loc_item));
  memset(out->hint_msg, 0, sizeof(out->hint_msg));
  memset(out->hint_text, 0, sizeof(out->hint_text));
  if (!beginner)  // spoil.Hints
    VtGen_Hints(out);
  VtGen_Texts(out);  // last, so the hints use the same random numbers as before
  return true;
}
