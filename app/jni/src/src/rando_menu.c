// New-game settings menu ("Original" vs "Randomizer" + randomizer options),
// drawn on top of the frozen game frame with a small bitmap font.
#include "rando.h"
#include "rando_vt.h"
#include "rando_font.h"
#include "rando_draw.h"
#include "rando_sprite.h"
#include "zelda_rtl.h"
#include "select_file.h"
#include "config.h"
#include "variables.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#ifdef __ANDROID__
#include <SDL.h>
#endif

// Debug last: it's left out when [Randomizer] DebugMode = 0.
enum { kMode_OriginalUS, kMode_OriginalJP, kMode_Rando, kMode_RandoBeginner, kMode_RandoDebug, kMode_Count };

static bool ModeIsRando(int mode) {
  return mode == kMode_Rando || mode == kMode_RandoBeginner || mode == kMode_RandoDebug;
}

enum {
  kRow_Mode,
  kRow_Start,
  kRow_Count,
};

enum {
  kBtn_B = 1 << 0, kBtn_Y = 1 << 1, kBtn_Select = 1 << 2, kBtn_Start = 1 << 3,
  kBtn_Up = 1 << 4, kBtn_Down = 1 << 5, kBtn_Left = 1 << 6, kBtn_Right = 1 << 7,
  kBtn_A = 1 << 8, kBtn_X = 1 << 9, kBtn_L = 1 << 10, kBtn_R = 1 << 11,
};

static struct {
  bool open;
  int slot;
  int row;
  int mode;  // kMode_*
  int page;  // 0: game mode, 1: Link sprite (randomizer, only with .zspr files)
  int sprite, sprite_count;  // 0 = default Link
  int repeat;  // frames Left/Right has been held on the sprite page
  uint16 last_joypad;
  char status[64];
} g_menu = {.mode = kMode_Rando};

static int32 g_seed_counter;

bool RandoMenu_IsOpen(void) {
  return g_menu.open;
}

void RandoMenu_Open(int slot) {
  g_menu.open = true;
  g_menu.slot = slot;
  g_menu.row = 0;
  g_menu.page = 0;
  g_menu.sprite_count = RandoSprite_Scan();
  g_menu.status[0] = 0;
  g_menu.last_joypad = 0xffff;  // ignore buttons still held from naming
}

static int32 RandomSeed(void) {
  uint32 t = (uint32)time(NULL) * 2654435761u + (uint32)(++g_seed_counter) * 40503u +
             (uint32)clock();
  return (int32)(t % 10000000);
}

// "ProgressiveSword" -> "Progressive Sword"
static const char *PrettyName(const char *s) {
  static char buf[64];
  int n = 0;
  for (int i = 0; s[i] && n < 60; i++) {
    if (i && ((s[i] >= 'A' && s[i] <= 'Z' && s[i - 1] >= 'a' && s[i - 1] <= 'z') ||
              (s[i] >= '0' && s[i] <= '9' && !(s[i - 1] >= '0' && s[i - 1] <= '9'))))
      buf[n++] = ' ';
    buf[n++] = s[i];
  }
  buf[n] = 0;
  return buf;
}

static void WriteSpoilerLog(int32 seed, const VtResult *r) {
  char dir[512], path[600];
#ifdef __ANDROID__
  const char *base = SDL_AndroidGetExternalStoragePath();
  snprintf(dir, sizeof(dir), "%s/spoilers", base ? base : ".");
#else
  snprintf(dir, sizeof(dir), "spoilers");
#endif
  mkdir(dir, 0777);
  snprintf(path, sizeof(path), "%s/R%07d.txt", dir, seed);
  FILE *f = fopen(path, "w");
  if (!f)
    return;
  if (r->preset == kVtPreset_Beginner) {
    fprintf(f, "ALttP Randomizer (alttpr.com Beginner preset) for zelda3 - seed R%07d\n", seed);
    fprintf(f, "Standard world, no glitches, basic item placement, 100%% locations, standard\n");
    fprintf(f, "dungeon items, assured weapons, normal item pool, 7 crystals for Ganon's Tower\n");
    fprintf(f, "and Ganon, no hints.\n");
  } else {
    fprintf(f, "ALttP Randomizer (alttpr.com Default preset) for zelda3 - seed R%07d\n", seed);
    fprintf(f, "Open world, no glitches, advanced item placement, standard dungeon items,\n");
    fprintf(f, "randomized weapons, normal item pool, 7 crystals for Ganon's Tower and Ganon.\n");
  }
  static const struct { uint16 msg; const char *name; } kTileNames[15] = {
    {0xb4, "Eastern Palace"}, {0xb5, "Tower of Hera (4F)"}, {0xb8, "Spectacle Rock Cave"},
    {0xb9, "Swamp Palace entrance"}, {0xba, "Thieves' Town (upstairs)"}, {0xbb, "Misery Mire"},
    {0xbf, "Palace of Darkness"}, {0xc0, "Desert Palace (torch room)"}, {0xc1, "Castle Tower"},
    {0xc2, "Ice Palace (large room)"}, {0xc3, "Turtle Rock"}, {0xc4, "Ice Palace entrance"},
    {0xc5, "Ice Palace (stalfos knights)"}, {0xc6, "Tower of Hera entrance"}, {0x179, "Dark World south-east cave"},
  };
  if (r->preset != kVtPreset_Beginner)
    fprintf(f, "\nHint tiles\n----------\n");
  for (int i = 0; i < kVtNumHintTiles && r->preset != kVtPreset_Beginner; i++) {
    const char *name = "?";
    for (int j = 0; j < 15; j++)
      if (kTileNames[j].msg == r->hint_msg[i]) name = kTileNames[j].name;
    char text[kVtHintLen];
    snprintf(text, sizeof(text), "%s", r->hint_text[i]);
    for (char *c = text; *c; c++) if (*c == '\n') *c = ' ';
    fprintf(f, "%-30s %s\n", name, text);
  }
  for (int reg = 0; reg < kVtNumRegions; reg++) {
    fprintf(f, "\n%s\n", kVtRegions[reg].name);
    for (const char *s = kVtRegions[reg].name; *s; s++) fputc('-', f);
    fputc('\n', f);
    for (int l = 0; l < kVtNumLocations; l++) {
      if (kVtLocations[l].region != reg)
        continue;
      int it = r->loc_item[l];
      fprintf(f, "%-55s %s\n", kVtLocations[l].name, it >= 0 ? PrettyName(kVtItems[it].name) : "-");
    }
  }
  fclose(f);
}

static void Confirm(void) {
  uint8 *sram = g_zenv.sram + g_menu.slot * 0x500;
  if (g_menu.mode == kMode_OriginalUS) {
    g_menu.open = false;
    return;
  }
  if (g_menu.mode == kMode_OriginalJP) {
    Rando_MarkJp10Save(sram);
    Intro_FixCksum(sram);
    ZeldaWriteSram();
    g_menu.open = false;
    return;
  }
  if (g_menu.page == 0) {
    if (g_menu.sprite_count > 0) {  // no files: no sprite page
      if (g_menu.sprite > g_menu.sprite_count)
        g_menu.sprite = 0;
      g_menu.page = 1;
      g_menu.status[0] = 0;
      return;
    }
    g_menu.sprite = 0;
  }
  static VtResult result;
  int preset = g_menu.mode == kMode_RandoBeginner ? kVtPreset_Beginner : kVtPreset_Default;
  int32 seed = RandomSeed();
  bool ok = false;
  for (int tries = 0; tries < 50 && !ok; tries++) {
    ok = VtGen_Generate(seed, preset, &result);
    if (!ok)
      seed = RandomSeed();
  }
  if (!ok) {
    snprintf(g_menu.status, sizeof(g_menu.status), "Generation failed. Try again.");
    return;
  }
  Rando_InitNewSave(sram, seed, preset, g_menu.mode == kMode_RandoDebug && !g_config.rando_disable_debug);
  uint32 sprite_hash = g_menu.page == 1 ? RandoSprite_Hash(g_menu.sprite) : 0;
  for (int i = 0; i < 4; i++)
    sram[kRandoSave_Sprite + i] = sprite_hash >> (i * 8);
  Intro_FixCksum(sram);
  ZeldaWriteSram();
  WriteSpoilerLog(seed, &result);
  g_menu.open = false;
}

static void SpritePage_Update(uint16 joypad, uint16 pressed) {
  int n = g_menu.sprite_count + 1;  // + the default Link
  int step = 0;
  if (joypad & (kBtn_Left | kBtn_Right)) {
    // Held: repeat after 20 frames, then every 4 (there can be hundreds).
    int r = g_menu.repeat++;
    if (r == 0 || (r >= 20 && (r - 20) % 4 == 0))
      step = (joypad & kBtn_Left) ? -1 : 1;
  } else {
    g_menu.repeat = 0;
  }
  if (pressed & kBtn_L) step = -10;
  if (pressed & kBtn_R) step = 10;
  if (step)
    g_menu.sprite = ((g_menu.sprite + step) % n + n) % n;
  if (pressed & kBtn_B) {
    g_menu.page = 0;
    g_menu.status[0] = 0;
  } else if (pressed & (kBtn_A | kBtn_Start)) {
    Confirm();
  }
}

void RandoMenu_Update(uint16 joypad) {
  uint16 pressed = joypad & ~g_menu.last_joypad;
  g_menu.last_joypad = joypad;
  if (g_menu.page == 1) {
    SpritePage_Update(joypad, pressed);
    return;
  }
  if (!pressed)
    return;
  g_menu.status[0] = 0;
  if (pressed & (kBtn_Up | kBtn_Down | kBtn_Select))
    g_menu.row ^= 1;
  int num_modes = g_config.rando_disable_debug ? kMode_RandoDebug : kMode_Count;  // [Randomizer] DebugMode in zelda3.ini
  if (g_menu.mode >= num_modes)
    g_menu.mode = kMode_Rando;
  if (pressed & kBtn_Left && g_menu.row == kRow_Mode)
    g_menu.mode = (g_menu.mode + num_modes - 1) % num_modes;
  if (pressed & kBtn_Right && g_menu.row == kRow_Mode)
    g_menu.mode = (g_menu.mode + 1) % num_modes;
  if (pressed & (kBtn_A | kBtn_Start)) {
    if (g_menu.row == kRow_Start || (pressed & kBtn_Start))
      Confirm();
    else
      g_menu.mode = (g_menu.mode + 1) % num_modes;
  }
}

// ---------------------------------------------------------------------------
// Drawing

void Rd_FillRect(Canvas *c, int x, int y, int w, int h, uint32 color) {
  x = c->ox + x * c->scale, y = c->oy + y * c->scale, w *= c->scale, h *= c->scale;
  if (x < 0) w += x, x = 0;
  if (y < 0) h += y, y = 0;
  if (x + w > c->width) w = c->width - x;
  if (y + h > c->height) h = c->height - y;
  for (int j = 0; j < h; j++) {
    uint32 *row = (uint32 *)(c->pixels + (y + j) * c->pitch) + x;
    for (int i = 0; i < w; i++)
      row[i] = color;
  }
}

void Rd_DarkenAll(Canvas *c) {
  for (int j = 0; j < c->height; j++) {
    uint32 *row = (uint32 *)(c->pixels + j * c->pitch);
    for (int i = 0; i < c->width; i++)
      row[i] = (row[i] >> 2) & 0x3f3f3f;
  }
}

void Rd_DrawChar(Canvas *c, int x, int y, char ch, uint32 color) {
  if (ch < 32 || ch > 126)
    return;
  const uint8 *g = kRandoFont6x12[ch - 32];
  for (int row = 0; row < 12; row++) {
    for (int col = 0; col < 6; col++) {
      if (g[row] & (0x80 >> col))
        Rd_FillRect(c, x + col, y + row, 1, 1, color);
    }
  }
}

void Rd_DrawText(Canvas *c, int x, int y, const char *s, uint32 color) {
  for (; *s; s++, x += 6)
    Rd_DrawChar(c, x, y, *s, color);
}

void Rd_DrawTextCentered(Canvas *c, int y, const char *s, uint32 color) {
  Rd_DrawText(c, (256 - (int)strlen(s) * 6) / 2, y, s, color);
}


static uint32 Bgr555ToRgb(uint16 w) {
  uint32 r = w & 31, g = w >> 5 & 31, b = w >> 10 & 31;
  return (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
}

// Draws a 16x16 cell of the Link sheet (two tiles per row, rows 0x200 apart).
static void DrawLinkCell(Canvas *c, const uint8 *gfx, const uint16 *pal, int off, int x, int y, int s) {
  for (int ty = 0; ty < 2; ty++) {
    for (int tx = 0; tx < 2; tx++) {
      const uint8 *t = gfx + off + ty * 0x200 + tx * 32;
      for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 8; col++) {
          int b = 7 - col;
          int v = (t[row * 2] >> b & 1) | (t[row * 2 + 1] >> b & 1) << 1 |
                  (t[16 + row * 2] >> b & 1) << 2 | (t[17 + row * 2] >> b & 1) << 3;
          if (v)
            Rd_FillRect(c, x + (tx * 8 + col) * s, y + (ty * 8 + row) * s, s, s, Bgr555ToRgb(pal[v - 1]));
        }
      }
    }
  }
}

// Link facing down (the game's poses 5-9: head 0x40, bodies 0x4c0/0x500/0x540).
static void DrawLinkPreview(Canvas *c, const uint8 *gfx, const uint16 *pal, int x, int y, int s, int frame) {
  static const uint16 kBodies[4] = {0x4c0, 0x500, 0x4c0, 0x540};
  DrawLinkCell(c, gfx, pal, kBodies[frame & 3], x, y + 8 * s, s);
  DrawLinkCell(c, gfx, pal, 0x40, x, y, s);
}

static void SpritePage_Draw(Canvas *c, uint8 anim) {
  char buf[64];
  snprintf(buf, sizeof(buf), "File %d  -  Link Sprite", g_menu.slot + 1);
  Rd_DrawGameTextCentered(c, 26, buf, kGF_Gold, kGF_Black);
  Rd_DrawGameDivider(c, 24, 42, 208);

  // Name with arrows, shortened to fit the box.
  char name[48];
  snprintf(name, sizeof(name), "%s", RandoSprite_Name(g_menu.sprite));
  for (int len = strlen(name); len > 3 && Rd_GameTextWidth(name) > 168; len--)
    strcpy(name + len - 4, "...");
  int w = Rd_GameTextWidth(name);
  int x = (256 - w) / 2;
  Rd_DrawGameText(c, x, 50, name, kGF_Gold, kGF_Navy);
  int bump = (anim & 0x20) ? 2 : 0;
  Rd_DrawGameText(c, x - 14 - bump, 50, GF_LEFT, kGF_Gold, kGF_Navy);
  Rd_DrawGameText(c, x + w + 6 + bump, 50, GF_RIGHT, kGF_Gold, kGF_Navy);
  const char *author = RandoSprite_Author(g_menu.sprite);
  if (author[0]) {
    snprintf(buf, sizeof(buf), "by %s", author);
    for (int len = strlen(buf); len > 3 && Rd_GameTextWidth(buf) > 200; len--)
      strcpy(buf + len - 4, "...");
    Rd_DrawGameTextCentered(c, 66, buf, kGF_Grey, kGF_DimOutline);
  }

  // Green, blue and red mail, walking.
  const uint8 *gfx;
  const uint16 *pal;
  if (RandoSprite_Preview(g_menu.sprite, &gfx, &pal)) {
    for (int m = 0; m < 3; m++)
      DrawLinkPreview(c, gfx, pal + m * 15, 76 + m * 36, 86, 2, anim >> 3);
  } else {
    Rd_DrawGameTextCentered(c, 104, "Can't read this file.", kGF_Red, kGF_Black);
  }

  Rd_DrawGameBox(c, 80, 144, 96, 24);
  Rd_DrawGameTextCentered(c, 148, "Start Game", kGF_Gold, kGF_Navy);
  if (g_menu.status[0]) {
    Rd_DrawGameTextCentered(c, 172, g_menu.status, kGF_Red, kGF_Black);
  } else {
    snprintf(buf, sizeof(buf), "%d / %d", g_menu.sprite + 1, g_menu.sprite_count + 1);
    Rd_DrawGameTextCentered(c, 170, buf, kGF_Grey, kGF_DimOutline);
  }
  Rd_DrawGameTextCentered(c, 186, GF_LEFT GF_RIGHT " Change  " GF_A " Begin  " GF_B " Back",
                          kGF_Grey, kGF_DimOutline);
}

void RandoMenu_Draw(uint8 *pixels, int pitch, int width, int height) {
  if (!g_menu.open)
    return;
  Canvas c;
  Rd_InitCanvas(&c, pixels, pitch, width, height);
  Rd_DrawGameBox(&c, 16, 16, 224, 192);  // over the file select screen at full brightness
  static uint8 anim;  // the game is paused while the menu is open
  anim++;
  if (g_menu.page == 1) {
    SpritePage_Draw(&c, anim);
    return;
  }

  char buf[64];
  snprintf(buf, sizeof(buf), "File %d  -  New Game", g_menu.slot + 1);
  Rd_DrawGameTextCentered(&c, 26, buf, kGF_Gold, kGF_Black);
  Rd_DrawGameDivider(&c, 24, 42, 208);

  // Game mode selector
  static const char *const kModes[kMode_Count] = {"Original (US)", "Original (JP 1.0)", "Randomizer",
                                                  "Randomizer (Beginner)", "Randomizer (debug)"};
  bool sel = g_menu.row == kRow_Mode;
  uint32 fill = sel ? kGF_Gold : kGF_White;
  Rd_DrawGameTextCentered(&c, 52, "Game Mode", kGF_Grey, kGF_DimOutline);
  int w = Rd_GameTextWidth(kModes[g_menu.mode]);
  int x = (256 - w) / 2;
  Rd_DrawGameText(&c, x, 68, kModes[g_menu.mode], fill, kGF_Navy);
  if (sel && (anim & 0x20)) {
    Rd_DrawGameText(&c, x - 16, 68, GF_LEFT, kGF_Gold, kGF_Navy);
    Rd_DrawGameText(&c, x + w + 8, 68, GF_RIGHT, kGF_Gold, kGF_Navy);
  } else {
    Rd_DrawGameText(&c, x - 14, 68, GF_LEFT, fill, kGF_Navy);
    Rd_DrawGameText(&c, x + w + 6, 68, GF_RIGHT, fill, kGF_Navy);
  }

  static const char *const kDesc[kMode_Count][3] = {
    {"", "The unmodified game.", ""},
    {"The unmodified game with JP 1.0", "glitches: item dash, spinspeed,", "fake flippers, block erase."},
    {"alttpr.com default settings.", "Open world, random weapons,", "7 crystals for GT and Ganon."},
    {"alttpr.com beginner settings.", "Classic start, sword from the", "start, every item reachable."},
    {"Randomizer with all items,", "invincible. Press L and R in", "game for the dungeon warp menu."},
  };
  for (int i = 0; i < 3; i++)
    Rd_DrawGameTextCentered(&c, 92 + i * 15, kDesc[g_menu.mode][i], kGF_Grey, kGF_DimOutline);

  // Start button: a small text box of its own
  sel = g_menu.row == kRow_Start;
  Rd_DrawGameBox(&c, 80, 144, 96, 24);
  bool has_sprite_page = g_menu.sprite_count > 0 && ModeIsRando(g_menu.mode);
  Rd_DrawGameTextCentered(&c, 148, has_sprite_page ? "Next" : "Start Game", sel ? kGF_Gold : kGF_White, kGF_Navy);
  if (sel)
    Rd_DrawGameText(&c, 66, 148, ">", kGF_Gold, kGF_Black);

  if (g_menu.status[0])
    Rd_DrawGameTextCentered(&c, 172, g_menu.status, kGF_Red, kGF_Black);
  else
    Rd_DrawGameTextCentered(&c, 186, g_menu.row == kRow_Mode ?
                            GF_LEFT GF_RIGHT " Change    " GF_DOWN " Next" :
                            has_sprite_page ? GF_A " or Start  Next    " GF_UP " Back" :
                            GF_A " or Start  Begin    " GF_UP " Back", kGF_Grey, kGF_DimOutline);
}

// Show the seed of randomizer files (and "JP 1.0" for JP files) on the file
// select screen, in the game's small font in the free row under the hearts
// (the hearts are BG tiles at x 144-223, rows y 72-87 for file 1).
void RandoMenu_DrawFileSelect(uint8 *pixels, int pitch, int width, int height) {
  Canvas c = {pixels, pitch, width, height};
  c.scale = height / 224;
  if (c.scale < 1) c.scale = 1;
  c.ox = (width - 256 * c.scale) / 2;
  c.oy = (height - 224 * c.scale) / 2;
  for (int slot = 0; slot < 3; slot++) {
    const char *label = Rando_SlotLabel(slot);
    if (label[0])
      Rd_DrawSmallText(&c, 144, 88 + slot * 32, label, kGF_Gold, kGF_Black);
  }
}

const char *Rando_SlotLabel(int slot) {
  static char buf[16];
  const uint8 *s = g_zenv.sram + slot * 0x500;
  if (Rando_SaveIsJp10(s))
    return "JP 1.0";
  if (s[kRandoSave_Magic] != 'R' || s[kRandoSave_Magic + 1] != 'Z' || s[kRandoSave_Version] != kRandoSaveVersion)
    return "";
  int32 seed = (int32)(s[kRandoSave_Seed] | s[kRandoSave_Seed + 1] << 8 |
                       s[kRandoSave_Seed + 2] << 16 | (uint32)s[kRandoSave_Seed + 3] << 24);
  snprintf(buf, sizeof(buf), "R%07d", seed);
  return buf;
}

// ---------------------------------------------------------------------------
// Debug dungeon warp menu
static const struct { const char *name; uint8 entrance; bool dark; } kWarps[] = {
  {"Hyrule Castle", 0x04, false},
  {"Eastern Palace", 0x08, false},
  {"Desert Palace", 0x09, false},
  {"Tower of Hera", 0x33, false},
  {"Agahnim's Tower", 0x24, false},
  {"Palace of Darkness", 0x26, true},
  {"Swamp Palace", 0x25, true},
  {"Skull Woods", 0x2a, true},
  {"Thieves' Town", 0x34, true},
  {"Ice Palace", 0x2d, true},
  {"Misery Mire", 0x27, true},
  {"Turtle Rock", 0x35, true},
  {"Ganon's Tower", 0x37, true},
};
enum { kNumWarps = sizeof(kWarps) / sizeof(kWarps[0]) };
// Rows past the warps: debug toggles.
enum { kWarpRow_Flippers = kNumWarps, kNumWarpRows };

static struct {
  bool open;
  int row;
  uint16 last_joypad;
} g_warp;

bool RandoWarp_IsOpen(void) {
  return g_warp.open;
}

void RandoWarp_Open(void) {
  g_warp.open = true;
  g_warp.last_joypad = 0xffff;
}

void RandoWarp_Update(uint16 joypad) {
  uint16 pressed = joypad & ~g_warp.last_joypad;
  g_warp.last_joypad = joypad;
  if (pressed & kBtn_Up) g_warp.row = (g_warp.row + kNumWarpRows - 1) % kNumWarpRows;
  if (pressed & kBtn_Down) g_warp.row = (g_warp.row + 1) % kNumWarpRows;
  if (pressed & (kBtn_B | kBtn_Select))
    g_warp.open = false;
  if (g_warp.row == kWarpRow_Flippers) {
    // Item and swim ability together, as if never found (for fake flippers).
    if (pressed & (kBtn_A | kBtn_Start | kBtn_Left | kBtn_Right)) {
      link_item_flippers = !link_item_flippers;
      link_ability_flags = link_item_flippers ? (link_ability_flags | 2) : (link_ability_flags & ~2);
    }
  } else if (pressed & (kBtn_A | kBtn_Start)) {
    Rando_WarpToEntrance(kWarps[g_warp.row].entrance, kWarps[g_warp.row].dark);
    g_warp.open = false;
  }
}

void RandoWarp_Draw(uint8 *pixels, int pitch, int width, int height) {
  if (!g_warp.open)
    return;
  Canvas c = {pixels, pitch, width, height};
  c.scale = height / 224;
  if (c.scale < 1) c.scale = 1;
  c.ox = (width - 256 * c.scale) / 2;
  c.oy = (height - 224 * c.scale) / 2;
  Rd_DarkenAll(&c);
  Rd_DrawGameBox(&c, 40, 8, 176, 208);
  Rd_DrawGameTextCentered(&c, 13, "Warp to Dungeon", kGF_Gold, kGF_Black);
  for (int i = 0; i < kNumWarps; i++) {
    bool sel = i == g_warp.row;
    if (sel)
      Rd_DrawGameText(&c, 60, 30 + i * 12, ">", kGF_Gold, kGF_Black);
    Rd_DrawGameText(&c, 74, 30 + i * 12, kWarps[i].name, sel ? kGF_Gold : kGF_White, kGF_Navy);
  }
  bool sel = g_warp.row == kWarpRow_Flippers;
  int y = 30 + kWarpRow_Flippers * 12;
  if (sel)
    Rd_DrawGameText(&c, 60, y, ">", kGF_Gold, kGF_Black);
  Rd_DrawGameText(&c, 74, y, link_item_flippers ? "Flippers: On" : "Flippers: Off",
                  sel ? kGF_Gold : kGF_White, kGF_Navy);
  Rd_DrawGameTextCentered(&c, 199, sel ? GF_A " Toggle    " GF_B " Close" : GF_A " Warp    " GF_B " Cancel",
                          kGF_Grey, kGF_DimOutline);
}

void Rd_InitCanvas(Canvas *c, uint8 *pixels, int pitch, int width, int height) {
  c->pixels = pixels, c->pitch = pitch, c->width = width, c->height = height;
  c->scale = height / 224;
  if (c->scale < 1) c->scale = 1;
  c->ox = (width - 256 * c->scale) / 2;
  c->oy = (height - 224 * c->scale) / 2;
}
