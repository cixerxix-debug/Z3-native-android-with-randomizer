#include <stdio.h>
#include <stdlib.h>
#include "rando_vt.h"
int main(int argc, char **argv) {
  static VtResult r;
  for (int s = atoi(argv[1]); s < atoi(argv[1]) + atoi(argv[2]); s++) {
    if (!VtGen_Generate(s, kVtPreset_Default, &r)) continue;
    printf("seed %d\n", s);
    for (int i = 0; i < kVtNumHintTiles; i++)
      printf("  0x%03x: %s\n", r.hint_msg[i], r.hint_text[i]);
  }
}
