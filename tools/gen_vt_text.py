#!/usr/bin/env python3
"""Generates rando_vt_text_data.c: the alttpr.com dialogue (Text.php en()
table, removeUnwanted() and the per-seed string pools in strings/*.txt) as
markup strings for rando_vt_text.c, which encodes them for the US text engine.

Usage: gen_vt_text.py <alttpr-vt dir> <vanilla dialogue dump> <out.c>

The vanilla dump is "<index> <text>" per line, as printed by decoding the US
ROM's dialogue with zelda3's assets/text_compression.py
(decode_strings_generic). It is only used to check the alignment and to keep
messages whose choice structure the game code depends on.

Text.php entry N is zelda3 dialogue index N + 1 for the first ten entries and
N + 3 after that (zelda3 has an empty entry 0 and two "Selchg" cursor strings
at 11/12 that Text.php leaves out). Entries past the vanilla count are
alttpr's own additions, used only by its ASM.
"""
import re
import sys

root, vanilla_path, out_path = sys.argv[1:4]

# ---------------------------------------------------------------------------
# PHP parsing (just enough for Text.php's en() table)


def php_string(s, i):
  """Parses a "..." literal at s[i]. Returns (value, end index)."""
  assert s[i] == '"'
  i += 1
  out = []
  while s[i] != '"':
    c = s[i]
    if c == '\\':
      n = s[i + 1]
      out.append({'n': '\n', '"': '"', '\\': '\\', 't': '\t', '$': '$'}.get(n, '\\' + n))
      i += 2
    else:
      out.append(c)
      i += 1
  return ''.join(out), i + 1


def skip_ws(s, i):
  while True:
    while i < len(s) and s[i] in ' \t\r\n':
      i += 1
    if s.startswith('//', i):
      i = s.index('\n', i)
      continue
    return i


def parse_concat(s, i):
  """Parses "a" . "b" . ... Returns (value, end)."""
  parts = []
  while True:
    i = skip_ws(s, i)
    v, i = php_string(s, i)
    parts.append(v)
    i = skip_ws(s, i)
    if s[i] != '.':
      return ''.join(parts), i
    i += 1


def parse_table(php, func):
  start = php.index('public function %s()' % func)
  i = php.index('return [', start) + len('return [')
  entries = []
  while True:
    i = skip_ws(php, i)
    if php[i] == ']':
      return entries
    m = re.compile(r"'([a-z0-9_]+)'\s*=>\s*").match(php, i)
    assert m, php[i:i + 80]
    key = m.group(1)
    i = m.end()
    if php[i] == '[':
      j = php.index(']', i)
      raw = [int(x, 16) for x in re.findall(r'0x[0-9A-Fa-f]+', php[i:j])]
      entries.append((key, None, raw))  # raw bytes in the 'pause' slot
      i = j + 1
    else:
      call = '$converter->convertDialogCompressed('
      assert php.startswith(call, i), php[i:i + 80]
      text, i = parse_concat(php, i + len(call))
      args = []
      i = skip_ws(php, i)
      while php[i] == ',':
        i = skip_ws(php, i + 1)
        m = re.compile(r'(true|false|\d+)').match(php, i)
        args.append(m.group(1))
        i = skip_ws(php, m.end())
      assert php[i] == ')', php[i:i + 40]
      i += 1
      pause = not (args and args[0] == 'false')
      entries.append((key, text, pause))
    i = skip_ws(php, i)
    if php[i] == ',':
      i += 1


def parse_list(php, func, var):
  start = php.index('public function %s()' % func)
  i = php.index(var + ' = [', start)
  j = php.index('];', i)
  body = re.sub(r'//[^\n]*', '', php[i:j])
  return re.findall(r"'([a-z0-9_]+)'", body)


text_php = open(root + '/app/Text.php', encoding='utf-8').read()
table = parse_table(text_php, 'en')
removed = parse_list(text_php, 'removeUnwanted', '$messages_to_zero')

vanilla = {}
for line in open(vanilla_path, encoding='utf-8'):
  line = line.rstrip('\n')
  n, _, s = line.partition(' ')
  vanilla[int(n)] = s
kNumVanilla = len(vanilla)


def msg_index(i):
  # set_cursor .. choice_2_2 are zelda3 1..10; zelda3 11/12 (Selchg) have no
  # Text.php entry; from uncle_leaving_text on it's + 3.
  return i + 1 if i < 10 else i + 3


if __name__ == '__main__' and '--align' in sys.argv:
  for i, (key, text, _) in enumerate(table):
    m = msg_index(i)
    v = vanilla.get(m, '<none>')
    t = text if text is not None else '<raw>'
    print('%3d %-45s | %-60s | %s' % (m, key, t.replace('\n', '/')[:60], v[:70]))
  sys.exit(0)

# ---------------------------------------------------------------------------
# Which text to use for each vanilla message

# Rom.php's constructor calls removeUnwanted(): these show no text box at all.
# Randomizer::setTexts() picks these per seed (rando_vt_text.c).
kSeedTexts = ['uncle_leaving_text', 'sahasrahla_bring_courage', 'bomb_shop',
              'blind_by_the_light', 'kakariko_tavern_fisherman', 'ganon_fall_in',
              'end_triforce', 'mastersword_pedestal_translated',
              'tablet_ether_book', 'tablet_bombos_book', 'sign_north_of_links_house']
kPools = [('uncle', 'strings/uncle.txt'), ('tavern_man', 'strings/tavern_man.txt'),
          ('blind', 'strings/blind.txt'), ('ganon_1', 'strings/ganon_1.txt'),
          ('triforce', 'strings/triforce.txt')]

# Special characters -> one byte each, decoded by rando_vt_text.c.
kSpecial = {'≥': 0x80, '…': 0x81, '↑': 0x82, '↓': 0x83, '→': 0x84, '←': 0x85,
            '¼': 0x86, '½': 0x87, '¾': 0x88, '♥': 0x89,
            'ᚋ': 0x8A, 'ᚌ': 0x8B, 'ᚍ': 0x8C, 'ᚎ': 0x8D}
kSame = {'’': "'", '～': '~'}


def to_c_bytes(text):
  """Maps the text to the byte string rando_vt_text.c reads, or None if it
  has characters the US font doesn't have (Japanese)."""
  out = []
  for ch in text:
    ch = kSame.get(ch, ch)
    if ch in kSpecial:
      out.append(kSpecial[ch])
    elif ord(ch) < 0x80:
      out.append(ord(ch))
    else:
      return None
  return bytes(out)


def choice_sig(vanilla_text):
  return sorted(re.findall(r'\[(Choose|Choose2|Choose3|Selchg|Item)\]', vanilla_text))


kChoiceCmd = {'{CHOICE}': 'Choose', '{CHOICE2}': 'Choose3', '{CHOICE3}': 'Choose2',
              '{ITEMSELECT}': 'Item', '{SELCHG}': 'Selchg'}


def markup_sig(text):
  if text.strip() == '{NOTEXT}':
    return []
  return sorted(kChoiceCmd[c] for c in re.findall(r'\{(?:CHOICE[23]?|ITEMSELECT|SELCHG)\}', text))


final = {}   # msg -> (text bytes, pause)
kept = []
for idx, (key, text, pause) in enumerate(table):
  m = msg_index(idx)
  if m >= kNumVanilla:
    continue
  if text is None:
    continue  # cursor strings: the US ones go with the US option layout
  want = choice_sig(vanilla[m])
  # alttpr hides the bottle vendor (it sells without asking), and its unused
  # text has the options but no {CHOICE}. Keep the question.
  if want == ['Choose'] and '≥' in text and not markup_sig(text):
    text += '\n{CHOICE}'
  # The pond's bombs/arrows question uses the Selchg cursor in the US game.
  if want == ['Selchg'] and markup_sig(text) == ['Choose']:
    text = text.replace('{CHOICE}', '{SELCHG}')
  cand = []
  if key in removed:
    cand.append(('{NOTEXT}', False))
  cand.append((text, pause))
  for t, p in cand:
    b = to_c_bytes(t)
    if b is None:
      kept.append((m, key, 'characters not in the US font'))
      break
    if markup_sig(t) != want:
      continue  # the game code reads a choice this text doesn't offer
    final[m] = (b, p)
    break
  else:
    kept.append((m, key, 'choice differs: %s vs %s' % (want, markup_sig(text))))


def get_text_array(path):
  s = open(root + '/' + path, encoding='utf-8').read().replace('\r\n', '\n')
  s = re.sub(r'^-\n', '', s)
  return [x for x in s.split('\n-\n') if x]


def c_str(b):
  out, prev_hex = ['"'], False
  for c in b:
    ch = chr(c)
    if c >= 0x80 or (c < 0x20 and c != 0x0a):
      out.append('\\x%02x' % c)
      prev_hex = True
      continue
    if prev_hex and ch in '0123456789abcdefABCDEF':
      out.append('""')
    prev_hex = False
    out.append({'\n': '\\n', '"': '\\"', '\\': '\\\\'}.get(ch, ch))
  out.append('"')
  return ''.join(out)


def item_texts(path, func):
  """Location's getItemText()/getItemPedestalText(): raw item name -> text,
  in switch order, plus the per-class and default texts."""
  php = open(root + '/' + path, encoding='utf-8').read()
  i = php.index('private function %s()' % func)
  body = php[i:php.index('\n    }\n', i)]
  names, by_name, by_class, default = [], {}, {}, None
  for m in re.finditer(r"case '(\w+)':|case Item\\(\w+)::class:|(default):|return (\"(?:[^\"\\]|\\.)*\")", body):
    if m.group(1) or m.group(2) or m.group(3):
      names.append(m.group(1) or ('class:' + m.group(2) if m.group(2) else 'default'))
      continue
    text, _ = php_string(m.group(4), 0)
    for n in names:
      if n == 'default':
        default = text
      elif n.startswith('class:'):
        by_class[n[6:]] = text
      elif n not in by_name:
        by_name[n] = text
    names = []
  return by_name, by_class, default


key_msg = {key: msg_index(i) for i, (key, _, _) in enumerate(table)}
with open(out_path, 'w', encoding='utf-8') as f:
  f.write('// Generated by tools/gen_vt_text.py from alttp_vt_randomizer (MIT):\n')
  f.write('// app/Text.php en() + removeUnwanted() and strings/*.txt. Do not edit.\n')
  f.write('#include "rando_vt_text.h"\n\n')
  f.write('const VtDialogue kVtDialogue[kVtNumDialogue] = {\n')
  for m in sorted(final):
    b, p = final[m]
    f.write('  [%d] = {%s, %d},\n' % (m, c_str(b), 1 if p else 0))
  f.write('};\n\n')
  for k in kSeedTexts:
    f.write('const uint16_t kVtMsg_%s = %d;\n' % (k, key_msg[k]))
  f.write('\n')
  for name, path in kPools:
    items = [to_c_bytes(t) for t in get_text_array(path)]
    items = [b for b in items if b is not None]
    f.write('const char *const kVtPool_%s[] = {\n' % name)
    for b in items:
      f.write('  %s,\n' % c_str(b))
    f.write('};\nconst int kVtPoolSize_%s = %d;\n\n' % (name, len(items)))

  ped, ped_class, ped_default = item_texts('app/Location/Pedestal.php', 'getItemPedestalText')
  tab, tab_class, tab_default = item_texts('app/Location/Drop/Bombos.php', 'getItemText')
  eth = item_texts('app/Location/Drop/Ether.php', 'getItemText')
  assert eth == (tab, tab_class, tab_default), 'Ether and Bombos tablet texts differ'
  assert sorted(ped) == sorted(tab)
  # No alias in alttpr for this one: it's a ProgressiveBow.
  for t in (ped, tab):
    t.setdefault('ProgressiveBowAlternate', t['ProgressiveBow'])
  f.write('// Location getItemPedestalText() / tablet getItemText(): item -> text.\n')
  f.write('const VtItemText kVtItemTexts[] = {\n')
  for n in ped:
    f.write('  {"%s", %s, %s},\n' % (n, c_str(to_c_bytes(ped[n])), c_str(to_c_bytes(tab[n]))))
  f.write('};\nconst int kVtNumItemTexts = %d;\n' % len(ped))
  for cls, flag in (('Key', 'IC_KEY'), ('BigKey', 'IC_BIGKEY'), ('Map', 'IC_MAP'), ('Compass', 'IC_COMPASS')):
    assert ped_class[cls] == tab_class[cls]
    f.write('const char kVtItemText_%s[] = %s;\n' % (cls, c_str(to_c_bytes(ped_class[cls]))))
  f.write('const char kVtItemText_Default[] = %s;\n' % c_str(to_c_bytes(ped_default)))
  assert ped_default == tab_default

print('%d messages replaced, %d kept:' % (len(final), len(kept)))
for m, key, why in kept:
  print('  %3d %-40s %s' % (m, key, why))
