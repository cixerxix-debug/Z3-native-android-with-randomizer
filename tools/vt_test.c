#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "rando_vt.h"
int main(int argc, char **argv) {
  int s0 = atoi(argv[1]), n = atoi(argv[2]), verbose = argc > 3;
  static VtResult r;
  int ok = 0;
  clock_t t0 = clock();
  for (int s = s0; s < s0 + n; s++) {
    if (VtGen_Generate(s, kVtPreset_Default, &r)) {
      ok++;
      if (verbose)
        for (int l = 0; l < kVtNumLocations; l++)
          printf("%-50s %s\n", kVtLocations[l].name, r.loc_item[l] >= 0 ? kVtItems[r.loc_item[l]].name : "-");
    } else if (verbose) printf("seed %d failed\n", s);
  }
  printf("ok %d/%d, %.1f ms/seed\n", ok, n, (double)(clock() - t0) * 1000 / CLOCKS_PER_SEC / n);
}
