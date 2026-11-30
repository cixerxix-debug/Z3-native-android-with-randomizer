// Simple drawing helpers for the randomizer overlays (menus, tracker).
#pragma once
#include "types.h"

typedef struct Canvas {
  uint8 *pixels;
  int pitch, width, height, scale;
  int ox, oy;  // origin of the 256x224 area (in canvas pixels)
} Canvas;

enum {
  kCol_Text = 0xe8e8e8,
  kCol_Dim = 0x8890a0,
  kCol_Hi = 0xffd040,
  kCol_Title = 0x60d0ff,
  kCol_Box = 0x101830,
  kCol_Border = 0x5070c0,
  kCol_Warn = 0xff7060,
};

void Rd_FillRect(Canvas *c, int x, int y, int w, int h, uint32 color);
void Rd_DarkenAll(Canvas *c);
void Rd_DrawChar(Canvas *c, int x, int y, char ch, uint32 color);
void Rd_DrawText(Canvas *c, int x, int y, const char *s, uint32 color);
void Rd_DrawTextCentered(Canvas *c, int y, const char *s, uint32 color);
void Rd_InitCanvas(Canvas *c, uint8 *pixels, int pitch, int width, int height);

// Game-asset drawing (rando_gamefont.c): the dialogue font and text box.
// Control characters in strings select the font's symbol glyphs.
#define GF_LEFT "\x01"
#define GF_RIGHT "\x02"
#define GF_UP "\x03"
#define GF_DOWN "\x04"
#define GF_A "\x05"
#define GF_B "\x06"
#define GF_X "\x0e"
#define GF_Y "\x0f"
#define GF_LINK "\x10\x11"
enum {
  kGF_White = 0xf8f8f8,
  kGF_Navy = 0x000070,  // the dialogue text outline
  kGF_Gold = 0xe0a800,
  kGF_Grey = 0x9898a0,
  kGF_DimOutline = 0x282830,
  kGF_Red = 0xe02810,
  kGF_Green = 0x30c838,
  kGF_Black = 0x000000,
};
int Rd_GameTextWidth(const char *s);
int Rd_DrawGameText(Canvas *c, int x, int y, const char *s, uint32 fill, uint32 outline);
void Rd_DrawGameTextCentered(Canvas *c, int y, const char *s, uint32 fill, uint32 outline);
void Rd_DrawGameBox(Canvas *c, int x, int y, int w, int h);
void Rd_DrawMenuFrame(Canvas *c, int x, int y, int w, int h);
int Rd_DrawSmallText(Canvas *c, int x, int y, const char *s, uint32 fill, uint32 shadow);
void Rd_DrawGameDivider(Canvas *c, int x, int y, int w);
void Rd_ShadeRect(Canvas *c, int x, int y, int w, int h);
