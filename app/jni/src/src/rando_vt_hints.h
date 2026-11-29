#pragma once
#include "rando_vt.h"

typedef struct VtHintText {
  int n;
  const char *v[4];
} VtHintText;

extern const VtHintText kVtHintItem[I_COUNT];
extern const VtHintText kVtHintLocation[kVtNumLocations];
extern const char *const kVtJokeHints[];
extern const int kVtNumJokeHints;
