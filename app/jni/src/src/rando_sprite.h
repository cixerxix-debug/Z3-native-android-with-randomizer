// Randomizer: Link sprites from .zspr files (the alttpr.com sprite format)
// in the "sprites" folder of the data directory. Each randomizer save stores
// the chosen file (kRandoSave_Sprite); other saves use the default Link.
#pragma once
#include "types.h"

void RandoSprite_Init(void);    // after the assets (and an ini LinkGraphics) are loaded
int RandoSprite_Scan(void);     // rescans the folder; returns the number of .zspr files
// Menu entries: 0 is the default Link, 1..count are the files (sorted by name).
const char *RandoSprite_Name(int i);
const char *RandoSprite_Author(int i);
uint32 RandoSprite_Hash(int i);  // value to store in the save; 0 for the default
// Graphics (0x7000 bytes) and green mail palette (15 colors) of entry i, or false.
bool RandoSprite_Preview(int i, const uint8 **gfx, const uint16 **pal);
void RandoSprite_Update(void);   // once per frame: applies the current save's sprite

// File select: each file's Link uses that file's sprite. The screen draws the
// three Links from their own sprite characters (RandoSprite_FileSelectChar),
// and RandoSprite_FileSelectTiles fills them after the frame's VRAM uploads.
uint8 RandoSprite_FileSelectChar(int slot, bool body);
void RandoSprite_FileSelectTiles(void);
const uint16 *RandoSprite_SlotPalette(int slot, const uint16 **gloves);  // 75 colors
