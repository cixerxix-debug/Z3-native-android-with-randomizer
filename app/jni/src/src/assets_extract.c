// Builds zelda3_assets.dat from the user's own US ROM, on the device.
//
// This is a C port of the upstream zelda3 asset tools (assets/restool.py
// --extract-from-rom, i.e. extract_resources.py + compile_resources.py),
// producing a byte-identical file. No game data is contained in this source
// or in assets_recipe.h: everything is read from the ROM at runtime.
#include "assets_extract.h"
#include "types.h"
#include "assets.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "assets_recipe.h"

typedef struct Buf {
  uint8 *p;
  size_t n, cap;
} Buf;

static void BufReserve(Buf *b, size_t n) {
  if (b->n + n <= b->cap)
    return;
  size_t cap = b->cap ? b->cap * 2 : 256;
  while (cap < b->n + n) cap *= 2;
  b->p = realloc(b->p, cap);
  b->cap = cap;
}
static void BufAdd(Buf *b, const void *data, size_t n) {
  BufReserve(b, n);
  memcpy(b->p + b->n, data, n);
  b->n += n;
}
static void BufByte(Buf *b, uint8 v) { BufAdd(b, &v, 1); }
static void BufWord(Buf *b, uint16 v) { BufByte(b, v & 0xff); BufByte(b, v >> 8); }
static void BufFree(Buf *b) { free(b->p); b->p = NULL; b->n = b->cap = 0; }

// ---------------------------------------------------------------------------
// ROM access (LoROM addresses, as in assets/util.py)
static const uint8 *g_rom;

static uint8 RB(uint32 ea) {
  return g_rom[((ea >> 16) & 0x7f) * 0x8000 + (ea & 0x7fff)];
}
static uint16 RW(uint32 ea) { return RB(ea) | RB(ea + 1) << 8; }
static uint32 R24(uint32 ea) { return RB(ea) | RB(ea + 1) << 8 | RB(ea + 2) << 16; }
static int8 RI8(uint32 ea) { return (int8)RB(ea); }
static int16 RI16(uint32 ea) { return (int16)RW(ea); }

static void RomBytes(Buf *b, uint32 addr, size_t n) {  // util.get_bytes
  for (size_t i = 0; i < n; i++) {
    BufByte(b, RB(addr));
    addr++;
    if ((addr & 0x8000) == 0)
      addr += 0x8000;
  }
}

// util.decomp: returns the compressed length, optionally the output.
static uint32 Decomp(uint32 ea, bool offset_is_be, Buf *out) {
  uint32 start = ea;
#define NEXT() (tmp = RB(ea), ea++, ((ea & 0xffff) == 0 ? ea += 0x8000 : 0), tmp)
  uint8 tmp;
  for (;;) {
    uint8 b = NEXT();
    if (b == 0xff)
      return (ea - start) & 0x7fff;
    int cmd, lx;
    if ((b & 0xe0) != 0xe0) {
      lx = b & 0x1f;
      cmd = b & 0xe0;
    } else {
      cmd = (b << 3) & 0xe0;
      lx = (b & 3) << 8;
      lx |= NEXT();
    }
    lx++;
    if (cmd == 0) {
      while (lx--) { uint8 v = NEXT(); if (out) BufByte(out, v); }
    } else if (cmd & 0x80) {
      uint32 offs = NEXT() << 8;
      offs |= NEXT();
      if (!offset_is_be)
        offs = ((offs >> 8) | (offs << 8)) & 0xffff;
      if (out)
        while (lx--) BufByte(out, out->p[offs++]);
    } else if ((cmd & 0x40) == 0) {
      uint8 v = NEXT();
      if (out) while (lx--) BufByte(out, v);
    } else if ((cmd & 0x20) == 0) {
      uint8 b1 = NEXT(), b2 = NEXT();
      if (out) {
        while (lx) {
          BufByte(out, b1);
          if (lx == 1) break;
          BufByte(out, b2);
          lx -= 2;
        }
      }
    } else {
      uint8 v = NEXT();
      if (out) while (lx--) BufByte(out, v++);
    }
  }
#undef NEXT
}

// compile_resources.pack_arrays
static void PackArrays(Buf *dst, Buf *arr, int n) {
  if (n == 0)
    return;
  size_t offs = 0;
  for (int i = 0; i < n - 1; i++)
    offs += arr[i].n;
  bool small = offs < 65536 && n <= 8192;
  offs = 0;
  for (int i = 0; i < n - 1; i++) {
    offs += arr[i].n;
    if (small) {
      BufWord(dst, (uint16)offs);
    } else {
      uint32 v = (uint32)offs;
      BufAdd(dst, &v, 4);
    }
  }
  for (int i = 0; i < n; i++)
    BufAdd(dst, arr[i].p, arr[i].n);
  BufWord(dst, (uint16)((small ? 0 : 8192) + n - 1));
}

static void PackAndFree(Buf *dst, Buf *arr, int n) {
  PackArrays(dst, arr, n);
  for (int i = 0; i < n; i++)
    BufFree(&arr[i]);
}

// ---------------------------------------------------------------------------
// Assets are stored by name.
static Buf g_out[kRecipeNumAssets];

static Buf *Asset(const char *name) {
  for (int i = 0; i < kRecipeNumAssets; i++)
    if (!strcmp(kRecipeAssetNames[i], name))
      return &g_out[i];
  fprintf(stderr, "assets_extract: unknown asset %s\n", name);
  abort();
}

static void SetU8(const char *name, const uint8 *v, int n) { BufAdd(Asset(name), v, n); }
static void SetU16(const char *name, const uint16 *v, int n) {
  for (int i = 0; i < n; i++) BufWord(Asset(name), v[i]);
}

// ---------------------------------------------------------------------------
// Sound banks: extract_music.load_sound_bank + the ranges the music compiler emits.
static void SoundBank(const char *name, uint32 ea, const RecipeSpcBlock *blocks) {
  uint8 *mem = calloc(65536, 1);
  for (int j = 0; j <= 256; j++) {
    uint16 numbytes = RW(ea), target = RW(ea + 2);
    if (numbytes == 0)
      break;
    ea += 4;
    for (int i = 0; i < numbytes; i++) {
      mem[(uint16)(target + i)] = RB(ea);
      ea++;
      if ((ea & 0xffff) < 0x8000)
        ea += 0x8000;
    }
  }
  Buf *b = Asset(name);
  for (; blocks->len; blocks++) {
    BufWord(b, blocks->len);
    BufWord(b, blocks->addr);
    BufAdd(b, mem + blocks->addr, blocks->len);
  }
  BufWord(b, 0);
  free(mem);
}

// ---------------------------------------------------------------------------
// Dungeon rooms
static int DungeonLayer(Buf *data, uint32 *pp, bool layer3, int *door_offset) {
  uint32 p = *pp;
  bool has_doors = false;
  Buf objs = {0}, doors = {0};
  for (;;) {
    uint8 p0 = RB(p), p1 = RB(p + 1), p2 = RB(p + 2);
    uint16 a = p0 | p1 << 8;
    if (a == 0xffff) { p += 2; break; }
    if (a == 0xfff0) {
      p += 2;
      has_doors = true;
      for (;;) {
        uint8 d0 = RB(p), d1 = RB(p + 1);
        if ((d0 | d1 << 8) == 0xffff) { p += 2; break; }
        BufByte(&doors, (d0 & 3) | (d0 >> 4) << 4);
        BufByte(&doors, d1);
        p += 2;
      }
      break;
    }
    if ((a & 0xfc) != 0xfc) {
      int x = (p0 >> 2) & 0x3f, y = (p1 >> 2) & 0x3f, w = p0 & 3, h = p1 & 3;
      if (p2 < 0xf8) {
        uint8 o[3] = {x * 4 + w, y * 4 + h, p2};
        BufAdd(&objs, o, 3);
      } else {
        int index = (p2 & 7) << 4 | h << 2 | w;
        uint8 o[3] = {x * 4 + (index & 3), y * 4 + (index >> 2 & 3), (index >> 4) + 0xf8};
        BufAdd(&objs, o, 3);
      }
    } else {
      int x = (p0 << 4 | p1 >> 4) & 0x3f, y = (p1 << 2 | p2 >> 6) & 0x3f, index = p2 & 0x3f;
      uint8 o[3] = {0xfc + (x >> 4 & 3), (x << 4 & 0xf0) | (y >> 2 & 0xf), index | (y << 6 & 0xc0)};
      BufAdd(&objs, o, 3);
    }
    p += 3;
  }
  *pp = p;
  // print_layer: doors are written when the yaml had a non-empty door list,
  // and always for layer 3.
  BufAdd(data, objs.p, objs.n);
  bool write_doors = layer3 || (has_doors && doors.n != 0);
  if (write_doors) {
    BufByte(data, 0xf0);
    BufByte(data, 0xff);
    if (door_offset) *door_offset = (int)data->n;
    BufAdd(data, doors.p, doors.n);
  }
  BufByte(data, 0xff);
  BufByte(data, 0xff);
  BufFree(&objs);
  BufFree(&doors);
  return 0;
}

static int AppendScanBytes(Buf *big, const uint8 *little, int ln) {
  for (int n = ln; n >= 0; n--) {
    if (n == 0 || (n <= (int)big->n && !memcmp(big->p + big->n - n, little, n))) {
      int offset = (int)big->n - n;
      BufAdd(big, little + n, ln - n);
      return offset;
    }
  }
  return 0;
}

static void DungeonRooms(void) {
  Buf data = {0}, headers = {0}, chests = {0};
  uint16 offsets[320], door_offsets[320], header_offsets[320];
  uint16 pits[320];
  int num_pits = 0;
  uint16 pit_rooms[57];
  for (int i = 0; i < 57; i++)
    pit_rooms[i] = RW(0x80990C + i * 2);

  for (int i = 0; i < 320; i++) {
    uint32 room_addr = R24(0x1f8000 + i * 3);
    uint32 hp = 0x40000 | RW(0x4f502 + i * 2);
    if (hp == 0x4FFEF)
      hp = 0x82EDC5;
    for (int j = 0; j < 57; j++)
      if (pit_rooms[j] == i) { pits[num_pits++] = i; break; }
    offsets[i] = (uint16)data.n;
    BufByte(&data, RB(room_addr));
    BufByte(&data, RB(room_addr + 1));
    uint32 p = room_addr + 2;
    int door_off = 0;
    DungeonLayer(&data, &p, false, NULL);
    DungeonLayer(&data, &p, false, NULL);
    DungeonLayer(&data, &p, true, &door_off);
    door_offsets[i] = door_off;

    uint8 flags = RB(hp), p7 = RB(hp + 7), p8 = RB(hp + 8);
#define REMAP(tab, v) ((v) < countof(tab) ? tab[v] : (v))
    uint8 coll = flags >> 2 & 7, eff = RB(hp + 4), tag0 = RB(hp + 5), tag1 = RB(hp + 6);
    uint8 h[14] = {
      REMAP(kRecipeBg2Remap, flags >> 5) << 5 | REMAP(kRecipeCollisionRemap, coll) << 2 | (flags & 1),
      RB(hp + 1), RB(hp + 2), RB(hp + 3),
      REMAP(kRecipeEffectRemap, eff), REMAP(kRecipeTagRemap, tag0), REMAP(kRecipeTagRemap, tag1),
      p7, p8 & 3, RB(hp + 9), RB(hp + 10), RB(hp + 11), RB(hp + 12), RB(hp + 13),
    };
    header_offsets[i] = AppendScanBytes(&headers, h, 14);
    for (int k = 0; k < 504 / 3; k++) {
      uint16 room = RW(0x81e96e + k * 3);
      if ((room & 0x7fff) == i) {
        uint8 c[3] = {i & 0xff, (i >> 8) | (room & 0x8000 ? 0x80 : 0), RB(0x81e96e + k * 3 + 2)};
        BufAdd(&chests, c, 3);
      }
    }
  }
  SetU8("kDungeonRoom", data.p, (int)data.n);
  SetU16("kDungeonRoomOffs", offsets, 320);
  SetU16("kDungeonRoomDoorOffs", door_offsets, 320);
  SetU8("kDungeonRoomHeaders", headers.p, (int)headers.n);
  SetU16("kDungeonRoomHeadersOffs", header_offsets, 320);
  SetU8("kDungeonRoomChests", chests.p, (int)chests.n);
  SetU16("kDungeonPitsHurtPlayer", pits, num_pits);
  BufFree(&data); BufFree(&headers); BufFree(&chests);

  uint8 sp_entrance[7];
  for (int i = 0; i < 7; i++)
    sp_entrance[i] = (uint8)RW(0x82DC40 + i * 2);
  SetU8("kStartingPoint_entrance", sp_entrance, 7);

  static const struct { uint32 table; int n; const char *name, *offs_name; } kExtraRooms[2] = {
    {0x84EF2F, 8, "kDungeonRoomDefault", "kDungeonRoomDefaultOffs"},
    {0x84ECC0, 19, "kDungeonRoomOverlay", "kDungeonRoomOverlayOffs"},
  };
  for (int k = 0; k < 2; k++) {
    Buf d = {0};
    uint16 offs[19];
    for (int i = 0; i < kExtraRooms[k].n; i++) {
      offs[i] = (uint16)d.n;
      uint32 p = R24(kExtraRooms[k].table + i * 3);
      DungeonLayer(&d, &p, false, NULL);
    }
    SetU8(kExtraRooms[k].name, d.p, (int)d.n);
    SetU16(kExtraRooms[k].offs_name, offs, kExtraRooms[k].n);
    BufFree(&d);
  }

  // print_dungeon_secrets
  Buf r = {0};
  bool set[320] = {0};
  BufReserve(&r, 640);
  r.n = 640;
  memset(r.p, 0, 640);
  for (int i = 0; i < 320; i++) {
    uint32 ea = 0x810000 | RW(0x81db69 + i * 2);
    if (RW(ea) == 0xffff)
      continue;
    r.p[i * 2] = r.n & 0xff;
    r.p[i * 2 + 1] = (uint8)(r.n >> 8);
    set[i] = true;
    for (; RW(ea) != 0xffff; ea += 3) {
      uint16 pos = RW(ea);
      BufWord(&r, pos);
      BufByte(&r, RB(ea + 2));
    }
    BufWord(&r, 0xffff);
  }
  for (int i = 0; i < 320; i++) {
    if (!set[i]) {
      size_t l = r.n - 2;
      r.p[i * 2] = l & 0xff;
      r.p[i * 2 + 1] = (uint8)(l >> 8);
    }
  }
  SetU8("kDungeonSecrets", r.p, (int)r.n);
  BufFree(&r);
}

static void DungeonSprites(void) {
  uint16 offsets[320] = {0};
  Buf data = {0};
  BufByte(&data, 0);
  BufByte(&data, 0xff);
  for (int i = 0; i < 320; i++) {
    uint32 ea = 0x890000 + RW(0x89D62E + i * 2);
    uint8 sortmode = RB(ea);
    Buf s = {0};
    ea++;
    while (RB(ea) != 0xff) {
      uint8 y = RB(ea), x = RB(ea + 1), type = RB(ea + 2);
      ea += 3;
      if (type == 0xe4 && (y == 0xfe || y == 0xfd) && s.n) {
        uint8 d[3] = {y, 0, 0xe4};
        BufAdd(&s, d, 3);
        continue;
      }
      if (type != 0xe4 && x >= 0xe0) {  // overlord
        uint8 d[3] = {(y & 0x80) | (y & 0x1f), (x & 0x1f) | 7 << 5, type};
        BufAdd(&s, d, 3);
        continue;
      }
      uint8 d[3] = {y, x, type};
      BufAdd(&s, d, 3);
    }
    if (s.n == 0 && sortmode == 0) {
      BufFree(&s);
      continue;
    }
    offsets[i] = (uint16)data.n;
    BufByte(&data, sortmode);
    BufAdd(&data, s.p, s.n);
    BufByte(&data, 0xff);
    BufFree(&s);
  }
  SetU8("kDungeonSprites", data.p, (int)data.n);
  SetU16("kDungeonSpriteOffs", offsets, 320);
  BufFree(&data);
}

// ---------------------------------------------------------------------------
static void Images(void) {
  static const uint32 kCompSpritePtrs[108] = {
    0x10f000,0x10f600,0x10fc00,0x118200,0x118800,0x118e00,0x119400,0x119a00,
    0x11a000,0x11a600,0x11ac00,0x11b200,0x14fffc,0x1585d4,0x158ab6,0x158fbe,
    0x1593f8,0x1599a6,0x159f32,0x15a3d7,0x15a8f1,0x15aec6,0x15b418,0x15b947,
    0x15bed0,0x15c449,0x15c975,0x15ce7c,0x15d394,0x15d8ac,0x15ddc0,0x15e34c,
    0x15e8e8,0x15ee31,0x15f3a6,0x15f92d,0x15feba,0x1682ff,0x1688e0,0x168e41,
    0x1692df,0x169883,0x169cd0,0x16a26e,0x16a275,0x16a787,0x16aa06,0x16ae9d,
    0x16b3ff,0x16b87e,0x16be6b,0x16c13d,0x16c619,0x16cbbb,0x16d0f1,0x16d641,
    0x16d95a,0x16dd99,0x16e278,0x16e760,0x16ed25,0x16f20f,0x16f6b7,0x16fa5f,
    0x16fd29,0x1781cd,0x17868d,0x178b62,0x178fd5,0x179527,0x17994b,0x179ea7,
    0x17a30e,0x17a805,0x17acf8,0x17b2a2,0x17b7f9,0x17bc93,0x17c237,0x17c78e,
    0x17cd55,0x17d2bc,0x17d82f,0x17dcec,0x17e1cc,0x17e36b,0x17e842,0x17eb38,
    0x17ed58,0x17f06c,0x17f4fd,0x17fa39,0x17ff86,0x18845c,0x1889a1,0x188d64,
    0x18919d,0x189610,0x189857,0x189b24,0x189dd2,0x18a03f,0x18a4ed,0x18a7ba,
    0x18aedf,0x18af0d,0x18b520,0x18b953,
  };
  static const uint32 kCompBgPtrs[115] = {
    0x11b800,0x11bce2,0x11c15f,0x11c675,0x11cb84,0x11cf4c,0x11d2ce,0x11d726,
    0x11d9cf,0x11dec4,0x11e393,0x11e893,0x11ed7d,0x11f283,0x11f746,0x11fc21,
    0x11fff2,0x128498,0x128a0e,0x128f30,0x129326,0x129804,0x129d5b,0x12a272,
    0x12a6fe,0x12aa77,0x12ad83,0x12b167,0x12b51d,0x12b840,0x12bd54,0x12c1c9,
    0x12c73d,0x12cc86,0x12d198,0x12d6b1,0x12db6a,0x12e0ea,0x12e6bd,0x12eb51,
    0x12f135,0x12f6c5,0x12fc71,0x138129,0x138693,0x138bad,0x139117,0x139609,
    0x139b21,0x13a074,0x13a619,0x13ab2b,0x13b00c,0x13b4f5,0x13b9eb,0x13bebf,
    0x13c3ce,0x13c817,0x13cb68,0x13cfb5,0x13d460,0x13d8c2,0x13dd7a,0x13e266,
    0x13e7af,0x13ece5,0x13f245,0x13f6f0,0x13fc30,0x1480e9,0x14863b,0x148a7c,
    0x148f2a,0x149346,0x1497ed,0x149cc2,0x14a173,0x14a61d,0x14ab5d,0x14b083,
    0x14b4bd,0x14b94e,0x14be0e,0x14c291,0x14c7ba,0x14cce4,0x14d1db,0x14d6bd,
    0x14db77,0x14ded1,0x14e2ac,0x14e754,0x14ebae,0x14ef4e,0x14f309,0x14f6f4,
    0x14fa55,0x14ff8c,0x14ff93,0x14ff9a,0x14ffa1,0x14ffa8,0x14ffaf,0x14ffb6,
    0x14ffbd,0x14ffc4,0x14ffcb,0x14ffd2,0x14ffd9,0x14ffe0,0x14ffe7,0x14ffee,
    0x14fff5,0x18b520,0x18b953,
  };
  static Buf arr[115];
  for (int i = 0; i < 108; i++) {
    uint32 len = i < 12 ? 0x600 : Decomp(kCompSpritePtrs[i], false, NULL);
    RomBytes(&arr[i], kCompSpritePtrs[i], len);
  }
  PackAndFree(Asset("kSprGfx"), arr, 108);
  for (int i = 0; i < 115; i++)
    RomBytes(&arr[i], kCompBgPtrs[i], Decomp(kCompBgPtrs[i], false, NULL));
  PackAndFree(Asset("kBgGfx"), arr, 115);
}

// ---------------------------------------------------------------------------
// Dialogue (US): the compressed strings are kept exactly as in the ROM.
static void Dialogue(void) {
  static const uint8 kCmdLen[25] = {1, 1, 1, 1, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 1, 1, 1, 1, 1};
  // Dictionary: pointer table in bank 0E, 97 entries.
  enum { kDictNum = 97 };
  static Buf dict[kDictNum];
  for (int i = 0; i < kDictNum; i++) {
    uint16 a = RW(0x8EC703 + i * 2), b = RW(0x8EC703 + i * 2 + 2);
    RomBytes(&dict[i], 0x0E0000 | a, b - a);
  }
  Buf lang[2] = {0};
  PackAndFree(&lang[0], dict, kDictNum);

  static Buf strs[400];
  int n = 0;
  uint32 p = 0x9c8000;
  Buf cur = {0};
  for (;;) {
    uint8 c = RB(p);
    int l = (c >= 0x67 && c < 0x80) ? kCmdLen[c - 0x67] : 1;
    if (c == 0xff)
      break;
    if (c == 0x80) {
      p = 0x8edf40;
      cur.n = 0;
      continue;
    }
    if (c == 0x7f) {
      p += 1;
      if (n < 400) { strs[n] = cur; n++; }
      memset(&cur, 0, sizeof(cur));
      continue;
    }
    RomBytes(&cur, p, l);
    p += l;
  }
  BufFree(&cur);
  PackAndFree(&lang[1], strs, n);
  Buf all = {0};
  PackAndFree(&all, lang, 2);
  PackAndFree(Asset("kDialogue"), &all, 1);

  // Font: 2bpp glyphs + width table.
  Buf font[2] = {0};
  RomBytes(&font[0], 0x8E8000, 4096);
  RomBytes(&font[1], 0x8ECADF, 99);
  Buf f = {0};
  PackAndFree(&f, font, 2);
  PackAndFree(Asset("kDialogueFont"), &f, 1);

  Buf map[2] = {0};
  BufAdd(&map[0], "us", 2);
  uint8 m[3] = {0, 0, 0};
  BufAdd(&map[1], m, 3);
  Buf mm = {0};
  PackAndFree(&mm, map, 2);
  PackAndFree(Asset("kDialogueMap"), &mm, 1);
}

static void DungeonMap(void) {
  static const int kSizes[14] = {75, 125, 50, 75, 175, 75, 50, 75, 50, 200, 150, 75, 100, 200};
  static Buf r[14], r2[14];
  for (int i = 0; i < 14; i++) {
    uint32 addr = 0xa0000 + RW(0x8AF605 + i * 2);
    RomBytes(&r[i], addr, kSizes[i]);
    int nonzero = kSizes[i];
    for (int j = 0; j < kSizes[i]; j++)
      nonzero -= r[i].p[j] == 0xf;
    RomBytes(&r2[i], 0xa0000 + RW(0x8AFBE4 + i * 2), nonzero);
  }
  PackAndFree(Asset("kDungMap_FloorLayout"), r, 14);
  PackAndFree(Asset("kDungMap_Tiles"), r2, 14);
}

static void OverworldComp(void) {
  static Buf r[160];
  for (int i = 0; i < 160; i++) {
    uint32 addr = R24(0x82F94D + i * 3);
    RomBytes(&r[i], addr, Decomp(addr, true, NULL));
  }
  PackAndFree(Asset("kOverworld_Hibytes_Comp"), r, 160);
  for (int i = 0; i < 160; i++) {
    uint32 addr = R24(0x82FB2D + i * 3);
    RomBytes(&r[i], addr, Decomp(addr, true, NULL));
  }
  PackAndFree(Asset("kOverworld_Lobytes_Comp"), r, 160);
}

// ---------------------------------------------------------------------------
// compile_resources.print_overworld_tables
enum { kU8, kU16, kI8, kI16 };
typedef struct OwArr {
  const char *name;
  int type, size;
  int32 *v;  // INT32_MIN = unset
} OwArr;

#define UNSET ((int32)0x80000000)
static OwArr g_ow[64];
static int g_ow_n;

static int32 *OwAdd(const char *name, int type, int size, int32 init) {
  OwArr *a = &g_ow[g_ow_n++];
  a->name = name, a->type = type, a->size = size;
  a->v = malloc(sizeof(int32) * (size + 16384));
  for (int i = 0; i < size; i++) a->v[i] = init;
  return a->v;
}

static int32 *g_is_small;
static void AWrite(int32 *arr, int area, int key, int32 value) {
  arr[key] = value;
  if (area < 128 && !g_is_small[area])
    arr[key + 1] = arr[key + 8] = arr[key + 9] = value;
}

static int LoadOffs(int sx, int sy, int dx, int dy) {
  int x = (sx >> 4) + dx, y = (sy >> 4) + dy;
  return (y & 0x3f) << 7 | (x & 0x3f) << 1;
}

static bool g_ow_failed;

static void OverworldTables(void) {
  bool heads[160];
  for (int i = 0; i < 160; i++)
    heads[i] = i >= 128 || RB(0x82A5EC + (i & 63)) == (i & 63);

  g_ow_n = 0;
  g_is_small = OwAdd("kOverworldMapIsSmall", kU8, 192, 0);
  int32 *aux_theme = OwAdd("kOverworldAuxTileThemeIndexes", kU8, 128, UNSET);
  int32 *bg_pal = OwAdd("kOverworldBgPalettes", kU8, 136, UNSET);
  int32 *sign = OwAdd("kOverworld_SignText", kU16, 128, UNSET);
  int32 *music = OwAdd("kOwMusicSets", kU8, 256, UNSET);
  int32 *music2 = OwAdd("kOwMusicSets2", kU8, 96, UNSET);

  for (int i = 0; i < 160; i++) {
    if (!heads[i]) continue;
    g_is_small[i] = RB(0x82F88D + i) ? 1 : 0;
    if (i < 128) AWrite(aux_theme, i, i, RB(0x80FC9C + i));
    if (i < 136) AWrite(bg_pal, i, i, RB(0x80FD1C + i));
    if (i < 128) AWrite(sign, i, i, RW(0x87F51D + i * 2));
    if (i < 64) {
      for (int k = 0; k < 4; k++)
        AWrite(music, i, i + k * 64, RB(0x82C303 + i + k * 64));
    } else if (i < 160) {
      AWrite(music2, i, i - 64, RB(0x82C403 + i - 64));
    }
  }

  static const char *const kBirdNames[8] = {
    "kBirdTravel_ScreenIndex", "kBirdTravel_Map16LoadSrcOff", "kBirdTravel_ScrollX",
    "kBirdTravel_ScrollY", "kBirdTravel_LinkXCoord", "kBirdTravel_LinkYCoord",
    "kBirdTravel_CameraXScroll", "kBirdTravel_CameraYScroll"};
  int32 *bird[8];
  for (int k = 0; k < 8; k++) bird[k] = OwAdd(kBirdNames[k], kU16, 17, UNSET);
  int32 *bird_unk1 = OwAdd("kBirdTravel_Unk1", kI8, 17, UNSET);
  int32 *bird_unk3 = OwAdd("kBirdTravel_Unk3", kI8, 17, UNSET);
  int32 *whirl = OwAdd("kWhirlpoolAreas", kU16, 8, UNSET);
  int next_whirl = 0;
  for (int area = 0; area < 160; area++) {
    if (!heads[area]) continue;
    for (int i = 0; i < 17; i++) {
      int screen = RW(0x82EAE5 + i * 2);
      if (screen != area) continue;
      int load_offs = RW(0x82EB07 + i * 2);
      int scroll_y = RW(0x82EB29 + i * 2), scroll_x = RW(0x82EB4B + i * 2);
      int pos_y = RW(0x82EB6D + i * 2), pos_x = RW(0x82EB8F + i * 2);
      int cam_y = RW(0x82EBB1 + i * 2), cam_x = RW(0x82EBD3 + i * 2);
      int base_x = (screen & 7) << 9, base_y = (screen & 56) << 6;
      int sx = scroll_x - base_x, sy = scroll_y - base_y;
      int lx = ((load_offs >> 1) - (sx >> 4)) & 0x3f, ly = ((load_offs >> 7) - (sy >> 4)) & 0x3f;
      int j;
      if (i < 9) {
        j = i;
      } else {
        whirl[next_whirl] = RW(0x82ECF8 + (i - 9) * 2);
        j = next_whirl + 9;
        next_whirl++;
      }
      int bx = (area & 7) << 9, by = (area & 56) << 6;
      bird[0][j] = area;
      bird[1][j] = LoadOffs(sx, sy, lx, ly);
      bird[2][j] = sx + bx;
      bird[3][j] = sy + by;
      bird[4][j] = pos_x - base_x + bx;
      bird[5][j] = pos_y - base_y + by;
      bird[6][j] = cam_x - base_x + bx;
      bird[7][j] = cam_y - base_y + by;
      bird_unk1[j] = RI8(0x82EBF5 + i * 2);
      bird_unk3[j] = RI8(0x82EC17 + i * 2);
    }
  }

  int32 *ent_area = OwAdd("kOverworld_Entrance_Area", kU16, 129, UNSET);
  int32 *ent_pos = OwAdd("kOverworld_Entrance_Pos", kU16, 129, UNSET);
  int32 *ent_id = OwAdd("kOverworld_Entrance_Id", kU8, 129, UNSET);
  for (int area = 0; area < 160; area++) {
    if (!heads[area]) continue;
    for (int i = 0; i < 129; i++) {
      if (RW(0x9BB96F + i * 2) != area) continue;
      int pos = RW(0x9BBA71 + i * 2);
      ent_area[i] = area;
      ent_id[i] = RB(0x9BBB73 + i);
      ent_pos[i] = ((pos >> 1) & 0x3f) << 1 | ((pos >> 7) & 0x3f) << 7;
    }
  }

  int32 *hole_area = OwAdd("kFallHole_Area", kU16, 19, UNSET);
  int32 *hole_pos = OwAdd("kFallHole_Pos", kU16, 19, UNSET);
  int32 *hole_ent = OwAdd("kFallHole_Entrances", kU8, 19, UNSET);
  {
    int hn = 0;
    int32 holes[19][3];
    for (int area = 0; area < 160; area++) {
      if (!heads[area]) continue;
      for (int i = 0; i < 19; i++) {
        if (RW(0x9BB826 + i * 2) != area) continue;
        int pos = RW(0x9BB800 + i * 2) + 0x400;
        int x = (pos >> 1) & 0x3f, y = (pos >> 7) & 0x3f;
        holes[hn][0] = RB(0x9BB84C + i);
        holes[hn][1] = x << 1 | ((y - 8) & 0x3f) << 7;
        holes[hn][2] = area;
        hn++;
      }
    }
    // sorted(holes): tuples (entrance, pos, area)
    for (int a = 1; a < hn; a++) {
      for (int b = a; b > 0; b--) {
        int32 *p = holes[b - 1], *q = holes[b];
        bool gt = p[0] != q[0] ? p[0] > q[0] : p[1] != q[1] ? p[1] > q[1] : p[2] > q[2];
        if (!gt) break;
        for (int k = 0; k < 3; k++) { int32 t = p[k]; p[k] = q[k]; q[k] = t; }
      }
    }
    for (int i = 0; i < hn; i++) {
      hole_area[i] = holes[i][2];
      hole_pos[i] = holes[i][1];
      hole_ent[i] = holes[i][0];
    }
  }

  int32 *ex_screen = OwAdd("kExitData_ScreenIndex", kU8, 79, UNSET);
  static const char *const kExitNames[8] = {
    "kExitDataRooms", "kExitData_Map16LoadSrcOff", "kExitData_ScrollX",
    "kExitData_ScrollY", "kExitData_XCoord", "kExitData_YCoord",
    "kExitData_CameraXScroll", "kExitData_CameraYScroll"};
  int32 *ex[8];
  for (int k = 0; k < 8; k++) ex[k] = OwAdd(kExitNames[k], kU16, 79, UNSET);
  int32 *ex_ndoor = OwAdd("kExitData_NormalDoor", kU16, 79, 0);
  int32 *ex_fdoor = OwAdd("kExitData_FancyDoor", kU16, 79, 0);
  int32 *ex_unk1 = OwAdd("kExitData_Unk1", kI8, 79, UNSET);
  int32 *ex_unk3 = OwAdd("kExitData_Unk3", kI8, 79, UNSET);
  int32 *sp_top = OwAdd("kSpExit_Top", kU16, 16, 0);
  int32 *sp_bottom = OwAdd("kSpExit_Bottom", kU16, 16, 0);
  int32 *sp_left = OwAdd("kSpExit_Left", kU16, 16, 0);
  int32 *sp_right = OwAdd("kSpExit_Right", kU16, 16, 0);
  int32 *sp_tab4 = OwAdd("kSpExit_Tab4", kI16, 16, 0);
  int32 *sp_tab5 = OwAdd("kSpExit_Tab5", kI16, 16, 0);
  int32 *sp_tab6 = OwAdd("kSpExit_Tab6", kI16, 16, 0);
  int32 *sp_tab7 = OwAdd("kSpExit_Tab7", kI16, 16, 0);
  int32 *sp_ledge = OwAdd("kSpExit_LeftEdgeOfMap", kU16, 16, 0);
  int32 *sp_dir = OwAdd("kSpExit_Dir", kU8, 16, 0);
  int32 *sp_sprgfx = OwAdd("kSpExit_SprGfx", kU8, 16, 0);
  int32 *sp_auxgfx = OwAdd("kSpExit_AuxGfx", kU8, 16, 0);
  int32 *sp_palbg = OwAdd("kSpExit_PalBg", kU8, 16, 0);
  int32 *sp_palspr = OwAdd("kSpExit_PalSpr", kU8, 16, 0);
  for (int area = 0; area < 160; area++) {
    if (!heads[area]) continue;
    for (int i = 0; i < 79; i++) {
      int screen = RB(0x82DE28 + i);
      if (screen != area) continue;
      int room = RW(0x82dd8a + i * 2);
      int load_offs = RW(0x82DE77 + i * 2);
      int scroll_y = RW(0x82DF15 + i * 2), scroll_x = RW(0x82DFB3 + i * 2);
      int pos_y = RW(0x82E051 + i * 2), pos_x = RW(0x82E0EF + i * 2);
      int cam_y = RW(0x82E18D + i * 2), cam_x = RW(0x82E22B + i * 2);
      int ndoor = RW(0x82E367 + i * 2), fdoor = RW(0x82E405 + i * 2);
      int base_x = (screen & 7) << 9, base_y = (screen & 56) << 6;
      int sx = scroll_x - base_x, sy = scroll_y - base_y;
      int lx = ((load_offs >> 1) - (sx >> 4)) & 0x3f, ly = ((load_offs >> 7) - (sy >> 4)) & 0x3f;
      int bx = (area & 7) << 9, by = (area & 56) << 6;
      ex_screen[i] = area;
      ex[0][i] = room;
      ex[1][i] = LoadOffs(sx, sy, lx, ly);
      ex[2][i] = sx + bx;
      ex[3][i] = sy + by;
      ex[4][i] = pos_x - base_x + bx;
      ex[5][i] = pos_y - base_y + by;
      ex[6][i] = cam_x - base_x + bx;
      ex[7][i] = cam_y - base_y + by;
      ex_unk1[i] = RI8(0x82E2C9 + i);
      ex_unk3[i] = RI8(0x82E318 + i);
      if (fdoor != 0)
        ex_fdoor[i] = fdoor & 0xbffe;
      else if (ndoor != 0)
        ex_ndoor[i] = ndoor & 0xbffe;
      if (room >= 0x180 && room < 0x190) {
        int j = room - 0x180;
        sp_dir[j] = (RB(0x82E801 + j) >> 1) * 2;
        sp_sprgfx[j] = RB(0x82E811 + j);
        sp_auxgfx[j] = RB(0x82E821 + j);
        sp_palbg[j] = RB(0x82E831 + j);
        sp_palspr[j] = RB(0x82E841 + j);
        sp_top[j] = RW(0x82e6e1 + j * 2);
        sp_bottom[j] = RW(0x82e701 + j * 2);
        sp_left[j] = RW(0x82e721 + j * 2);
        sp_right[j] = RW(0x82e741 + j * 2);
        sp_ledge[j] = RW(0x82E7E1 + j * 2);
        sp_tab4[j] = RI16(0x82e761 + j * 2);
        sp_tab6[j] = RI16(0x82e781 + j * 2);
        sp_tab5[j] = RI16(0x82e7a1 + j * 2);
        sp_tab7[j] = RI16(0x82e7c1 + j * 2);
      }
    }
  }

  int32 *sec_offs = OwAdd("kOverworldSecrets_Offs", kU16, 128, UNSET);
  OwArr *sec_arr = &g_ow[g_ow_n];
  int32 *secrets = OwAdd("kOverworldSecrets", kU8, 0, UNSET);
  for (int area = 0; area < 128; area++) {
    if (!heads[area]) continue;
    uint32 ea = 0x9b0000 | RW(0x9BC2F9 + area * 2);
    if (RW(ea) == 0xffff) continue;
    AWrite(sec_offs, area, area, sec_arr->size);
    for (; RW(ea) != 0xffff; ea += 3) {
      uint16 pos = RW(ea);
      secrets[sec_arr->size++] = pos & 0xff;
      secrets[sec_arr->size++] = pos >> 8;
      secrets[sec_arr->size++] = RB(ea + 2);
    }
    secrets[sec_arr->size++] = 0xff;
    secrets[sec_arr->size++] = 0xff;
  }
  for (int i = 0; i < 128; i++)
    if (sec_offs[i] == UNSET) sec_offs[i] = sec_arr->size - 2;

  int32 *spr_offs = OwAdd("kOverworldSpriteOffs", kU16, 144 * 3, 0);
  OwArr *spr_arr = &g_ow[g_ow_n];
  int32 *sprites = OwAdd("kOverworldSprites", kU8, 0, UNSET);
  int32 *spr_gfx = OwAdd("kOverworldSpriteGfx", kU8, 256, UNSET);
  int32 *spr_pal = OwAdd("kOverworldSpritePalettes", kU8, 256, UNSET);
  sprites[spr_arr->size++] = 0xff;
  static const struct { int start, end; uint32 table; int stages[2], nstages, infostage; } kRanges[4] = {
    {0, 64, 0x89C881, {0}, 1, 0},
    {0, 64, 0x89C901, {1}, 1, 1},
    {0, 64, 0x89CA21, {2}, 1, 2},
    {64, 144, 0x89CA21, {1, 2}, 2, 3},
  };
  for (int r = 0; r < 4; r++) {
    for (int area = kRanges[r].start; area < kRanges[r].end; area++) {
      if (!heads[area]) continue;
      if (area < 128) {
        int stage = kRanges[r].infostage;
        AWrite(spr_gfx, area, (area & 63) + stage * 64, RB(0x80FA41 + (area & 63) + stage * 64));
        AWrite(spr_pal, area, (area & 63) + stage * 64, RB(0x80FB41 + (area & 63) + stage * 64));
      }
      uint32 ea = 0x890000 + RW(kRanges[r].table + area * 2);
      if (RB(ea) == 0xff) continue;
      for (int k = 0; k < kRanges[r].nstages; k++)
        spr_offs[kRanges[r].stages[k] * 144 + area] = spr_arr->size;
      for (; RB(ea) != 0xff; ea += 3) {
        sprites[spr_arr->size++] = RB(ea);
        sprites[spr_arr->size++] = RB(ea + 1);
        sprites[spr_arr->size++] = RB(ea + 2);
      }
      sprites[spr_arr->size++] = 0xff;
    }
  }

  // A.write()
  for (int i = 0; i < g_ow_n; i++) {
    OwArr *a = &g_ow[i];
    Buf *b = Asset(a->name);
    for (int k = 0; k < a->size; k++) {
      int32 v = a->v[k];
      if (v == UNSET) {
        fprintf(stderr, "assets_extract: %s[%d] unset\n", a->name, k);
        g_ow_failed = true;
        v = 0;
      }
      if (a->type == kU8 || a->type == kI8) BufByte(b, (uint8)v);
      else BufWord(b, (uint16)v);
    }
    free(a->v);
  }
}

// ---------------------------------------------------------------------------
// SHA-1, to make sure we got the right ROM.
typedef struct { uint32 h[5]; uint64 len; uint8 buf[64]; int n; } Sha1;
static uint32 Rol(uint32 x, int n) { return x << n | x >> (32 - n); }
static void Sha1Block(Sha1 *s, const uint8 *p) {
  uint32 w[80], a = s->h[0], b = s->h[1], c = s->h[2], d = s->h[3], e = s->h[4];
  for (int i = 0; i < 16; i++) w[i] = p[i * 4] << 24 | p[i * 4 + 1] << 16 | p[i * 4 + 2] << 8 | p[i * 4 + 3];
  for (int i = 16; i < 80; i++) w[i] = Rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
  for (int i = 0; i < 80; i++) {
    uint32 f, k;
    if (i < 20) f = (b & c) | (~b & d), k = 0x5A827999;
    else if (i < 40) f = b ^ c ^ d, k = 0x6ED9EBA1;
    else if (i < 60) f = (b & c) | (b & d) | (c & d), k = 0x8F1BBCDC;
    else f = b ^ c ^ d, k = 0xCA62C1D6;
    uint32 t = Rol(a, 5) + f + e + k + w[i];
    e = d, d = c, c = Rol(b, 30), b = a, a = t;
  }
  s->h[0] += a, s->h[1] += b, s->h[2] += c, s->h[3] += d, s->h[4] += e;
}
static void Sha1Calc(const uint8 *data, size_t len, uint8 out[20]) {
  Sha1 s = {{0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0}, 0, {0}, 0};
  size_t i = 0;
  for (; i + 64 <= len; i += 64) Sha1Block(&s, data + i);
  uint8 tail[128] = {0};
  size_t rem = len - i;
  memcpy(tail, data + i, rem);
  tail[rem] = 0x80;
  size_t tl = rem + 1 + 8 <= 64 ? 64 : 128;
  uint64 bits = (uint64)len * 8;
  for (int k = 0; k < 8; k++) tail[tl - 1 - k] = (uint8)(bits >> (k * 8));
  for (size_t k = 0; k < tl; k += 64) Sha1Block(&s, tail + k);
  for (int k = 0; k < 20; k++) out[k] = (uint8)(s.h[k >> 2] >> (24 - (k & 3) * 8));
}

// ---------------------------------------------------------------------------
uint8 *AssetsExtract_FromRom(const uint8 *rom, size_t rom_len, size_t *out_len, char *err, size_t err_size) {
  static const uint8 kUsSha1[20] = {0x6D, 0x4F, 0x10, 0xA8, 0xB1, 0x0E, 0x10, 0xDB, 0xE6, 0x24,
                                    0xCB, 0x23, 0xCF, 0x03, 0xB8, 0x8B, 0xB8, 0x25, 0x29, 0x73};
  if ((rom_len & 0x7fff) == 512) {  // copier header
    rom += 512;
    rom_len -= 512;
  }
  uint8 hash[20];
  Sha1Calc(rom, rom_len, hash);
  if (rom_len != 0x100000 || memcmp(hash, kUsSha1, 20) != 0) {
    snprintf(err, err_size, "This is not the US version of A Link to the Past.\n"
             "Expected SHA-1 6D4F10A8B10E10DBE624CB23CF03B88BB8252973.");
    return NULL;
  }
  g_rom = rom;
  g_ow_failed = false;
  memset(g_out, 0, sizeof(g_out));

  // Plain copies.
  for (int i = 0; i < kRecipeNumAssets; i++) {
    if (kRecipeRomOffset[i] >= 0)
      BufAdd(&g_out[i], rom + kRecipeRomOffset[i], kRecipeSize[i]);
  }
  SoundBank("kSoundBank_intro", 0x998000, kRecipeSpc_intro);
  SoundBank("kSoundBank_indoor", 0x9b8000, kRecipeSpc_indoor);
  SoundBank("kSoundBank_ending", 0x9ad380, kRecipeSpc_ending);
  DungeonRooms();
  Buf ed = {0};
  Decomp(0x83e800, true, &ed);
  BufAdd(Asset("kEnemyDamageData"), ed.p, ed.n);
  BufFree(&ed);
  DungeonSprites();
  Images();
  Dialogue();
  DungeonMap();
  OverworldComp();
  OverworldTables();

  // Sanity check: every asset must have the size of the reference build.
  for (int i = 0; i < kRecipeNumAssets; i++) {
    if (g_out[i].n != kRecipeSize[i] || g_ow_failed) {
      snprintf(err, err_size, "Asset %s has the wrong size (%d, expected %d).",
               kRecipeAssetNames[i], (int)g_out[i].n, (int)kRecipeSize[i]);
      for (int j = 0; j < kRecipeNumAssets; j++) BufFree(&g_out[j]);
      return NULL;
    }
  }

  // write_assets_to_file
  static const uint8 kSig[48] = {kAssets_Sig};
  Buf f = {0};
  BufAdd(&f, kSig, 48);
  uint8 zeros[32] = {0};
  BufAdd(&f, zeros, 32);
  uint32 key_len = 0;
  for (int i = 0; i < kRecipeNumAssets; i++)
    key_len += (uint32)strlen(kRecipeAssetNames[i]) + 1;
  uint32 hdr[2] = {kRecipeNumAssets, key_len};
  BufAdd(&f, hdr, 8);
  for (int i = 0; i < kRecipeNumAssets; i++) {
    uint32 sz = (uint32)g_out[i].n;
    BufAdd(&f, &sz, 4);
  }
  for (int i = 0; i < kRecipeNumAssets; i++)
    BufAdd(&f, kRecipeAssetNames[i], strlen(kRecipeAssetNames[i]) + 1);
  for (int i = 0; i < kRecipeNumAssets; i++) {
    while (f.n & 3) BufByte(&f, 0);
    BufAdd(&f, g_out[i].p, g_out[i].n);
    BufFree(&g_out[i]);
  }
  *out_len = f.n;
  return f.p;
}
