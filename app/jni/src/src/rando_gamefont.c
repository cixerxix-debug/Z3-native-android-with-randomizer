// Draws text and windows for the randomizer overlays using the game's own
// assets: the dialogue font (variable width, 2bpp) and the text box border
// tiles / HUD palette from zelda3_assets.dat.
#include "rando_draw.h"
#include "assets.h"
#include "load_gfx.h"
#include <string.h>

static const uint8 *g_font, *g_font_widths;
static uint8 g_hud_gfx[0x1000];  // HUD 2bpp sheet 0x6b (BG3 tiles 0x80-0xff)
static uint8 g_menu_font[0x1000];  // HUD 2bpp sheet 0x69: the item menu's 8x8 font (BG3 tiles 0x100-0x17f)
static uint32 g_border_pal[4];
static uint32 g_menu_pal[4];  // HUD palette 7: the item menu's green border
static bool g_gf_ready;

static uint32 Bgr555ToRgb(uint16 c) {
  uint32 r = (c & 31) << 3, g = (c >> 5 & 31) << 3, b = (c >> 10 & 31) << 3;
  return r << 16 | g << 8 | b;
}

static void GameFont_Init(void) {
  if (g_gf_ready)
    return;
  MemBlk blk = kDialogueFont(0);  // US font, matches the alphabet below
  g_font = FindIndexInMemblk(blk, 0).ptr;
  g_font_widths = FindIndexInMemblk(blk, 1).ptr;
  Decomp_spr(g_hud_gfx, 0x6b);
  Decomp_spr(g_menu_font, 0x69);
  for (int i = 0; i < 4; i++)  // BG3 palette 2, as used by the text box border
    g_border_pal[i] = Bgr555ToRgb(kHudPalData[2 * 4 + i]);
  for (int i = 0; i < 4; i++)
    g_menu_pal[i] = Bgr555ToRgb(kHudPalData[7 * 4 + i]);
  g_gf_ready = true;
}

// Glyphs missing from the game font, in the same style (1 = outline, 2 = fill).
static const struct { char ch; uint8 width; const char *rows[16]; } kExtraGlyphs[] = {
  {'/', 7, {"", "....111", "....121", "...1221", "...1211", "...121", "..1221", "..1211",
            "..121", ".1221", ".1211", ".121", "1221", "1111"}},
  {':', 4, {"", "", "", "", "1111", "1221", "1221", "1111", "", "", "1111", "1221", "1221", "1111"}},
};

static int MapChar(unsigned char ch) {
  if (ch >= 'A' && ch <= 'Z') return ch - 'A';
  if (ch >= 'a' && ch <= 'z') return 26 + ch - 'a';
  if (ch >= '0' && ch <= '9') return 52 + ch - '0';
  switch (ch) {
  case '!': return 62;  case '?': return 63;  case '-': return 64;  case '.': return 65;
  case ',': return 66;  case '>': return 68;  case '(': return 69;  case ')': return 70;
  case '"': return 76;  case '\'': return 81; case ' ': return 89;  case '<': return 90;
  case 0x01: return 79;  // left arrow
  case 0x02: return 80;  // right arrow
  case 0x03: return 77;  // up arrow
  case 0x04: return 78;  // down arrow
  case 0x05: return 91;  // A button
  case 0x06: return 92;  // B button
  case 0x0e: return 93;  // X button
  case 0x0f: return 94;  // Y button
  case 0x10: return 74;  // Link face, left half
  case 0x11: return 75;  // Link face, right half
  }
  for (int i = 0; i < (int)countof(kExtraGlyphs); i++)
    if (kExtraGlyphs[i].ch == ch) return 0x100 + i;
  return -1;
}

static int GlyphWidth(int g) {
  if (g < 0) return 4;
  if (g >= 0x100) return kExtraGlyphs[g - 0x100].width;
  return g_font_widths[g];
}

int Rd_GameTextWidth(const char *s) {
  GameFont_Init();
  int w = 0;
  for (; *s; s++)
    w += GlyphWidth(MapChar(*s));
  return w;
}

static void DrawGlyph(Canvas *c, int x, int y, int g, uint32 fill, uint32 outline) {
  uint32 cols[4] = {0, outline, fill, 0xc00000};
  for (int row = 0; row < 16; row++) {
    for (int col = 0; col < 8; col++) {
      int idx;
      if (g >= 0x100) {
        const char *r = kExtraGlyphs[g - 0x100].rows[row];
        if (!r || col >= (int)strlen(r) || r[col] == '.') continue;
        idx = r[col] - '0';
      } else {
        int tile = (g & 0x70) * 2 + (g & 0xf) + (row >> 3) * 16;
        const uint8 *p = g_font + tile * 16 + (row & 7) * 2;
        idx = (p[0] >> (7 - col) & 1) | (p[1] >> (7 - col) & 1) << 1;
      }
      if (idx)
        Rd_FillRect(c, x + col, y + row, 1, 1, cols[idx]);
    }
  }
}

int Rd_DrawGameText(Canvas *c, int x, int y, const char *s, uint32 fill, uint32 outline) {
  GameFont_Init();
  for (; *s; s++) {
    int g = MapChar(*s);
    if (g >= 0)
      DrawGlyph(c, x, y, g, fill, outline);
    x += GlyphWidth(g);
  }
  return x;
}

void Rd_DrawGameTextCentered(Canvas *c, int y, const char *s, uint32 fill, uint32 outline) {
  Rd_DrawGameText(c, (256 - Rd_GameTextWidth(s)) / 2, y, s, fill, outline);
}

// Draws BG3 tile `t` (0x80..0xff) with SNES-style flip bits.
static void DrawHudTilePal(Canvas *c, int x, int y, int t, bool hflip, bool vflip, const uint32 *pal) {
  const uint8 *tp = g_hud_gfx + (t - 0x80) * 16;
  for (int row = 0; row < 8; row++) {
    const uint8 *p = tp + (vflip ? 7 - row : row) * 2;
    for (int col = 0; col < 8; col++) {
      int b = hflip ? col : 7 - col;
      int idx = (p[0] >> b & 1) | (p[1] >> b & 1) << 1;
      if (idx)
        Rd_FillRect(c, x + col, y + row, 1, 1, pal[idx]);
    }
  }
}

static void DrawHudTile(Canvas *c, int x, int y, int t, bool hflip, bool vflip) {
  DrawHudTilePal(c, x, y, t, hflip, vflip, g_border_pal);
}

// A text box like the game's dialogue window. x, y, w, h are in pixels;
// w and h are rounded down to whole 8x8 tiles.
void Rd_DrawGameBox(Canvas *c, int x, int y, int w, int h) {
  GameFont_Init();
  int tw = w >> 3, th = h >> 3;
  if (tw < 2 || th < 2)
    return;
  Rd_FillRect(c, x + 2, y + 2, tw * 8 - 4, th * 8 - 4, 0x000000);
  for (int j = 0; j < th; j++) {
    for (int i = 0; i < tw; i++) {
      bool top = j == 0, bottom = j == th - 1, left = i == 0, right = i == tw - 1;
      int px = x + i * 8, py = y + j * 8;
      if ((top || bottom) && (left || right))
        DrawHudTile(c, px, py, 0xf3, right, bottom);
      else if (top || bottom)
        DrawHudTile(c, px, py, 0xf4, false, bottom);
      else if (left || right)
        DrawHudTile(c, px, py, 0xc8, right, false);
    }
  }
}

// The game's small 8x8 text: the item menu's capital letters (sheet 0x69,
// A-Z at tiles 0x50-0x69, colour 2 on a colour 3 cell) and the HUD digits
// (sheet 0x6b tiles 0x10-0x19, colour 2 with a colour 3 shadow). Fixed 8
// pixel advance; '.' is the menu font's dot moved down to the baseline.
int Rd_DrawSmallText(Canvas *c, int x, int y, const char *s, uint32 fill, uint32 shadow) {
  GameFont_Init();
  for (; *s; s++, x += 8) {
    const uint8 *tp;
    int dy = 0;
    bool is_digit = false;
    if (*s >= 'A' && *s <= 'Z')
      tp = g_menu_font + (0x50 + *s - 'A') * 16;
    else if (*s >= '0' && *s <= '9')
      tp = g_hud_gfx + (0x10 + *s - '0') * 16, is_digit = true;
    else if (*s == '.')
      tp = g_menu_font + 0x6a * 16, dy = 2;
    else
      continue;
    for (int row = 0; row < 8; row++)
      for (int col = 0; col < 8; col++) {
        int idx = (tp[row * 2] >> (7 - col) & 1) | (tp[row * 2 + 1] >> (7 - col) & 1) << 1;
        if (idx == 2)
          Rd_FillRect(c, x + col, y + row + dy, 1, 1, fill);
        else if (idx == 3 && is_digit)  // the letters' colour 3 is the whole cell
          Rd_FillRect(c, x + col, y + row + dy, 1, 1, shadow);
      }
  }
  return x;
}

// A window frame like the item menu's (tiles 0xfb corner, 0xfc side, 0xf9
// top in HUD palette 7). Only its 4 outer pixels are coloured; the rest of
// the 8 pixel border is the black inside, as in the game. x, y, w, h are in
// pixels and rounded down to whole tiles.
void Rd_DrawMenuFrame(Canvas *c, int x, int y, int w, int h) {
  GameFont_Init();
  int tw = w >> 3, th = h >> 3;
  if (tw < 2 || th < 2)
    return;
  for (int j = 0; j < th; j++) {
    for (int i = 0; i < tw; i++) {
      bool top = j == 0, bottom = j == th - 1, left = i == 0, right = i == tw - 1;
      int px = x + i * 8, py = y + j * 8;
      if ((top || bottom) && (left || right))
        DrawHudTilePal(c, px, py, 0xfb, right, bottom, g_menu_pal);
      else if (top || bottom)
        DrawHudTilePal(c, px, py, 0xf9, false, bottom, g_menu_pal);
      else if (left || right)
        DrawHudTilePal(c, px, py, 0xfc, right, false, g_menu_pal);
    }
  }
}

// A horizontal divider made from the box's top edge tile.
void Rd_DrawGameDivider(Canvas *c, int x, int y, int w) {
  GameFont_Init();
  for (int i = 0; i < (w >> 3); i++)
    DrawHudTile(c, x + i * 8, y, 0xf4, false, false);
}

void Rd_ShadeRect(Canvas *c, int x, int y, int w, int h) {
  x = c->ox + x * c->scale, y = c->oy + y * c->scale, w *= c->scale, h *= c->scale;
  if (x < 0) w += x, x = 0;
  if (y < 0) h += y, y = 0;
  if (x + w > c->width) w = c->width - x;
  if (y + h > c->height) h = c->height - y;
  for (int j = 0; j < h; j++) {
    uint32 *row = (uint32 *)(c->pixels + (y + j) * c->pitch) + x;
    for (int i = 0; i < w; i++)
      row[i] = (row[i] >> 2) & 0x3f3f3f;
  }
}
