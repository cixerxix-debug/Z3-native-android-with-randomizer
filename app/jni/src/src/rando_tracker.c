// Randomizer item tracker (replaces the map screen in randomizer saves).
// Map spot positions come from alttprtracker.com (1500x1500 per world).
// Reachability uses the same logic as the item placement.
#include "rando.h"
#include "rando_vt.h"
#include "rando_draw.h"
#include "assets.h"
#include "variables.h"
#include "load_gfx.h"
#include "zelda_rtl.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct TrackerSpot {
  uint8 world;  // 0 light, 1 dark
  uint16 x, y;  // tracker coordinates (0..1500)
  const char *title;
  const char *locs[8];  // location names (NULL terminated) or a region name prefixed with '@'
} TrackerSpot;

static const TrackerSpot kSpots[] = {
  // Light world
  {0, 894, 624, "Link's Uncle", {"Link's Uncle"}},
  {0, 826, 644, "Secret Passage", {"Secret Passage"}},
  {0, 691, 410, "Sanctuary", {"Sanctuary"}},
  {0, 1216, 660, "Sahasrahla's Hut", {"Sahasrahla's Hut - Left", "Sahasrahla's Hut - Middle", "Sahasrahla's Hut - Right"}},
  {0, 1216, 684, "Sahasrahla", {"Sahasrahla"}},
  {0, 1201, 502, "Potion Shop", {"Potion Shop"}},
  {0, 1457, 187, "King Zora", {"King Zora"}},
  {0, 1427, 187, "Zora's Ledge", {"Zora's Ledge"}},
  {0, 1350, 208, "Waterfall Fairy", {"Waterfall Fairy - Left", "Waterfall Fairy - Right"}},
  {0, 62, 74, "Master Sword Pedestal", {"Master Sword Pedestal"}},
  {0, 902, 444, "King's Tomb", {"King's Tomb"}},
  {0, 240, 850, "Kakariko Tavern", {"Kakariko Tavern"}},
  {0, 146, 814, "Chicken House", {"Chicken House"}},
  {0, 38, 639, "Kakariko Well", {"Kakariko Well - Top", "Kakariko Well - Left", "Kakariko Well - Middle", "Kakariko Well - Right", "Kakariko Well - Bottom"}},
  {0, 193, 632, "Blind's Hideout", {"Blind's Hideout - Top", "Blind's Hideout - Left", "Blind's Hideout - Right", "Blind's Hideout - Far Left", "Blind's Hideout - Far Right"}},
  {0, 595, 440, "Pegasus Rocks", {"Pegasus Rocks"}},
  {0, 144, 698, "Bottle Merchant", {"Bottle Merchant"}},
  {0, 486, 844, "Magic Bat", {"Magic Bat"}},
  {0, 234, 807, "Sick Kid", {"Sick Kid"}},
  {0, 283, 194, "Lost Woods Hideout", {"Lost Woods Hideout"}},
  {0, 450, 110, "Lumberjack Tree", {"Lumberjack Tree"}},
  {0, 855, 416, "Graveyard Ledge", {"Graveyard Ledge"}},
  {0, 185, 135, "Mushroom", {"Mushroom"}},
  {0, 703, 1405, "Floodgate Chest", {"Floodgate Chest"}},
  {0, 677, 1394, "Sunken Treasure", {"Sunken Treasure"}},
  {0, 820, 1037, "Link's House", {"Link's House"}},
  {0, 298, 1242, "Aginah's Cave", {"Aginah's Cave"}},
  {0, 978, 1412, "Mini Moldorm Cave", {"Mini Moldorm Cave - Far Left", "Mini Moldorm Cave - Left", "Mini Moldorm Cave - Right", "Mini Moldorm Cave - Far Right", "Mini Moldorm Cave - NPC"}},
  {0, 1342, 1160, "Ice Rod Cave", {"Ice Rod Cave"}},
  {0, 1059, 1045, "Hobo", {"Hobo"}},
  {0, 328, 1380, "Bombos Tablet", {"Bombos Tablet"}},
  {0, 399, 1242, "Cave 45", {"Cave 45"}},
  {0, 263, 1165, "Checkerboard Cave", {"Checkerboard Cave"}},
  {0, 243, 990, "Library", {"Library"}},
  {0, 148, 1080, "Maze Race", {"Maze Race"}},
  {0, 38, 1375, "Desert Ledge", {"Desert Ledge"}},
  {0, 1091, 1244, "Lake Hylia Island", {"Lake Hylia Island"}},
  {0, 435, 992, "Flute Spot", {"Flute Spot"}},
  {0, 609, 286, "Old Man", {"Old Man"}},
  {0, 732, 220, "Spectacle Rock Cave", {"Spectacle Rock Cave"}},
  {0, 630, 28, "Ether Tablet", {"Ether Tablet"}},
  {0, 761, 121, "Spectacle Rock", {"Spectacle Rock"}},
  {0, 1195, 140, "Spiral Cave", {"Spiral Cave"}},
  {0, 1266, 140, "Mimic Cave", {"Mimic Cave"}},
  {0, 1283, 222, "Paradox Cave", {"Paradox Cave Lower - Far Left", "Paradox Cave Lower - Left", "Paradox Cave Lower - Right", "Paradox Cave Lower - Far Right", "Paradox Cave Lower - Middle", "Paradox Cave Upper - Left", "Paradox Cave Upper - Right"}},
  {0, 1220, 26, "Floating Island", {"Floating Island"}},
  // Dark world
  {1, 1265, 223, "Superbunny Cave", {"Superbunny Cave - Top", "Superbunny Cave - Bottom"}},
  {1, 1247, 99, "Hookshot Cave", {"Hookshot Cave - Top Right", "Hookshot Cave - Top Left", "Hookshot Cave - Bottom Left", "Hookshot Cave - Bottom Right"}},
  {1, 862, 221, "Spike Cave", {"Spike Cave"}},
  {1, 1341, 257, "Catfish", {"Catfish"}},
  {1, 870, 670, "Pyramid", {"Pyramid"}},
  {1, 703, 733, "Pyramid Fairy", {"Pyramid Fairy - Left", "Pyramid Fairy - Right"}},
  {1, 163, 878, "Brewery", {"Brewery"}},
  {1, 310, 726, "C-Shaped House", {"C-Shaped House"}},
  {1, 76, 702, "Chest Game", {"Chest Game"}},
  {1, 474, 908, "Hammer Pegs", {"Hammer Pegs"}},
  {1, 532, 268, "Bumper Cave", {"Bumper Cave"}},
  {1, 223, 994, "Blacksmith", {"Blacksmith"}},
  {1, 457, 802, "Purple Chest", {"Purple Chest"}},
  {1, 896, 1168, "Hype Cave", {"Hype Cave - Top", "Hype Cave - Middle Right", "Hype Cave - Middle Left", "Hype Cave - Bottom", "Hype Cave - NPC"}},
  {1, 463, 1024, "Stumpy", {"Stumpy"}},
  {1, 85, 1043, "Digging Game", {"Digging Game"}},
  {1, 59, 1205, "Mire Shed", {"Mire Shed - Left", "Mire Shed - Right"}},
  // Dungeons (positions from the original world map markers, world/4096*1500)
  {0, 738, 690, "Hyrule Castle", {"@Escape"}},
  {0, 1424, 574, "Eastern Palace", {"@Eastern Palace"}},
  {0, 97, 1260, "Desert Palace", {"@Desert Palace"}},
  {0, 826, 47, "Tower of Hera", {"@Tower of Hera"}},
  {0, 750, 640, "Agahnim's Tower", {"@Hyrule Castle Tower"}},
  {1, 1428, 574, "Palace of Darkness", {"@Palace of Darkness"}},
  {1, 682, 1386, "Swamp Palace", {"@Swamp Palace"}},
  {1, 48, 65, "Skull Woods", {"@Skull Woods"}},
  {1, 170, 703, "Thieves' Town", {"@Thieves Town"}},
  {1, 1184, 1277, "Ice Palace", {"@Ice Palace"}},
  {1, 94, 1186, "Misery Mire", {"@Misery Mire"}},
  {1, 1405, 94, "Turtle Rock", {"@Turtle Rock"}},
  {1, 831, 18, "Ganon's Tower", {"@Ganons Tower"}},
};
enum { kNumSpots = sizeof(kSpots) / sizeof(kSpots[0]) };

// Dungeon rows for the dungeons tab.
static const struct { const char *region, *name; int palace; } kDungeons[] = {
  {"Escape", "Hyrule Castle", -1},
  {"Eastern Palace", "Eastern", 2},
  {"Desert Palace", "Desert", 3},
  {"Tower of Hera", "Hera", 10},
  {"Hyrule Castle Tower", "Agahnim", -1},
  {"Palace of Darkness", "Darkness", 6},
  {"Swamp Palace", "Swamp", 5},
  {"Skull Woods", "Skull Woods", 8},
  {"Thieves Town", "Thieves' Town", 11},
  {"Ice Palace", "Ice", 9},
  {"Misery Mire", "Misery Mire", 7},
  {"Turtle Rock", "Turtle Rock", 12},
  {"Ganons Tower", "Ganon's Tower", -1},
};
enum { kNumDungeons = sizeof(kDungeons) / sizeof(kDungeons[0]) };

enum {
  kTrkGreen = 0x30d030,
  kTrkYellow = 0xe8d020,
  kTrkRed = 0xe03030,
  kTrkGrey = 0x606060,
};

// Tabs, cycled with L/R. The game's own dungeon map is a fourth tab while
// Link is in a dungeon.
enum { kTab_Light, kTab_Dark, kTab_Dungeons, kTab_DungeonMap };
static const char *const kTabNames[4] = {"Light World", "Dark World", "Dungeons", "Dungeon Map"};

// Map spot of each dungeon by palace index (cur_palace_index_x2 >> 1).
static const char *const kPalaceSpot[14] = {
  "Hyrule Castle", "Hyrule Castle", "Eastern Palace", "Desert Palace", "Agahnim's Tower",
  "Swamp Palace", "Palace of Darkness", "Misery Mire", "Skull Woods", "Ice Palace",
  "Tower of Hera", "Thieves' Town", "Turtle Rock", "Ganon's Tower",
};

// Where Link last stood on the overworld, to place him on the map while he
// is inside a house, cave or dungeon.
static struct { bool valid; uint8 world; uint16 x, y; } g_link_ow;
static int g_reopen_tab = -1;  // reopen the tracker on this tab (after the dungeon map)
static bool g_cover_map_start;  // black out the game until the dungeon map fades in

static struct {
  bool open;
  int tab;     // kTab_*
  int cursor;  // index into kSpots
  uint32 frames;  // blink timer (the game's frame_counter is paused while the tracker is open)
  uint16 last_joypad;
  int repeat;
  // resolved location lists
  bool resolved;
  int16 spot_locs[kNumSpots][40];
  uint8 spot_count[kNumSpots];
} g_trk;

static int FindRegion(const char *name) {
  for (int r = 0; r < kVtNumRegions; r++)
    if (!strcmp(kVtRegions[r].name, name))
      return r;
  return -1;
}

static void ResolveSpots(void) {
  if (g_trk.resolved)
    return;
  for (int s = 0; s < kNumSpots; s++) {
    int n = 0;
    for (int i = 0; i < 8 && kSpots[s].locs[i]; i++) {
      const char *name = kSpots[s].locs[i];
      if (name[0] == '@') {
        int r = FindRegion(name + 1);
        for (int l = 0; l < kVtNumLocations && n < 40; l++)
          if (kVtLocations[l].region == r)
            g_trk.spot_locs[s][n++] = l;
      } else {
        int l = VtGen_FindLocation(name);
        if (l >= 0)
          g_trk.spot_locs[s][n++] = l;
      }
    }
    g_trk.spot_count[s] = n;
  }
  g_trk.resolved = true;
}

typedef struct Counts { int checked, avail, unavail; } Counts;

static Counts SpotCounts(int s) {
  Counts c = {0};
  for (int i = 0; i < g_trk.spot_count[s]; i++) {
    switch (Rando_TrackerState(g_trk.spot_locs[s][i])) {
    case kTrack_Checked: c.checked++; break;
    case kTrack_Available: c.avail++; break;
    case kTrack_Unavailable: c.unavail++; break;
    }
  }
  return c;
}

static uint32 CountsColor(Counts c) {
  if (!c.avail && !c.unavail) return kTrkGrey;
  if (!c.unavail) return kTrkGreen;
  if (c.avail) return kTrkYellow;
  return kTrkRed;
}

// ---------------------------------------------------------------------------
// World map image, rendered from the game's own map graphics.
enum { kMapSize = 192, kMapX = 32, kMapY = 15 };  // inside the menu frame
static uint32 g_map_img[2][kMapSize * kMapSize];
static bool g_map_ready[2];

static uint32 Bgr555(uint16 c) {
  uint32 r = (c & 31) << 3, g = (c >> 5 & 31) << 3, b = (c >> 10 & 31) << 3;
  return r << 16 | g << 8 | b;
}

static void RenderWorldMap(int world) {
  // 64x64 tiles of 8x8 pixels (512x512), as uploaded by WorldMap_LoadLightWorldMap.
  static uint8 tiles[64 * 64];
  const uint8 *lw = kLightOverworldTilemap;
  static const int kQuadX[4] = {0, 32, 0, 32}, kQuadY[4] = {0, 0, 32, 32};
  for (int q = 0; q < 4; q++)
    for (int y = 0; y < 32; y++)
      for (int x = 0; x < 32; x++)
        tiles[(kQuadY[q] + y) * 64 + kQuadX[q] + x] = lw[q * 1024 + y * 32 + x];
  if (world) {  // the dark world replaces the central 32x32 tiles
    for (int y = 0; y < 32; y++)
      for (int x = 0; x < 32; x++)
        tiles[(16 + y) * 64 + 16 + x] = kDarkOverworldTilemap[y * 32 + x];
  }
  const uint16 *pal = &kOverworldMapPaletteData[world ? 0x80 : 0];
  const uint8 *chr = kOverworldMapGfx;
  // The world itself is the central 256x256 pixels (the rest is clouds).
  // Box filter 256 -> 224.
  for (int oy = 0; oy < kMapSize; oy++) {
    for (int ox = 0; ox < kMapSize; ox++) {
      int x0 = 128 + ox * 256 / kMapSize, x1 = 128 + (ox + 1) * 256 / kMapSize;
      int y0 = 128 + oy * 256 / kMapSize, y1 = 128 + (oy + 1) * 256 / kMapSize;
      if (x1 == x0) x1++;
      if (y1 == y0) y1++;
      uint32 r = 0, g = 0, b = 0, n = 0;
      for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
          uint8 t = tiles[(y >> 3) * 64 + (x >> 3)];
          uint8 p = chr[t * 64 + (y & 7) * 8 + (x & 7)];
          uint32 c = p < 128 ? Bgr555(pal[p]) : 0;
          r += c >> 16, g += c >> 8 & 0xff, b += c & 0xff, n++;
        }
      }
      g_map_img[world][oy * kMapSize + ox] = (r / n) << 16 | (g / n) << 8 | (b / n);
    }
  }
  g_map_ready[world] = true;
}

static void BlitMap(Canvas *c, int world, int dx, int dy) {
  if (!g_map_ready[world])
    RenderWorldMap(world);
  for (int y = 0; y < kMapSize; y++)
    for (int x = 0; x < kMapSize; x++)
      Rd_FillRect(c, dx + x, dy + y, 1, 1, g_map_img[world][y * kMapSize + x]);
}

// ---------------------------------------------------------------------------
// Item icons from the game graphics.
static void DrawItemIcon(Canvas *c, int x, int y, uint8 item, bool dim) {
  extern const uint8 kReceiveItemGfx[];
  extern const uint8 kReceiveItem_Tab1[];
  extern const uint8 kWishPond2_OamFlags[];
  static uint8 cache_item = 0xff, tiles[0x80];
  if (item >= 0xb0)
    return;
  if (cache_item != item) {
    DecodeItemGfxTo(kReceiveItemGfx[item], tiles);
    cache_item = item;
  }
  uint8 pal = kWishPond2_OamFlags[item];
  if (pal & 0x80) pal = 5;
  bool big = kReceiveItem_Tab1[item] != 0;
  for (int t = 0; t < 4; t++) {
    if (!big && (t & 1))
      continue;
    const uint8 *tp = tiles + t * 32;
    int tx = x + (big ? (t & 1) * 8 : 4), ty = y + (t >> 1) * 8;
    for (int row = 0; row < 8; row++) {
      uint8 p0 = tp[row * 2], p1 = tp[row * 2 + 1], p2 = tp[16 + row * 2], p3 = tp[16 + row * 2 + 1];
      for (int col = 0; col < 8; col++) {
        int b = 7 - col;
        int idx = (p0 >> b & 1) | (p1 >> b & 1) << 1 | (p2 >> b & 1) << 2 | (p3 >> b & 1) << 3;
        if (!idx)
          continue;
        uint32 rgb = Bgr555(main_palette_buffer[128 + pal * 16 + idx]);
        if (dim)
          rgb = (rgb >> 2) & 0x3f3f3f;
        Rd_FillRect(c, tx + col, ty + row, 1, 1, rgb);
      }
    }
  }
}

// ---------------------------------------------------------------------------
bool RandoTracker_IsOpen(void) {
  return g_trk.open;
}

// The same check the game makes before opening its dungeon map (X button).
static bool CanOpenDungeonMap(void) {
  return main_module_index == 7 && submodule_index == 0 &&
         BYTE(cur_palace_index_x2) != 0xff && BYTE(dungeon_room_index) != 0;
}

static int NumTabs(void) {
  return CanOpenDungeonMap() ? 4 : 3;
}

static int FindSpot(const char *title) {
  for (int s = 0; s < kNumSpots; s++)
    if (!strcmp(kSpots[s].title, title))
      return s;
  return -1;
}

// Link's position in tracker coordinates (0..1500 per world).
static bool LinkOnMap(int *world, int *x, int *y) {
  if (!player_is_indoors && main_module_index == 9) {
    *world = savegame_is_darkworld != 0;
    *x = link_x_coord * 1500 / 4096, *y = link_y_coord * 1500 / 4096;
    return true;
  }
  if (g_link_ow.valid) {
    *world = g_link_ow.world;
    *x = g_link_ow.x * 1500 / 4096, *y = g_link_ow.y * 1500 / 4096;
    return true;
  }
  int p = BYTE(cur_palace_index_x2);
  int s = (player_is_indoors && p != 0xff && (p >> 1) < 14) ? FindSpot(kPalaceSpot[p >> 1]) : -1;
  if (s < 0)
    return false;
  *world = kSpots[s].world, *x = kSpots[s].x, *y = kSpots[s].y;
  return true;
}

// Puts the cursor on the spot of the current tab nearest to (x, y).
static void CursorNear(int x, int y) {
  int best = -1, bd = 1 << 30;
  for (int s = 0; s < kNumSpots; s++) {
    if (kSpots[s].world != g_trk.tab) continue;
    int d = abs(kSpots[s].x - x) + abs(kSpots[s].y - y);
    if (d < bd) bd = d, best = s;
  }
  if (best >= 0)
    g_trk.cursor = best;
}

static void OpenTab(int tab) {
  ResolveSpots();
  Rando_TrackerUpdate();
  g_trk.open = true;
  g_trk.last_joypad = 0xffff;
  g_trk.tab = tab;
  int world, x, y;
  if (tab <= kTab_Dark) {
    if (LinkOnMap(&world, &x, &y) && world == tab)
      CursorNear(x, y);
    else if (kSpots[g_trk.cursor].world != tab)
      CursorNear(kSpots[g_trk.cursor].x, kSpots[g_trk.cursor].y);
  }
}

static void StartGameDungeonMap(void) {
  overworld_map_state = 0;
  submodule_index = 3;
  saved_module_for_menu = main_module_index;
  main_module_index = 14;
}

// The map button: the game's dungeon map in a dungeon (as in the original
// game; L/R lead from there to the tracker), otherwise the map of the world
// Link is in (for houses and caves, the world he entered them from).
void RandoTracker_Open(void) {
  if (CanOpenDungeonMap()) {
    StartGameDungeonMap();
    return;
  }
  int world, x, y;
  OpenTab(LinkOnMap(&world, &x, &y) ? world : (savegame_is_darkworld != 0));
}

// Hands over from the tracker to the game's dungeon map.
static void OpenGameDungeonMap(void) {
  g_trk.open = false;
  // Skip the game's fade-out of the dungeon (DungMap_Backup): the tracker is
  // what's on screen. The map then fades in from black as usual.
  INIDISP_copy = 1;
  g_cover_map_start = true;
  StartGameDungeonMap();
}

void RandoTracker_ReopenAfterDungeonMap(bool forward) {
  g_reopen_tab = forward ? kTab_Light : kTab_Dungeons;
}

bool RandoTracker_ReopenPending(void) {
  return g_reopen_tab >= 0;
}

// True while the game screen would flash between the tracker and the
// dungeon map: before the map has started fading in, and on the frame the
// game is back before the tracker reopens.
bool RandoTracker_CoverScreen(void) {
  if (g_cover_map_start) {
    if (main_module_index == 14 && submodule_index == 3 && overworld_map_state < 2)
      return true;
    g_cover_map_start = false;
  }
  return g_reopen_tab >= 0 && main_module_index == 7;
}

void RandoTracker_DrawCover(uint8 *pixels, int pitch, int width, int height) {
  for (int y = 0; y < height; y++)
    memset(pixels + y * pitch, 0, width * 4);
}

bool RandoTracker_Tick(void) {
  if (main_module_index <= 5) {  // title, file select, loading a game
    g_link_ow.valid = false;
    g_reopen_tab = -1;
    return false;
  }
  if (!player_is_indoors && main_module_index == 9) {
    g_link_ow.valid = true;
    g_link_ow.world = savegame_is_darkworld != 0;
    g_link_ow.x = link_x_coord, g_link_ow.y = link_y_coord;
  }
  if (g_reopen_tab >= 0 && main_module_index == 7 && submodule_index == 0) {
    OpenTab(g_reopen_tab);
    g_reopen_tab = -1;
    return true;
  }
  return false;
}

static void MoveCursor(int dx, int dy) {
  const TrackerSpot *cur = &kSpots[g_trk.cursor];
  int best = -1, best_score = 1 << 30;
  for (int s = 0; s < kNumSpots; s++) {
    if (s == g_trk.cursor || kSpots[s].world != g_trk.tab)
      continue;
    int vx = kSpots[s].x - cur->x, vy = kSpots[s].y - cur->y;
    int along = vx * dx + vy * dy, across = vx * dy - vy * dx;
    if (along <= 0)
      continue;
    if (across < 0) across = -across;
    int score = along + across * 3;
    if (score < best_score)
      best_score = score, best = s;
  }
  if (best >= 0)
    g_trk.cursor = best;
}

void RandoTracker_Update(uint16 joypad) {
  enum { kB = 1, kSel = 4, kStart = 8, kUp = 16, kDown = 32, kLeft = 64, kRight = 128, kX = 0x200, kL = 0x400, kR = 0x800 };
  g_trk.frames++;
  uint16 pressed = joypad & ~g_trk.last_joypad;
  if (joypad & 0xf0 && joypad == g_trk.last_joypad) {
    if (++g_trk.repeat >= 16) {
      g_trk.repeat = 12;
      pressed |= joypad & 0xf0;
    }
  } else {
    g_trk.repeat = 0;
  }
  g_trk.last_joypad = joypad;
  if (pressed & (kX | kB | kStart | kSel)) {
    g_trk.open = false;
    return;
  }
  if (pressed & (kL | kR)) {
    int n = NumTabs();
    g_trk.tab = (g_trk.tab + ((pressed & kR) ? 1 : n - 1)) % n;
    if (g_trk.tab == kTab_DungeonMap) {
      OpenGameDungeonMap();
      return;
    }
    // keep the cursor at the same place when switching worlds
    if (g_trk.tab <= kTab_Dark && kSpots[g_trk.cursor].world != g_trk.tab)
      CursorNear(kSpots[g_trk.cursor].x, kSpots[g_trk.cursor].y);
  }
  if (g_trk.tab <= kTab_Dark) {
    if (pressed & kUp) MoveCursor(0, -1);
    if (pressed & kDown) MoveCursor(0, 1);
    if (pressed & kLeft) MoveCursor(-1, 0);
    if (pressed & kRight) MoveCursor(1, 0);
  }
}

static void DrawDot(Canvas *c, int x, int y, int size, uint32 color) {
  Rd_FillRect(c, x - size / 2 - 1, y - size / 2 - 1, size + 2, size + 2, 0x000000);
  Rd_FillRect(c, x - size / 2, y - size / 2, size, size, color);
}

// Tab strip on the top edge of the frame: "<L  Previous  Current  Next  R>",
// so it's clear what L and R lead to.
static void DrawTabStrip(Canvas *c) {
  int n = NumTabs();
  const char *prev = kTabNames[(g_trk.tab + n - 1) % n], *cur = kTabNames[g_trk.tab];
  const char *next = kTabNames[(g_trk.tab + 1) % n];
  static const char kL[] = GF_LEFT "L  ", kR[] = "  R" GF_RIGHT, kGap[] = "  ";  // widest: 243 px
  int w = Rd_GameTextWidth(kL) + Rd_GameTextWidth(prev) + Rd_GameTextWidth(kGap) +
          Rd_GameTextWidth(cur) + Rd_GameTextWidth(kGap) + Rd_GameTextWidth(next) +
          Rd_GameTextWidth(kR);
  int bx = (256 - w - 8) / 2;
  Rd_FillRect(c, bx, 0, w + 8, 15, 0x000000);
  int x = Rd_DrawGameText(c, bx + 4, -1, kL, kGF_White, kGF_Navy);
  x = Rd_DrawGameText(c, x, -1, prev, kGF_Grey, kGF_DimOutline);
  x = Rd_DrawGameText(c, x, -1, kGap, kGF_Grey, kGF_DimOutline);
  x = Rd_DrawGameText(c, x, -1, cur, kGF_Gold, kGF_Black);
  x = Rd_DrawGameText(c, x, -1, kGap, kGF_Grey, kGF_DimOutline);
  x = Rd_DrawGameText(c, x, -1, next, kGF_Grey, kGF_DimOutline);
  Rd_DrawGameText(c, x, -1, kR, kGF_White, kGF_Navy);
}

static void DrawMapTab(Canvas *c) {
  const int mx = kMapX, my = kMapY;
  BlitMap(c, g_trk.tab, mx, my);
  for (int s = 0; s < kNumSpots; s++) {
    if (kSpots[s].world != g_trk.tab)
      continue;
    bool dungeon = kSpots[s].locs[0][0] == '@';
    int x = mx + kSpots[s].x * kMapSize / 1500, y = my + kSpots[s].y * kMapSize / 1500;
    DrawDot(c, x, y, dungeon ? 6 : 4, CountsColor(SpotCounts(s)));
  }
  // Link: a flashing white square the size of a location dot.
  int world, lx, ly;
  if (LinkOnMap(&world, &lx, &ly) && world == g_trk.tab && (g_trk.frames & 16))
    DrawDot(c, mx + lx * kMapSize / 1500, my + ly * kMapSize / 1500, 4, 0xffffff);
  // Cursor
  const TrackerSpot *cur = &kSpots[g_trk.cursor];
  int cx = mx + cur->x * kMapSize / 1500, cy = my + cur->y * kMapSize / 1500;
  uint32 cc = (g_trk.frames & 8) ? 0xffffff : 0x000000;
  Rd_FillRect(c, cx - 6, cy - 6, 13, 1, cc);
  Rd_FillRect(c, cx - 6, cy + 6, 13, 1, cc);
  Rd_FillRect(c, cx - 6, cy - 6, 1, 13, cc);
  Rd_FillRect(c, cx + 6, cy - 6, 1, 13, cc);
  // Status bar under the map: the spot under the cursor.
  Counts n = SpotCounts(g_trk.cursor);
  char total[16], avail[24] = "", locked[24] = "";
  snprintf(total, sizeof(total), "  %d/%d", n.checked, n.checked + n.avail + n.unavail);
  if (n.avail) snprintf(avail, sizeof(avail), "  %d reachable", n.avail);
  if (n.unavail) snprintf(locked, sizeof(locked), "  %d locked", n.unavail);
  int w = Rd_GameTextWidth(cur->title) + Rd_GameTextWidth(total) +
          Rd_GameTextWidth(avail) + Rd_GameTextWidth(locked);
  if (w > 236) {  // shorten for the longest names
    if (n.avail) snprintf(avail, sizeof(avail), "  %d open", n.avail);
    w = Rd_GameTextWidth(cur->title) + Rd_GameTextWidth(total) +
        Rd_GameTextWidth(avail) + Rd_GameTextWidth(locked);
  }
  int x = (256 - w) / 2, by = my + kMapSize - 1;  // ink ends above the frame line
  x = Rd_DrawGameText(c, x, by, cur->title, kGF_White, kGF_Navy);
  x = Rd_DrawGameText(c, x, by, total, kGF_Grey, kGF_DimOutline);
  if (n.avail) x = Rd_DrawGameText(c, x, by, avail, kGF_Green, kGF_Black);
  if (n.unavail) Rd_DrawGameText(c, x, by, locked, kGF_Red, kGF_Black);
}

// Rows fit inside the menu frame, below the tab strip.
static void DrawDungeonsTab(Canvas *c) {
  for (int d = 0; d < kNumDungeons; d++) {
    int y = 17 + d * 15;
    int region = FindRegion(kDungeons[d].region);
    Counts chests = {0}, boss = {0};
    int keys_total = 0, keys_found = 0, prize_loc = -1, bigkey_loc = -1;
    for (int l = 0; l < kVtNumLocations; l++) {
      if (kVtLocations[l].region != region)
        continue;
      int st = Rando_TrackerState(l), it = Rando_TrackerItem(l);
      if (kVtLocations[l].type == LT_Prize_Crystal || kVtLocations[l].type == LT_Prize_Pendant) {
        prize_loc = l;
        continue;
      }
      if (st == kTrack_Hidden)
        continue;
      bool is_boss = kVtLocations[l].type == LT_Drop;
      Counts *cnt = is_boss ? &boss : &chests;
      if (st == kTrack_Checked) cnt->checked++;
      else if (st == kTrack_Available) cnt->avail++;
      else cnt->unavail++;
      if (it >= 0 && (kVtItems[it].flags & IC_KEY)) {
        keys_total++;
        keys_found += st == kTrack_Checked;
      }
      if (it >= 0 && (kVtItems[it].flags & IC_BIGKEY))
        bigkey_loc = l;
    }
    if (d & 1)
      Rd_FillRect(c, 8, y - 1, 240, 15, 0x101830);
    // prize
    if (prize_loc >= 0) {
      int it = Rando_TrackerItem(prize_loc);
      uint8 gfx_item = it == I_PendantOfCourage ? 0x37 : it == I_PendantOfWisdom ? 0x38 :
                       it == I_PendantOfPower ? 0x39 : 0x20;
      DrawItemIcon(c, 8, y - 1, gfx_item, Rando_TrackerState(prize_loc) == kTrack_Checked);
    }
    bool done = !chests.avail && !chests.unavail && !boss.avail && !boss.unavail;
    Rd_DrawGameText(c, 26, y - 1, kDungeons[d].name, done ? kTrkGrey : kGF_White, kGF_Navy);
    // boss
    if (boss.checked + boss.avail + boss.unavail) {
      Rd_DrawGameText(c, 104, y - 1, "Boss", CountsColor(boss), kGF_Navy);
    } else if (d == 4 || d == 12) {
      bool beaten = d == 4 ? sram_progress_indicator >= 3 : (save_ow_event_info[0x5b] & 0x20) != 0;
      Rd_DrawGameText(c, 104, y - 1, "Aga", beaten ? kTrkGrey : kGF_White, kGF_Navy);
    }
    // chests left
    char buf[16];
    int total = chests.checked + chests.avail + chests.unavail;
    snprintf(buf, sizeof(buf), "%d/%d", total - chests.checked, total);
    Rd_DrawGameText(c, 134, y - 1, buf, CountsColor(chests), kGF_Navy);
    // small keys
    if (keys_total) {
      DrawItemIcon(c, 164, y - 1, 0x24, keys_found == keys_total);
      snprintf(buf, sizeof(buf), "%d/%d", keys_found, keys_total);
      Rd_DrawGameText(c, 180, y - 1, buf, keys_found == keys_total ? kTrkGrey : kGF_White, kGF_Navy);
    }
    // big key
    if (bigkey_loc >= 0)
      DrawItemIcon(c, 208, y - 1, 0x32, Rando_TrackerState(bigkey_loc) != kTrack_Checked);
    // medallion for Misery Mire / Turtle Rock
    if (d == 10 || d == 11) {
      int ml = VtGen_FindLocation(d == 10 ? "Misery Mire Medallion" : "Turtle Rock Medallion");
      int it = ml >= 0 ? Rando_TrackerItem(ml) : -1;
      if (it >= 0)
        DrawItemIcon(c, 228, y - 1, (uint8)kVtItems[it].byte, false);
    }
  }
}

void RandoTracker_Draw(uint8 *pixels, int pitch, int width, int height) {
  if (!g_trk.open)
    return;
  Canvas c;
  Rd_InitCanvas(&c, pixels, pitch, width, height);
  Rd_FillRect(&c, 0, 0, 256, 224, 0x000000);
  Rd_DrawMenuFrame(&c, 0, 0, 256, 224);  // first: its black inner half would clip the content
  if (g_trk.tab <= kTab_Dark)
    DrawMapTab(&c);
  else
    DrawDungeonsTab(&c);
  DrawTabStrip(&c);
}
