// Randomizer item graphics and inventory badges that the game itself lacks,
// built at runtime from the game's own graphics so no extra art ships with
// the app:
//  - capacity upgrades (+5/+10 bombs and arrows): the bomb / arrow icon with
//    "+5" / "+10" stamped on it in the HUD's digits.
//  - a Y-button badge on item menu boxes whose item can be swapped with Y.
#include "rando.h"
#include "rando_draw.h"
#include "load_gfx.h"
#include "hud.h"
#include "variables.h"
#include "zelda_rtl.h"
#include "snes/ppu.h"
#include "features.h"
#include <string.h>

// kReceiveItemGfx codes past the game's own (0x00-0x38).
enum {
  kGfxBase_Bomb = 0x13,   // single bomb (item 0x27), 16x16
  kGfxBase_Arrow = 0x33,  // single arrow (item 0x43), 8x16 in the left half
  kItemPal_Upgrades = 2,  // kWishPond2_OamFlags of items 0x51-0x54
};

// 16x16 pixels <-> the four 4bpp tiles (TL, TR, BL, BR) used for item gfx.
static void TilesToPixels(const uint8 *t, uint8 px[16][16]) {
  for (int i = 0; i < 4; i++) {
    const uint8 *p = t + i * 32;
    for (int y = 0; y < 8; y++)
      for (int x = 0; x < 8; x++) {
        int b = 7 - x;
        px[(i >> 1) * 8 + y][(i & 1) * 8 + x] =
            (p[y * 2] >> b & 1) | (p[y * 2 + 1] >> b & 1) << 1 |
            (p[16 + y * 2] >> b & 1) << 2 | (p[16 + y * 2 + 1] >> b & 1) << 3;
      }
  }
}

static void PixelsToTiles(uint8 px[16][16], uint8 *t) {
  memset(t, 0, 128);
  for (int i = 0; i < 4; i++) {
    uint8 *p = t + i * 32;
    for (int y = 0; y < 8; y++)
      for (int x = 0; x < 8; x++) {
        int v = px[(i >> 1) * 8 + y][(i & 1) * 8 + x], b = 7 - x;
        p[y * 2] |= (v & 1) << b;
        p[y * 2 + 1] |= (v >> 1 & 1) << b;
        p[16 + y * 2] |= (v >> 2 & 1) << b;
        p[16 + y * 2 + 1] |= (v >> 3 & 1) << b;
      }
  }
}

// The lightest and darkest colour of the item's sprite palette (indices 9-15,
// what 3bpp item graphics use).
static void PickTextColors(int pal, uint8 *bright, uint8 *dark) {
  int best_hi = -1, best_lo = 1 << 20;
  *bright = 15, *dark = 13;
  for (int i = 9; i < 16; i++) {
    uint16 c = main_palette_buffer[128 + pal * 16 + i];
    int l = (c & 31) * 3 + (c >> 5 & 31) * 6 + (c >> 10 & 31);
    if (l > best_hi) best_hi = l, *bright = i;
    if (l < best_lo) best_lo = l, *dark = i;
  }
  if (*bright == *dark)
    *bright = 15, *dark = 13;
}

// One 8x8 glyph, 2 = fill and 3 = shadow: the HUD digits (BG3 tiles
// 0x90-0x99) or a small plus sign in the same style.
static void GetGlyph(char ch, uint8 g[8][8]) {
  static uint8 hud[0x800];
  static bool hud_ready;
  memset(g, 0, 64);
  if (ch == '+') {
    static const char *const kPlus[4] = {".2..", "222.", ".23.", "..3."};
    for (int y = 0; y < 4; y++)
      for (int x = 0; x < 4; x++)
        if (kPlus[y][x] != '.')
          g[y + 3][x] = kPlus[y][x] - '0';
    return;
  }
  if (!hud_ready) {
    Decomp_spr(hud, 0x6b);  // HUD sheet: BG3 tiles 0x80-0xff
    hud_ready = true;
  }
  const uint8 *p = hud + (0x10 + ch - '0') * 16;
  for (int y = 0; y < 8; y++)
    for (int x = 0; x < 8; x++)
      g[y][x] = (p[y * 2] >> (7 - x) & 1) | (p[y * 2 + 1] >> (7 - x) & 1) << 1;
}

// Stamps |text| on the bottom right of the icon: fill in |bright|, the
// glyphs' shadow and a 1 pixel outline in |dark|.
static void StampText(uint8 px[16][16], const char *text, uint8 bright, uint8 dark) {
  uint8 mask[16][16] = {{0}};
  uint8 g[4][8][8];
  int x0[4], x1[4], n = 0, width = 0;
  for (; text[n] && n < 4; n++) {
    GetGlyph(text[n], g[n]);
    x0[n] = 8, x1[n] = -1;
    for (int y = 0; y < 8; y++)
      for (int x = 0; x < 8; x++)
        if (g[n][y][x]) {
          if (x < x0[n]) x0[n] = x;
          if (x > x1[n]) x1[n] = x;
        }
    width += x1[n] - x0[n] + 1;
  }
  width -= n - 1;  // neighbouring glyphs share a column
  int x = 15 - width, top = 7;
  for (int i = 0; i < n; i++) {
    for (int y = 0; y < 8; y++)
      for (int c = x0[i]; c <= x1[i]; c++) {
        int px_x = x + c - x0[i], px_y = top + y;
        if (g[i][y][c] && px_x >= 0 && px_x < 16 && px_y < 16)
          mask[px_y][px_x] = g[i][y][c];
      }
    x += x1[i] - x0[i];
  }
  for (int y = 0; y < 16; y++)
    for (int x = 0; x < 16; x++) {
      bool near = false;
      for (int dy = -1; dy <= 1 && !near; dy++)
        for (int dx = -1; dx <= 1 && !near; dx++) {
          int yy = y + dy, xx = x + dx;
          near = yy >= 0 && yy < 16 && xx >= 0 && xx < 16 && mask[yy][xx];
        }
      if (mask[y][x] == 2)
        px[y][x] = bright;
      else if (near)
        px[y][x] = dark;
    }
}

bool RandoItemGfx_Build(uint8 a, uint8 *dst) {
  static const struct { uint8 base; bool narrow; const char *text; } kIcons[] = {
    {kGfxBase_Bomb, false, "+5"},    // 0x39: item 0x51, bomb capacity +5
    {kGfxBase_Bomb, false, "+10"},   // 0x3a: item 0x52, bomb capacity +10
    {kGfxBase_Arrow, true, "+5"},    // 0x3b: item 0x53, arrow capacity +5
    {kGfxBase_Arrow, true, "+10"},   // 0x3c: item 0x54, arrow capacity +10
  };
  if (a < kRandoItemGfx_First || a >= kRandoItemGfx_First + countof(kIcons))
    return false;
  const int i = a - kRandoItemGfx_First;
  uint8 tiles[128], px[16][16];
  DecodeItemGfxTo(kIcons[i].base, tiles);
  TilesToPixels(tiles, px);
  if (kIcons[i].narrow)  // the right half belongs to another graphic
    for (int y = 0; y < 16; y++)
      memset(&px[y][8], 0, 8);
  uint8 bright, dark;
  PickTextColors(kItemPal_Upgrades, &bright, &dark);
  StampText(px, kIcons[i].text, bright, dark);
  PixelsToTiles(px, dst);
  return true;
}

// ---------------------------------------------------------------------------
// Y-button badges in the item menu.

static const uint8 kSwapSlots[4] = {1, 2, 5, 13};  // bow, boomerang, mushroom, flute

static uint32 HudColor(int pal, int i) {
  uint16 c = main_palette_buffer[pal * 4 + i];  // BG3 2bpp palettes: CGRAM 0-31
  return (c & 31) << 19 | (c >> 5 & 31) << 11 | (c >> 10 & 31) << 3;
}

// A 7x7 Y button in the colours of the Y item box border (HUD palette 7:
// 1 = the green edge, 3 = the dark rim), with a white Y. Drawn so that its
// bottom right pixel is at (right, bottom).
static void DrawYBadge(Canvas *c, int right, int bottom) {
  static const char *const kBadge[7] = {
    ".ooooo.",
    "ogwgwgo",
    "ogwgwgo",
    "oggwggo",
    "oggwggo",
    "oggwggo",
    ".ooooo.",
  };
  uint32 rim = HudColor(7, 3), green = HudColor(7, 1), white = 0xf8f8f8;
  for (int y = 0; y < 7; y++)
    for (int x = 0; x < 7; x++) {
      char ch = kBadge[y][x];
      if (ch != '.')
        Rd_FillRect(c, right - 6 + x, bottom - 6 + y, 1, 1,
                    ch == 'o' ? rim : ch == 'g' ? green : white);
    }
}

void RandoInvBadges_Draw(uint8 *pixels, int pitch, int width, int height) {
  // Module 0x0E submodule 1 is the item menu; from state 2 on its tilemap is
  // in VRAM and slides in on BG3.
  // With the SwitchLR feature, Y reorders items instead of swapping them.
  if (main_module_index != 14 || submodule_index != 1 || overworld_map_state < 2 ||
      (enhanced_features0 & kFeatures0_SwitchLR) || !Rando_IsActive())
    return;
  const BgLayer *bg = &g_zenv.ppu->bgLayer[2];
  int map_w = bg->tilemapWider ? 512 : 256, map_h = bg->tilemapHigher ? 512 : 256;
  // The menu tilemap is uploaded to VRAM 0x6800 (NMI_UploadTilemap, target 0x22).
  int screen = ((0x6800 - bg->tilemapAdr) >> 10) & 3;
  int sx = bg->tilemapWider ? (screen & 1) : 0;
  int sy = bg->tilemapWider ? (screen >> 1) : (bg->tilemapHigher ? (screen & 1) : 0);
  Canvas c;
  bool init = false;
  for (int i = 0; i < 4; i++) {
    if (!Rando_CanInventorySwap(kSwapSlots[i]))
      continue;
    int offs = Hud_ItemBoxTilemapOffset(kSwapSlots[i]);
    if (offs < 0)
      continue;
    int x = ((sx * 256 + (offs & 31) * 8 - bg->hScroll) % map_w + map_w) % map_w;
    int y = ((sy * 256 + (offs >> 5) * 8 - bg->vScroll) % map_h + map_h) % map_h;
    if (x >= 256 || y >= 224)
      continue;
    if (!init) {
      Rd_InitCanvas(&c, pixels, pitch, width, height);
      init = true;
    }
    // Bottom right corner of the 16x16 item, hanging 1 pixel out of it.
    DrawYBadge(&c, x + 16, y + 16);
  }
}
