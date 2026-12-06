// ItemCollection helpers from alttp_vt_randomizer (app/Support/ItemCollection.php)
// for the Default and Beginner presets. Included only by the generated rando_vt_logic.c.
#pragma once

bool VtRegionCanEnter(int r);
bool VtLocCanAccess(int l);
bool VtLocCanAccessWithCollected(int l);

#define Has(it, n) (g_vt.have[it] >= (n))
#define LocItem(l) (g_vt.loc_item[l])
#define LocCanAccess(l) VtLocCanAccess(l)
#define LocCanAccessWithCollected(l) VtLocCanAccessWithCollected(l)
#define RegionCanEnter(r) VtRegionCanEnter(r)

static inline int ItemClass(int item) {
  return item >= 0 ? kVtItems[item].flags : 0;
}

static inline bool HasABottle(void) {
  return Has(I_BottleWithBee, 1) || Has(I_BottleWithFairy, 1) || Has(I_BottleWithRedPotion, 1) ||
         Has(I_BottleWithGreenPotion, 1) || Has(I_BottleWithBluePotion, 1) || Has(I_Bottle, 1) ||
         Has(I_BottleWithGoldBee, 1);
}

static inline int BottleCount(void) {
  int n = 0;
  for (int i = 0; i < I_COUNT; i++)
    if (kVtItems[i].flags & IC_BOTTLE)
      n += g_vt.have[i];
  return n;
}

static inline bool HasBottle(int at_least) {
  return BottleCount() >= at_least;
}

static inline bool HasHealth(double minimum) {
  int q = 0;
  for (int i = 0; i < I_COUNT; i++)
    if (kVtItems[i].flags & IC_HEALTH)
      q += g_vt.have[i] * kVtItems[i].health_quarters;
  return q >= minimum * 4;
}

static inline bool CanLiftRocks(void) {
  return Has(I_PowerGlove, 1) || Has(I_ProgressiveGlove, 1) || Has(I_TitansMitt, 1);
}

static inline bool CanLiftDarkRocks(void) {
  return Has(I_TitansMitt, 1) || Has(I_ProgressiveGlove, 2);
}

static inline bool CanLightTorches(void) {
  return Has(I_FireRod, 1) || Has(I_Lamp, 1);
}

static inline bool HasSword(int min_level) {
  switch (min_level) {
  case 4:
    return Has(I_ProgressiveSword, 4) || (Has(I_UncleSword, 1) && Has(I_ProgressiveSword, 3)) || Has(I_L4Sword, 1);
  case 3:
    return Has(I_ProgressiveSword, 3) || (Has(I_UncleSword, 1) && Has(I_ProgressiveSword, 2)) ||
           Has(I_L3Sword, 1) || Has(I_L4Sword, 1);
  case 2:
    return Has(I_ProgressiveSword, 2) || (Has(I_UncleSword, 1) && Has(I_ProgressiveSword, 1)) ||
           Has(I_L2Sword, 1) || Has(I_MasterSword, 1) || Has(I_L3Sword, 1) || Has(I_L4Sword, 1);
  default:
    return Has(I_ProgressiveSword, 1) || Has(I_UncleSword, 1) || Has(I_L1Sword, 1) ||
           Has(I_L1SwordAndShield, 1) || Has(I_L2Sword, 1) || Has(I_MasterSword, 1) ||
           Has(I_L3Sword, 1) || Has(I_L4Sword, 1);
  }
}

static inline bool CanMeltThings(void) {
  return Has(I_FireRod, 1) || (Has(I_Bombos, 1) && HasSword(1));
}

static inline bool CanFly(void) {
  return Has(I_OcarinaActive, 1) || Has(I_OcarinaInactive, 1);
}

static inline bool CanSpinSpeed(void) {
  return Has(I_PegasusBoots, 1) && (HasSword(1) || Has(I_Hookshot, 1));
}

static inline bool CanShootArrows(int min_level) {
  if (min_level == 2)
    return Has(I_BowAndSilverArrows, 1) || Has(I_ProgressiveBow, 2) ||
           (Has(I_SilverArrowUpgrade, 1) && (Has(I_Bow, 1) || Has(I_BowAndArrows, 1) || Has(I_ProgressiveBow, 1)));
  return Has(I_Bow, 1) || Has(I_ProgressiveBow, 1) || Has(I_BowAndArrows, 1) || Has(I_BowAndSilverArrows, 1);
}

static inline bool CanBlockLasers(void) {
  return Has(I_MirrorShield, 1) || Has(I_ProgressiveShield, 3);
}

static inline bool CanExtendMagic(double bars) {
  int base = Has(I_QuarterMagic, 1) ? 4 : Has(I_HalfMagic, 1) ? 2 : 1;
  double bottle_magic = base * BottleCount();  // BottleFill.Magic == 0x80 (full)
  return base + bottle_magic >= bars;
}

static inline bool CanBombThings(void) {
  return true;
}

static inline bool CanKillMostThings(int enemies) {
  return HasSword(1) || Has(I_CaneOfSomaria, 1) || (CanBombThings() && enemies < 6) ||
         (Has(I_CaneOfByrna, 1) && (enemies < 6 || CanExtendMagic(2.0))) || CanShootArrows(1) ||
         Has(I_Hammer, 1) || Has(I_FireRod, 1);
}

// Standard world escape (enemizer.enemyHealth = default).
static inline bool CanKillEscapeThings(void) {
  return Has(I_UncleSword, 1) || Has(I_CaneOfSomaria, 1) || Has(I_TenBombs, 1) || Has(I_CaneOfByrna, 1) ||
         CanShootArrows(1) || Has(I_Hammer, 1) || Has(I_FireRod, 1);
}

static inline bool CanGetGoodBee(void) {
  return Has(I_BugCatchingNet, 1) && HasABottle() && (Has(I_PegasusBoots, 1) || (HasSword(1) && Has(I_Quake, 1)));
}

static inline bool HasArmor(int min_level) {
  if (min_level == 2)
    return Has(I_ProgressiveArmor, 2) || Has(I_RedMail, 1);
  return Has(I_ProgressiveArmor, 1) || Has(I_BlueMail, 1) || Has(I_RedMail, 1);
}
