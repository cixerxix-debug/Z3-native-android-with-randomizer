#!/usr/bin/env python3
"""Draws the launcher icon. usage (from app/src/main): make_icon.py <preview dir> res ic_launcher-playstore.png"""
from PIL import Image, ImageDraw
import sys, os
K=(28,16,8); W=(146,88,42); w=(186,124,62); d=(98,58,28)
G=(236,180,20); g=(255,228,110); o=(168,108,8); S_=(255,255,255); s=(255,236,140)
N=32
art = Image.new('RGBA', (N, N), (0,0,0,0))
px = art.load()
def put(x, y, c):
  if 0 <= x < N and 0 <= y < N: px[x, y] = c + (255,)
def rect(x0, y0, x1, y1, c):
  for y in range(y0, y1 + 1):
    for x in range(x0, x1 + 1): put(x, y, c)
# chest silhouette (outline then fill)
L, R = 4, 27
rows = {7: (7, 24), 8: (5, 26)}
for y in range(7, 29):
  x0, x1 = rows.get(y, (L, R))
  rect(x0 - 1, y - 1, x1 + 1, y + 1, K)
for y in range(7, 29):
  x0, x1 = rows.get(y, (L, R))
  rect(x0, y, x1, y, W)
# lid highlight, body shadow
rect(7, 7, 24, 7, w); rect(5, 8, 26, 9, w)
rect(4, 25, 27, 28, d)
# lid/body seam
rect(4, 15, 27, 15, K)
rect(4, 16, 27, 17, G); rect(4, 16, 27, 16, g); rect(4, 17, 27, 17, G)
rect(4, 14, 27, 14, d)
# vertical gold bands
for bx in (7, 23):
  for y in range(7 if bx else 7, 29):
    x0, x1 = rows.get(y, (L, R))
    if x0 <= bx and bx + 1 <= x1:
      put(bx, y, g); put(bx + 1, y, G); put(bx + 2, y, o)
rect(4, 15, 27, 15, K)
# lock plate with a question mark
rect(11, 11, 20, 22, K)
rect(12, 12, 19, 21, G)
rect(12, 12, 19, 12, g); rect(12, 12, 12, 21, g)
rect(19, 13, 19, 21, o); rect(13, 21, 19, 21, o)
Q = [".KKK.", "K...K", "....K", "...K.", "..K..", ".....", "..K.."]
for j, row in enumerate(Q):
  for i, ch in enumerate(row):
    if ch == 'K': put(14 + i, 13 + j, K)
# sparkles
def star(cx, cy, r):
  put(cx, cy, S_)
  for k in range(1, r + 1):
    c = S_ if k < r else s
    put(cx + k, cy, c); put(cx - k, cy, c); put(cx, cy + k, c); put(cx, cy - k, c)
star(27, 3, 2); star(3, 4, 1); star(29, 10, 1)
art.save(sys.argv[1] + '/art32.png')

BG_TOP, BG_BOT = (30, 48, 96), (12, 18, 44)
def background(size, radius_frac):
  im = Image.new('RGBA', (size, size), (0,0,0,0))
  grad = Image.new('RGBA', (size, size))
  gp = grad.load()
  for y in range(size):
    t = y / max(1, size - 1)
    c = tuple(int(BG_TOP[i] * (1 - t) + BG_BOT[i] * t) for i in range(3)) + (255,)
    for x in range(size): gp[x, y] = c
  mask = Image.new('L', (size, size), 0)
  md = ImageDraw.Draw(mask)
  if radius_frac >= 0.5: md.ellipse((0, 0, size - 1, size - 1), fill=255)
  else: md.rounded_rectangle((0, 0, size - 1, size - 1), int(size * radius_frac), fill=255)
  im.paste(grad, (0, 0), mask)
  return im
def place(im, frac):
  size = im.size[0]
  n = max(1, int(size * frac) // N)  # integer scale keeps pixels crisp
  a = art.resize((N * n, N * n), Image.NEAREST)
  im.alpha_composite(a, ((size - N * n) // 2, (size - N * n) // 2))
  return im

res = sys.argv[2]
for dens, base in [('mdpi', 48), ('hdpi', 72), ('xhdpi', 96), ('xxhdpi', 144), ('xxxhdpi', 192)]:
  place(background(base, 0.18), 0.9).save(f'{res}/mipmap-{dens}/ic_launcher.png')
  place(background(base, 0.5), 0.8).save(f'{res}/mipmap-{dens}/ic_launcher_round.png')
  fg = Image.new('RGBA', (base * 9 // 4, base * 9 // 4), (0,0,0,0))  # 108dp
  place(fg, 0.6).save(f'{res}/mipmap-{dens}/ic_launcher_foreground.png')
place(background(512, 0.18), 0.9).save(sys.argv[3])
place(background(512, 0.18), 0.9).save(sys.argv[1] + '/preview512.png')
