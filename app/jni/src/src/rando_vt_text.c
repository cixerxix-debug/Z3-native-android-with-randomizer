// alttpr.com dialogue for randomizer saves: a port of
// alttp_vt_randomizer app/Support/Dialog.php convertDialogCompressed() that
// writes the US text format instead of alttpr's Japanese-engine bytes (the
// command bytes after alttpr's 0xFE prefix are the US command codes), and of
// the per-seed texts in Randomizer::setTexts().
#include "rando_vt_text.h"
#include "rando_vt.h"
#include <stdio.h>
#include <string.h>

enum {
  kWidth = 19,
  kMaxLines = 96,
  kLineLen = 160,
  // US commands (kText_CommandNames_US + 0x67)
  kCmd_NextPic = 0x67, kCmd_Choose = 0x68, kCmd_Item = 0x69, kCmd_Name = 0x6a,
  kCmd_Window = 0x6b, kCmd_Number = 0x6c, kCmd_Position = 0x6d,
  kCmd_ScrollSpd = 0x6e, kCmd_Selchg = 0x6f, kCmd_Choose3 = 0x71, kCmd_Choose2 = 0x72,
  kCmd_Scroll = 0x73, kCmd_Line1 = 0x74, kCmd_Line2 = 0x75, kCmd_Line3 = 0x76,
  kCmd_Color = 0x77, kCmd_Wait = 0x78, kCmd_Sound = 0x79, kCmd_Speed = 0x7a,
  kCmd_Waitkey = 0x7e,
};

typedef struct {
  int n;
  char s[kMaxLines][kLineLen];
  bool option[kMaxLines];  // choice option, laid out for the US cursor
} Lines;

static void AddLine(Lines *l, const char *s, int len) {
  if (l->n >= kMaxLines)
    return;
  if (len >= kLineLen)
    len = kLineLen - 1;
  memcpy(l->s[l->n], s, len);
  l->s[l->n][len] = 0;
  l->option[l->n] = false;
  l->n++;
}

// PHP wordwrap($s, 19, "\n", false), single-character break fast path.
static void WrapAscii(const char *s, int len, Lines *out) {
  char buf[kLineLen * 4];
  if (len >= (int)sizeof(buf))
    len = sizeof(buf) - 1;
  memcpy(buf, s, len);
  int laststart = 0, lastspace = 0;
  for (int cur = 0; cur < len; cur++) {
    if (s[cur] == '\n') {
      laststart = lastspace = cur + 1;
    } else if (s[cur] == ' ') {
      if (cur - laststart >= kWidth) {
        buf[cur] = '\n';
        laststart = cur + 1;
      }
      lastspace = cur;
    } else if (cur - laststart >= kWidth && laststart != lastspace) {
      buf[lastspace] = '\n';
      laststart = lastspace + 1;
    }
  }
  int start = 0;
  for (int i = 0; i <= len; i++) {
    if (i == len || buf[i] == '\n') {
      AddLine(out, buf + start, i - start);
      start = i + 1;
    }
  }
}

// alttpr's mb_wordwrap() (app/Helpers/str.php), used when the line has
// special characters.
static void WrapMb(const char *s, int len, Lines *out) {
  while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t'))
    len--;  // rtrim
  if (len <= kWidth) {
    AddLine(out, s, len);
    return;
  }
  char actual[kLineLen * 4];
  int alen = 0;
  int i = 0;
  for (;;) {
    int j = i;
    while (j < len && s[j] != ' ')
      j++;
    int wlen = j - i;
    if (alen + wlen <= kWidth) {
      memcpy(actual + alen, s + i, wlen);
      alen += wlen;
      actual[alen++] = ' ';
    } else {
      if (alen) {
        int t = alen;
        while (t > 0 && actual[t - 1] == ' ')
          t--;
        AddLine(out, actual, t);
      }
      memcpy(actual, s + i, wlen);
      alen = wlen;
      actual[alen++] = ' ';
    }
    if (j >= len)
      break;
    i = j + 1;
  }
  int a = 0, b = alen;  // trim
  while (a < b && actual[a] == ' ') a++;
  while (b > a && actual[b - 1] == ' ') b--;
  AddLine(out, actual + a, b - a);
}

// Choice options. alttpr's engine has a fixed-width font ("  ≥ Yes" /
// "    No"); the US one is variable width and draws the arrow with its own
// cursor messages (1/2, 6-10, 11/12), which expect the original spacing: a
// space is narrower than the arrow. So the options are rewritten like the
// game's own: Choose "    > Yes" / "       No", Selchg "  >Yes" / "    No",
// menus (Choose2/Choose3) "> Yes" / "   No".
enum { kOpt_Choose, kOpt_Selchg, kOpt_Menu };

static int OptionsBefore(const char *cmd, int *style) {
  if (!strcmp(cmd, "{CHOICE}")) return *style = kOpt_Choose, 2;
  if (!strcmp(cmd, "{SELCHG}")) return *style = kOpt_Selchg, 2;
  if (!strcmp(cmd, "{CHOICE3}")) return *style = kOpt_Menu, 2;  // US Choose2
  if (!strcmp(cmd, "{CHOICE2}")) return *style = kOpt_Menu, 3;  // US Choose3
  return 0;
}

static void LayoutOption(char *line, int style) {
  static const char *const kSel[] = {"    \x80 ", "  \x80", "\x80 "};
  static const char *const kUnsel[] = {"       ", "    ", "   "};
  const char *p = line;
  while (*p == ' ')
    p++;
  bool sel = (unsigned char)*p == 0x80;
  if (sel)
    for (p++; *p == ' '; p++) {}
  char body[kLineLen];
  snprintf(body, sizeof(body), "%s", p);
  snprintf(line, kLineLen, "%s%s", sel ? kSel[style] : kUnsel[style], body);
}

static void LayoutOptions(Lines *l) {
  for (int c = 0; c < l->n; c++) {
    int style, n = l->s[c][0] == '{' ? OptionsBefore(l->s[c], &style) : 0;
    for (int k = c - 1; k >= 0 && n > 0; k--) {
      if (l->s[k][0] == '{')
        continue;
      LayoutOption(l->s[k], style);
      l->option[k] = true;
      n--;
    }
  }
}

typedef struct {
  uint8_t *p, *end;
} Out;

static void Put(Out *o, int b) {
  if (o->p < o->end)
    *o->p++ = (uint8_t)b;
}

static void PutChar(Out *o, unsigned char c) {
  if (c >= 'A' && c <= 'Z') return Put(o, c - 'A');
  if (c >= 'a' && c <= 'z') return Put(o, 26 + c - 'a');
  if (c >= '0' && c <= '9') return Put(o, 52 + c - '0');
  switch (c) {
  case '!': return Put(o, 62);
  case '?': return Put(o, 63);
  case '-': case '~': return Put(o, 64);
  case '.': case ':': return Put(o, 65);
  case ',': return Put(o, 66);
  case 0x81: return Put(o, 67);  // …
  case 0x80: return Put(o, 68);  // ≥ (choice cursor)
  case '(': return Put(o, 69);
  case ')': return Put(o, 70);
  case '^': return Put(o, 71);   // Hylian ankh
  case '=': return Put(o, 72);   // Hylian waves
  case '%': return Put(o, 73);   // Hylian bird
  case '>': return Put(o, 74), Put(o, 75);  // Link's face
  case '"': return Put(o, 76);
  case 0x82: return Put(o, 77);  // ↑
  case 0x83: return Put(o, 78);  // ↓
  case 0x85: return Put(o, 79);  // ←
  case 0x84: return Put(o, 80);  // →
  case '\'': return Put(o, 81);
  case 0x86: return Put(o, 82), Put(o, 83);  // ¼ heart
  case 0x87: return Put(o, 84), Put(o, 83);  // ½
  case 0x88: return Put(o, 85), Put(o, 86);  // ¾
  case 0x89: return Put(o, 87), Put(o, 88);  // ♥
  case '<': return Put(o, 90);
  case '@': return Put(o, kCmd_Name);
  case 0x8a: case 0x8b: case 0x8c: case 0x8d:
    return Put(o, kCmd_Number), Put(o, c - 0x8a);
  }
  Put(o, 89);  // space, as alttpr does for anything else
}

static void Cmd(Out *o, const uint8_t *b, int n) {
  for (int i = 0; i < n; i++)
    Put(o, b[i]);
}

#define CMD(...) do { static const uint8_t k[] = {__VA_ARGS__}; Cmd(&o, k, sizeof(k)); } while (0)

int VtText_Encode(const char *text, bool pause, uint8_t *out, int out_size) {
  static Lines lines;
  Out o = {out, out + out_size};
  bool pad_out = false;

  lines.n = 0;
  for (const char *p = text;;) {
    const char *eol = strchr(p, '\n');
    int len = eol ? (int)(eol - p) : (int)strlen(p);
    bool mb = false;
    for (int i = 0; i < len; i++)
      mb |= (unsigned char)p[i] >= 0x80;
    (mb ? WrapMb : WrapAscii)(p, len, &lines);
    if (!eol)
      break;
    p = eol + 1;
  }

  for (int k = 0; k < lines.n; k++) {  // trim command lines as alttpr does
    if (lines.s[k][0] != '{')
      continue;
    int b = (int)strlen(lines.s[k]);
    while (b > 0 && (lines.s[k][b - 1] == ' ' || lines.s[k][b - 1] == '\t'))
      lines.s[k][--b] = 0;
  }
  LayoutOptions(&lines);

  int nlines = lines.n;
  int line_count = (lines.n && lines.s[lines.n - 1][0] == '{') ? nlines - 1 : nlines;
  int i = 0;
  for (int li = 0; li < nlines; li++) {
    char *line = lines.s[li];
    if (line[0] == '{') {
      char cmd[32];
      int a = 0, b = (int)strlen(line);
      while (b > a && (line[b - 1] == ' ' || line[b - 1] == '\t')) b--;
      snprintf(cmd, sizeof(cmd), "%.*s", b - a, line + a);
      if (!strcmp(cmd, "{SPEED0}")) CMD(kCmd_Speed, 0);
      else if (!strcmp(cmd, "{SPEED2}")) CMD(kCmd_Speed, 2);
      else if (!strcmp(cmd, "{SPEED6}")) CMD(kCmd_Speed, 6);
      else if (!strcmp(cmd, "{PAUSE1}")) CMD(kCmd_Wait, 1);
      else if (!strcmp(cmd, "{PAUSE3}")) CMD(kCmd_Wait, 3);
      else if (!strcmp(cmd, "{PAUSE5}")) CMD(kCmd_Wait, 5);
      else if (!strcmp(cmd, "{PAUSE7}")) CMD(kCmd_Wait, 7);
      else if (!strcmp(cmd, "{PAUSE9}")) CMD(kCmd_Wait, 9);
      else if (!strcmp(cmd, "{INPUT}")) CMD(kCmd_Waitkey);
      else if (!strcmp(cmd, "{CHOICE}")) CMD(kCmd_Choose);
      else if (!strcmp(cmd, "{ITEMSELECT}")) CMD(kCmd_Item);
      else if (!strcmp(cmd, "{CHOICE2}")) CMD(kCmd_Choose3);
      else if (!strcmp(cmd, "{CHOICE3}")) CMD(kCmd_Choose2);
      else if (!strcmp(cmd, "{SELCHG}")) CMD(kCmd_Selchg);
      else if (!strcmp(cmd, "{C:GREEN}")) CMD(kCmd_Color, 7);
      else if (!strcmp(cmd, "{C:YELLOW}")) CMD(kCmd_Color, 2);
      else if (!strcmp(cmd, "{HARP}")) CMD(kCmd_Sound, 0x2d);
      else if (!strcmp(cmd, "{MENU}")) CMD(kCmd_Position, 0);
      else if (!strcmp(cmd, "{BOTTOM}")) CMD(kCmd_Position, 1);
      else if (!strcmp(cmd, "{NOBORDER}")) CMD(kCmd_Window, 2);
      else if (!strcmp(cmd, "{CHANGEPIC}")) CMD(kCmd_NextPic, kCmd_NextPic);
      else if (!strcmp(cmd, "{CHANGEMUSIC}")) CMD(kCmd_NextPic);
      else if (!strcmp(cmd, "{INTRO}")) {
        pad_out = true;
        CMD(kCmd_ScrollSpd, 0, kCmd_Color, 7, kCmd_Speed, 3, kCmd_Window, 2, kCmd_NextPic);
      } else if (!strcmp(cmd, "{NOTEXT}")) {
        // Window type 4 = RenderText_Draw_Finish: the box closes at once.
        o.p = out;
        CMD(kCmd_ScrollSpd, 0, kCmd_Window, 4);
        return (int)(o.p - out);
      } else if (!strcmp(cmd, "{IBOX}")) {
        CMD(kCmd_Window, 2, kCmd_Color, 7, kCmd_Speed, 3, kCmd_Line1);
      }
      line_count--;
      continue;
    }

    if (i == 1)
      Put(&o, kCmd_Line2);
    else if (i >= 2)
      Put(&o, (i >= 3 && i < nlines) ? kCmd_Scroll : kCmd_Line3);

    int n = (int)strlen(line);
    int max_len = lines.option[li] ? 28 : kWidth;  // options got wider prefixes
    if (n > max_len)
      n = max_len;  // mb_substr($line, 0, 19)
    for (int k = 0; k < n; k++)
      PutChar(&o, (unsigned char)line[k]);
    if (pad_out && i < 3)
      for (int k = n; k < kWidth; k++)
        Put(&o, 89);
    i++;

    // (Not between choice options: both have to be on screen for the cursor.)
    if (pause && i % 3 == 0 && line_count > i && !lines.option[li])
      Put(&o, kCmd_Waitkey);
  }
  return (int)(o.p - out);
}
#undef CMD

// ---------------------------------------------------------------------------
// Per-seed texts (Randomizer::setTexts with the Default preset: Open world,
// goal Ganon, 7/7 crystals). Ganon's silver arrow lines and the Ganon/tower
// signs are alttpr-only messages, so they're left out.

static const char *PrizeRegion(const VtResult *r, int item) {
  for (int l = 0; l < kVtNumLocations; l++)
    if (r->loc_item[l] == item)
      return kVtRegions[kVtLocations[l].region].name;
  return "somewhere";
}

static void SetSeedText(VtResult *r, int slot, uint16_t msg, const char *text) {
  r->seed_text_msg[slot] = msg;
  snprintf(r->seed_text[slot], sizeof(r->seed_text[slot]), "%s", text);
}

// Location::getItemPedestalText / Drop\Bombos::getItemText for the item at
// a location. (Default preset: no generic keys.)
static const char *ItemText(const VtResult *r, const char *location, bool pedestal) {
  int l = VtGen_FindLocation(location);
  int item = l >= 0 ? r->loc_item[l] : I_NONE;
  if (item < 0)
    return kVtItemText_Default;
  const char *name = kVtItems[item].name;
  for (int i = 0; i < kVtNumItemTexts; i++)  // dungeon-specific keys come first
    if (!strcmp(kVtItemTexts[i].item, name) && (!strncmp(name, "Key", 3) || !strncmp(name, "BigKey", 6)))
      return pedestal ? kVtItemTexts[i].pedestal : kVtItemTexts[i].tablet;
  uint16_t f = kVtItems[item].flags;
  if (f & IC_KEY) return kVtItemText_Key;
  if (f & IC_BIGKEY) return kVtItemText_BigKey;
  if (f & IC_MAP) return kVtItemText_Map;
  if (f & IC_COMPASS) return kVtItemText_Compass;
  for (int i = 0; i < kVtNumItemTexts; i++)
    if (!strcmp(kVtItemTexts[i].item, name))
      return pedestal ? kVtItemTexts[i].pedestal : kVtItemTexts[i].tablet;
  return kVtItemText_Default;
}

void VtGen_Texts(VtResult *r) {
  char buf[kVtSeedTextLen];
  int slot = 0;
  SetSeedText(r, slot++, kVtMsg_uncle_leaving_text,
              kVtPool_uncle[VtRandInt(0, kVtPoolSize_uncle - 1)]);
  snprintf(buf, sizeof(buf), "Want something\nfor free? Go\nearn the green\npendant in\n%s"
           "\nand I'll give\nyou something.", PrizeRegion(r, I_PendantOfCourage));
  SetSeedText(r, slot++, kVtMsg_sahasrahla_bring_courage, buf);
  snprintf(buf, sizeof(buf), "bring me the\ncrystals from\n%s\nand\n%s\nso I can make\na big bomb!",
           PrizeRegion(r, I_Crystal5), PrizeRegion(r, I_Crystal6));
  SetSeedText(r, slot++, kVtMsg_bomb_shop, buf);
  SetSeedText(r, slot++, kVtMsg_blind_by_the_light,
              kVtPool_blind[VtRandInt(0, kVtPoolSize_blind - 1)]);
  SetSeedText(r, slot++, kVtMsg_kakariko_tavern_fisherman,
              kVtPool_tavern_man[VtRandInt(0, kVtPoolSize_tavern_man - 1)]);
  SetSeedText(r, slot++, kVtMsg_ganon_fall_in,
              kVtPool_ganon_1[VtRandInt(0, kVtPoolSize_ganon_1 - 1)]);
  snprintf(buf, sizeof(buf), "{NOBORDER}\n%s",
           kVtPool_triforce[VtRandInt(0, kVtPoolSize_triforce - 1)]);
  SetSeedText(r, slot++, kVtMsg_end_triforce, buf);
  // Location setItem: what the pedestal and the tablets say when read with
  // the Book of Mudora.
  SetSeedText(r, slot++, kVtMsg_mastersword_pedestal_translated,
              ItemText(r, "Master Sword Pedestal", true));
  SetSeedText(r, slot++, kVtMsg_tablet_ether_book, ItemText(r, "Ether Tablet", false));
  SetSeedText(r, slot++, kVtMsg_tablet_bombos_book, ItemText(r, "Bombos Tablet", false));
  // HintService::applyHints with spoil.Hints off (Beginner) replaces the sign
  // that says the telepathic tiles can have hints.
  if (r->preset == kVtPreset_Beginner)
    SetSeedText(r, slot++, kVtMsg_sign_north_of_links_house, "Randomizer v31\n\n>    -veetorp");
  while (slot < kVtNumSeedTexts)
    r->seed_text_msg[slot++] = 0xffff;
}

// The text for a message in a randomizer save, encoded for the US text
// engine, or 0 to use the game's own text.
int VtText_ForMessage(const VtResult *r, int msg, uint8_t *out, int out_size) {
  if (msg < 0 || msg >= kVtNumDialogue)
    return 0;
  for (int i = 0; i < kVtNumSeedTexts; i++)
    if (r->seed_text_msg[i] == msg)
      return VtText_Encode(r->seed_text[i], true, out, out_size);
  if (!kVtDialogue[msg].text)
    return 0;
  return VtText_Encode(kVtDialogue[msg].text, kVtDialogue[msg].pause, out, out_size);
}
