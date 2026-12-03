// Randomizer: per-save Link sprites from .zspr files. See rando_sprite.h.
//
// ZSPR layout (as written by alttpr.com / SpriteSomething):
//   0 "ZSPR", 4 version, 5 checksum (4), 9 pixel offset (4), 13 pixel length (2),
//   15 palette offset (4), 19 palette length (2), 21 type (2), 23 reserved (6),
//   29 display name (UTF-16LE, NUL terminated), author name (UTF-16LE, NUL
//   terminated), author short name (ASCII, NUL terminated).
// The pixels are the 0x7000 byte Link sheet; the palette holds the four mail
// palettes (4 x 15 colors) followed by the two glove colors.
#include "rando_sprite.h"
#include "rando.h"
#include "assets.h"
#include "load_gfx.h"
#include "variables.h"
#include "zelda_rtl.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <sys/stat.h>
#ifdef __ANDROID__
#include <SDL.h>
#endif

// "sprites" in the data directory. On Android the working directory is "/",
// so the path starts at the app's external files directory (as the saves do).
static const char *SpriteDir(void) {
  static char dir[512];
  if (!dir[0]) {
#ifdef __ANDROID__
    const char *base = SDL_AndroidGetExternalStoragePath();
    snprintf(dir, sizeof(dir), "%s/sprites", base ? base : ".");
#else
    snprintf(dir, sizeof(dir), "sprites");
#endif
  }
  return dir;
}
enum { kMaxSprites = 1024, kNameLen = 40 };

typedef struct SpriteEntry {
  char file[128];
  char name[kNameLen];
  char author[kNameLen];
  uint32 hash;
} SpriteEntry;

static SpriteEntry *g_entries;
static int g_count;

static bool g_have_default;
static uint8 g_default_gfx[0x7000];
static uint16 g_default_pal[75];  // 5 x 15: green, blue, red mail, bunny, (unused)
static uint16 g_default_gloves[2];
static uint32 g_applied;  // hash currently in kLinkGraphics (0 = default)

// One loaded file, shared by the preview and the in-game sprite.
static struct {
  uint32 hash;
  bool ok;
  uint8 gfx[0x7000];
  uint16 pal[75];
  int pal_len;  // colors from the file
  uint16 gloves[2];
  bool has_gloves;
} g_cache;

static uint32 HashName(const char *s) {  // FNV-1a; never 0
  uint32 h = 2166136261u;
  for (; *s; s++)
    h = (h ^ (uint8)*s) * 16777619u;
  return h ? h : 1;
}

static uint32 Rd32(const uint8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32)p[3] << 24; }

// Reads the file, or only its first |max| bytes; *len is the whole file's size.
static uint8 *ReadFile(const char *path, size_t *len, size_t *got, size_t max) {
  FILE *f = fopen(path, "rb");
  if (!f)
    return NULL;
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  size_t want = (n > 0 && (size_t)n < max) ? (size_t)n : max;
  uint8 *d = (n > 0 && n < (1 << 20)) ? malloc(want) : NULL;
  if (d && fread(d, 1, want, f) != want)
    free(d), d = NULL;
  fclose(f);
  *len = d ? (size_t)n : 0;
  *got = d ? want : 0;
  return d;
}

// UTF-16LE string at p (bounded by end) to printable ASCII. Returns the
// position after the terminator.
static size_t Utf16ToAscii(const uint8 *d, size_t pos, size_t len, char *out, int out_size) {
  int n = 0;
  while (pos + 1 < len) {
    uint16 ch = d[pos] | d[pos + 1] << 8;
    pos += 2;
    if (ch == 0)
      break;
    if (n < out_size - 1)
      out[n++] = (ch >= 32 && ch < 127) ? (char)ch : '?';
  }
  out[n] = 0;
  return pos;
}

static bool CheckHeader(const uint8 *d, size_t len) {
  if (len < 29 || memcmp(d, "ZSPR", 4) != 0)
    return false;
  uint32 po = Rd32(d + 9), pl = d[13] | d[14] << 8;
  uint32 qo = Rd32(d + 15), ql = d[19] | d[20] << 8;
  return pl == 0x7000 && (uint64)po + pl <= len && (uint64)qo + ql <= len;
}

static int CompareEntries(const void *a, const void *b) {
  return strcasecmp(((const SpriteEntry *)a)->name, ((const SpriteEntry *)b)->name);
}

int RandoSprite_Scan(void) {
  if (!g_entries)
    g_entries = malloc(sizeof(SpriteEntry) * kMaxSprites);
  g_count = 0;
  DIR *dir = opendir(SpriteDir());
  if (!dir || !g_entries) {
    if (dir) closedir(dir);
    return 0;
  }
  struct dirent *de;
  while ((de = readdir(dir)) != NULL && g_count < kMaxSprites) {
    size_t n = strlen(de->d_name);
    if (n < 6 || n >= sizeof(g_entries[0].file) || strcasecmp(de->d_name + n - 5, ".zspr") != 0)
      continue;
    char path[768];
    snprintf(path, sizeof(path), "%s/%s", SpriteDir(), de->d_name);
    size_t len, got;
    uint8 *d = ReadFile(path, &len, &got, 512);  // the header and names
    if (!d)
      continue;
    if (CheckHeader(d, len)) {
      SpriteEntry *e = &g_entries[g_count++];
      snprintf(e->file, sizeof(e->file), "%s", de->d_name);
      size_t pos = Utf16ToAscii(d, 29, got, e->name, kNameLen);
      Utf16ToAscii(d, pos, got, e->author, kNameLen);
      if (!e->name[0]) {  // fall back to the file name without ".zspr"
        snprintf(e->name, kNameLen, "%.*s", (int)(n - 5), de->d_name);
      }
      e->hash = HashName(e->file);
    }
    free(d);
  }
  closedir(dir);
  qsort(g_entries, g_count, sizeof(SpriteEntry), CompareEntries);
  return g_count;
}

const char *RandoSprite_Name(int i) {
  return (i <= 0 || i > g_count) ? "Link" : g_entries[i - 1].name;
}

const char *RandoSprite_Author(int i) {
  return (i <= 0 || i > g_count) ? "Nintendo" : g_entries[i - 1].author;
}

uint32 RandoSprite_Hash(int i) {
  return (i <= 0 || i > g_count) ? 0 : g_entries[i - 1].hash;
}

// Loads the file with this hash into g_cache (from the current scan).
static bool LoadCache(uint32 hash) {
  if (g_cache.hash == hash)
    return g_cache.ok;
  g_cache.hash = hash;
  g_cache.ok = false;
  if (!g_entries || !g_count)
    RandoSprite_Scan();
  const SpriteEntry *e = NULL;
  for (int i = 0; i < g_count; i++)
    if (g_entries[i].hash == hash)
      e = &g_entries[i];
  if (!e)
    return false;
  char path[768];
  snprintf(path, sizeof(path), "%s/%s", SpriteDir(), e->file);
  size_t len, got;
  uint8 *d = ReadFile(path, &len, &got, 1 << 20);
  if (d && got == len && CheckHeader(d, len)) {
    uint32 po = Rd32(d + 9), qo = Rd32(d + 15), ql = d[19] | d[20] << 8;
    memcpy(g_cache.gfx, d + po, 0x7000);
    // Mail colors the file doesn't have stay the default ones.
    memcpy(g_cache.pal, g_default_pal, sizeof(g_cache.pal));
    g_cache.pal_len = ql >= 120 ? 60 : ql / 2;
    memcpy(g_cache.pal, d + qo, g_cache.pal_len * 2);
    g_cache.has_gloves = ql >= 124;
    if (g_cache.has_gloves)
      memcpy(g_cache.gloves, d + qo + 120, 4);
    g_cache.ok = true;
  }
  free(d);
  if (!g_cache.ok)
    fprintf(stderr, "RandoSprite: can't load %s\n", path);
  return g_cache.ok;
}

bool RandoSprite_Preview(int i, const uint8 **gfx, const uint16 **pal) {
  if (i <= 0 || i > g_count) {
    if (!g_have_default)
      return false;
    *gfx = g_default_gfx, *pal = g_default_pal;
    return true;
  }
  if (!g_have_default || !LoadCache(g_entries[i - 1].hash))
    return false;
  *gfx = g_cache.gfx, *pal = g_cache.pal;
  return true;
}

void RandoSprite_Init(void) {
  mkdir(SpriteDir(), 0775);  // so the folder is there to copy files into
  if (kLinkGraphics_SIZE != 0x7000 || kPalette_ArmorAndGloves_SIZE != 150)
    return;
  memcpy(g_default_gfx, kLinkGraphics, 0x7000);
  memcpy(g_default_pal, kPalette_ArmorAndGloves, 150);
  memcpy(g_default_gloves, kGlovesColor, 4);
  g_have_default = true;
}

static void Apply(uint32 hash) {
  memcpy(kLinkGraphics, g_default_gfx, 0x7000);
  memcpy(kPalette_ArmorAndGloves, g_default_pal, 150);
  memcpy(kGlovesColor, g_default_gloves, 4);
  if (hash && LoadCache(hash)) {
    memcpy(kLinkGraphics, g_cache.gfx, 0x7000);
    memcpy(kPalette_ArmorAndGloves, g_cache.pal, g_cache.pal_len * 2);
    if (g_cache.has_gloves)
      memcpy(kGlovesColor, g_cache.gloves, 4);
  }
}

// ---------------------------------------------------------------------------
// File select

typedef struct SlotSprite {
  bool loaded;
  uint32 hash;
  uint8 gfx[0x7000];
  uint16 pal[75];
  uint16 gloves[2];
} SlotSprite;
static SlotSprite g_slot[3];
static uint8 g_fs_drawn;  // slots whose Link the file select drew this frame

static const SlotSprite *Slot(int k) {
  const uint8 *save = g_zenv.sram + k * 0x500;
  uint32 hash = Rando_SaveHasRando(save) ? Rd32(save + kRandoSave_Sprite) : 0;
  SlotSprite *s = &g_slot[k];
  if (!s->loaded || s->hash != hash) {
    s->loaded = true;
    s->hash = hash;
    memcpy(s->gfx, g_default_gfx, 0x7000);
    memcpy(s->pal, g_default_pal, 150);
    memcpy(s->gloves, g_default_gloves, 4);
    if (hash && LoadCache(hash)) {
      memcpy(s->gfx, g_cache.gfx, 0x7000);
      memcpy(s->pal, g_cache.pal, 150);
      if (g_cache.has_gloves)
        memcpy(s->gloves, g_cache.gloves, 4);
    }
  }
  return s;
}

const uint16 *RandoSprite_SlotPalette(int slot, const uint16 **gloves) {
  if (!g_have_default || slot < 0 || slot > 2) {
    *gloves = kGlovesColor;
    return kPalette_ArmorAndGloves;
  }
  const SlotSprite *s = Slot(slot);
  *gloves = s->gloves;
  return s->pal;
}

// Head and body characters of each file's Link. File 1 keeps the game's 0/2;
// the others use characters of Link's dynamic graphics area that the file
// select screen doesn't show (the game refreshes them each frame, so they
// are written again after its uploads).
static const uint8 kFsChars[3][2] = {{0x00, 0x02}, {0x05, 0x07}, {0x09, 0x0c}};

uint8 RandoSprite_FileSelectChar(int slot, bool body) {
  if (!g_have_default)
    return body ? 2 : 0;
  g_fs_drawn |= 1 << slot;
  return kFsChars[slot][body];
}

static void CopyCell(const uint8 *gfx, int off, int ch) {
  // A 16x16 cell: two tiles, and the two below them (sheet rows are 0x200
  // bytes, VRAM character rows 16 characters).
  uint8 *vram = (uint8 *)&g_zenv.vram[0x4000];
  memcpy(vram + ch * 32, gfx + off, 64);
  memcpy(vram + (ch + 16) * 32, gfx + off + 0x200, 64);
}

void RandoSprite_FileSelectTiles(void) {
  uint8 drawn = g_fs_drawn;
  g_fs_drawn = 0;
  for (int k = 0; k < 3; k++) {
    if (!(drawn & (1 << k)))
      continue;
    const SlotSprite *s = Slot(k);
    // The file select pose (link_dma_graphics_index 0x116): kLinkDmaSources1/2
    // give 0x80c0 and 0xbd00.
    CopyCell(s->gfx, 0x00c0, kFsChars[k][0]);
    CopyCell(s->gfx, 0x3d00, kFsChars[k][1]);
  }
}

void RandoSprite_Update(void) {
  if (!g_have_default)
    return;
  const uint8 *save = &g_ram[0xF000];
  uint32 want = Rando_SaveHasRando(save) ? Rd32(save + kRandoSave_Sprite) : 0;
  if (want == g_applied)
    return;
  g_applied = want;
  Apply(want);
  // Link's tiles are copied from kLinkGraphics every frame; the mail colors
  // were loaded into CGRAM when the file started, so load them again.
  if (main_module_index >= 5)
    Palette_Load_LinkArmorAndGloves();
}
