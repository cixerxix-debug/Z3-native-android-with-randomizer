#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rando_vt.h"
bool VtLocCanAccess(int l);
int main(int argc, char **argv) {
  // usage: vt_check <first seed> <count> [preset: 0 Default, 1 Beginner]
  int s0 = atoi(argv[1]), n = atoi(argv[2]), preset = argc > 3 ? atoi(argv[3]) : kVtPreset_Default;
  int all_locations = 0;
  static VtResult r;
  int bad = 0, minreach = 999, pendant_in_dw = 0, crystal_in_lw = 0;
  static const int kNeed[] = {I_MoonPearl, I_Hammer, I_Hookshot, I_FireRod, I_IceRod, I_Lamp, I_MagicMirror, I_Flippers,
                              I_CaneOfSomaria, I_BookOfMudora, I_PegasusBoots, I_OcarinaInactive};
  for (int s = s0; s < s0 + n; s++) {
    if (!VtGen_Generate(s, preset, &r)) { bad++; printf("seed %d failed\n", s); continue; }
    memcpy(g_vt.loc_item, r.loc_item, sizeof(r.loc_item));
    memset(g_vt.have, 0, sizeof(g_vt.have));
    g_vt.have[I_BossHeartContainer] = 3;  // starting hearts
    if (preset == kVtPreset_Beginner)
      g_vt.have[I_UncleSword] = 1;  // assured weapons
    else
      g_vt.have[I_RescueZelda] = 1;
    static bool got[kVtNumLocations];
    memset(got, 0, sizeof(got));
    int reach = 0;
    for (bool again = true; again;) {
      again = false;
      g_vt.epoch++;
      for (int l = 0; l < kVtNumLocations; l++) {
        if (got[l] || kVtLocations[l].type == LT_Medallion || kVtLocations[l].type == LT_Fountain) continue;
        if (VtLocCanAccess(l)) { got[l] = 1; reach++; if (r.loc_item[l] >= 0) g_vt.have[r.loc_item[l]]++; again = true; g_vt.epoch++; }
      }
    }
    bool ok = g_vt.have[I_Triforce] && g_vt.have[I_ProgressiveSword] + g_vt.have[I_UncleSword] == 4 &&
              g_vt.have[I_ProgressiveBow] == 2 && g_vt.have[I_ProgressiveGlove] == 2;
    for (size_t i = 0; i < sizeof(kNeed) / sizeof(kNeed[0]); i++) ok &= g_vt.have[kNeed[i]] > 0;
    for (int c = I_Crystal1; c <= I_Crystal7; c++) ok &= g_vt.have[c] > 0;
    if (!ok) { bad++; printf("seed %d not fully beatable\n", s); }
    if (reach < minreach) minreach = reach;
    int collectable = 0;
    for (int l = 0; l < kVtNumLocations; l++)
      collectable += kVtLocations[l].type != LT_Medallion && kVtLocations[l].type != LT_Fountain;
    if (reach == collectable) all_locations++;
    else if (preset == kVtPreset_Beginner) { bad++; printf("seed %d: only %d/%d locations reachable\n", s, reach, collectable); }
    if (r.loc_item[VtGen_FindLocation("Eastern Palace - Prize")] >= I_Crystal1) crystal_in_lw++;
    int pd = r.loc_item[VtGen_FindLocation("Palace of Darkness - Prize")];
    if (pd == I_PendantOfCourage || pd == I_PendantOfPower || pd == I_PendantOfWisdom) pendant_in_dw++;
  }
  printf("preset %d: bad %d/%d, min reachable locations %d/%d, all reachable %d/%d, EP has crystal %d%%, PoD has pendant %d%%\n",
         preset, bad, n, minreach, kVtNumLocations, all_locations, n, crystal_in_lw * 100 / n, pendant_in_dw * 100 / n);
}
