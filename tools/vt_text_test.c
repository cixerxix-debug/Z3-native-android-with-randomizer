// Prints the randomizer dialogue for a seed as the game would decode it.
// cc -I app/jni/src/src tools/vt_text_test.c app/jni/src/src/rando_vt_{gen,logic,hints,hints_data,text,text_data}.c
#include <stdio.h>
#include <stdlib.h>
#include "rando_vt.h"
#include "rando_vt_text.h"

static const char *const kAlpha[] = {
  "A","B","C","D","E","F","G","H","I","J","K","L","M","N","O","P","Q","R","S","T","U","V","W","X","Y","Z",
  "a","b","c","d","e","f","g","h","i","j","k","l","m","n","o","p","q","r","s","t","u","v","w","x","y","z",
  "0","1","2","3","4","5","6","7","8","9","!","?","-",".",",","[...]",">","(",")",
  "[Ankh]","[Waves]","[Snake]","[LinkL]","[LinkR]","\"","[Up]","[Down]","[Left]","[Right]","'",
  "[1HeartL]","[1HeartR]","[2HeartL]","[3HeartL]","[3HeartR]","[4HeartL]","[4HeartR]"," ","<","[A]","[B]","[X]","[Y]",
};
static const char *const kCmd[] = {"NextPic","Choose","Item","Name","Window","Number","Position","ScrollSpd",
  "Selchg","Crash","Choose3","Choose2","Scroll","1","2","3","Color","Wait","Sound","Speed","Mark","Mark2","Clear","Waitkey"};
static const int kLen[] = {1,1,1,1,2,2,2,2,1,1,1,1,1,1,1,1,2,2,2,2,1,1,1,1};

int main(int argc, char **argv) {
  static VtResult r;
  if (!VtGen_Generate(argc > 1 ? atoi(argv[1]) : 1, kVtPreset_Default, &r)) return 1;
  for (int m = 0; m < kVtNumDialogue; m++) {
    uint8_t buf[1024];
    int n = VtText_ForMessage(&r, m, buf, sizeof(buf));
    if (!n) continue;
    printf("%3d ", m);
    for (int i = 0; i < n; i++) {
      int c = buf[i];
      if (c < 0x67) { if (c < (int)(sizeof(kAlpha)/sizeof(*kAlpha))) printf("%s", kAlpha[c]); else printf("{%02x}", c); }
      else if (c < 0x7f) { int k = c - 0x67; if (kLen[k] == 2) printf("[%s %d]", kCmd[k], buf[++i]); else printf("[%s]", kCmd[k]); }
      else printf("{%02x}", c);
    }
    printf("\n");
  }
}
