"""dmicons.py: classes.bmp (16 icons of 16x16, 16 colours, white background, in the order of
dm.h's classes) and dmcpl.ico. Our own drawings."""
from PIL import Image, ImageDraw
import struct
PAL = [(0,0,0),(128,0,0),(0,128,0),(128,128,0),(0,0,128),(128,0,128),(0,128,128),(128,128,128),
       (192,192,192),(255,0,0),(0,255,0),(255,255,0),(0,0,255),(255,0,255),(0,255,255),(255,255,255)]
K,G,L,W,T,Y,B,N,R,GR,C,P,M = PAL[0],PAL[7],PAL[8],PAL[15],PAL[6],PAL[11],PAL[12],PAL[4],PAL[9],PAL[2],PAL[14],PAL[5],PAL[3]
def new():
    im = Image.new('RGB', (16, 16), W); return im, ImageDraw.Draw(im)
def monitor(d, x, y, w, h, scr=T):
    d.rectangle((x, y, x + w, y + h), fill=L, outline=K)
    d.rectangle((x + 2, y + 2, x + w - 2, y + h - 2), fill=scr, outline=G)
out = []
def icon(f):
    im, d = new(); f(d); out.append(im)
def computer(d):
    monitor(d, 2, 1, 11, 8); d.rectangle((1, 11, 14, 14), fill=L, outline=K); d.line((9, 13, 12, 13), fill=G); d.point((3, 13), fill=GR)
def cd(d):
    d.ellipse((1, 1, 14, 14), fill=L, outline=K); d.pieslice((2, 2, 13, 13), 200, 250, fill=C); d.pieslice((2, 2, 13, 13), 20, 70, fill=Y)
    d.ellipse((5, 5, 10, 10), fill=W, outline=G); d.ellipse((6, 6, 9, 9), fill=W, outline=K)
def disk(d):
    d.rectangle((1, 5, 14, 11), fill=L, outline=K); d.line((2, 6, 13, 6), fill=W); d.line((2, 9, 13, 9), fill=G); d.point((12, 8), fill=GR); d.point((11, 8), fill=GR)
def display(d):
    monitor(d, 1, 1, 13, 10, B); d.rectangle((5, 12, 10, 13), fill=L, outline=K); d.line((3, 14, 12, 14), fill=K); d.line((4, 8, 7, 4), fill=Y); d.line((7, 4, 11, 8), fill=R)
def floppy(d):
    d.rectangle((1, 4, 14, 11), fill=L, outline=K); d.line((3, 8, 12, 8), fill=K); d.rectangle((6, 7, 9, 9), fill=G, outline=K); d.point((3, 10), fill=GR)
def card(d, col):
    d.rectangle((1, 3, 14, 10), fill=GR, outline=K); d.rectangle((3, 5, 6, 8), fill=K); d.rectangle((9, 5, 12, 7), fill=col); d.line((4, 11, 4, 13), fill=M)
    for x in range(4, 13, 2): d.line((x, 11, x, 12), fill=Y)
def fdc(d): card(d, L)
def hdc(d): card(d, G)
def kbd(d):
    d.polygon([(1, 5), (14, 5), (15, 11), (0, 11)], fill=L, outline=K)
    for y in (6, 8):
        for x in range(3, 13, 2): d.point((x, y), fill=G); d.point((x + 1, y), fill=W)
    d.line((5, 10, 10, 10), fill=G)
def mouse(d):
    d.line((8, 0, 8, 4), fill=K); d.line((8, 0, 12, 0), fill=K)
    d.rounded_rectangle((4, 4, 12, 14), 3, fill=L, outline=K); d.line((8, 5, 8, 8), fill=K); d.line((5, 8, 11, 8), fill=K)
def net(d):
    card(d, C); d.line((12, 0, 15, 0), fill=K); d.rectangle((13, 5, 15, 8), fill=L, outline=K)
def other(d):
    d.polygon([(8, 0), (15, 7), (8, 14), (1, 7)], fill=Y, outline=K); d.rectangle((6, 3, 9, 4), fill=K); d.rectangle((9, 4, 10, 6), fill=K); d.rectangle((7, 7, 8, 8), fill=K); d.rectangle((7, 10, 8, 11), fill=K)
def port(d):
    d.polygon([(1, 5), (14, 5), (12, 11), (3, 11)], fill=L, outline=K)
    for x in range(4, 13, 2): d.point((x, 7), fill=K)
    for x in range(5, 12, 2): d.point((x, 9), fill=K)
def sound(d):
    d.polygon([(2, 6), (5, 6), (9, 2), (9, 13), (5, 9), (2, 9)], fill=Y, outline=K); d.arc((8, 4, 13, 11), -60, 60, fill=B); d.arc((8, 2, 15, 13), -60, 60, fill=B)
def system(d):
    monitor(d, 1, 1, 9, 7); d.ellipse((6, 6, 14, 14), fill=G, outline=K); d.ellipse((9, 9, 11, 11), fill=W, outline=K)
    for p in ((10, 5), (10, 15), (5, 10), (15, 10)): d.point(p, fill=K)
def usb(d):
    d.line((8, 2, 8, 13), fill=K); d.polygon([(8, 0), (10, 3), (6, 3)], fill=K); d.ellipse((6, 12, 10, 15), fill=K)
    d.line((8, 10, 4, 7), fill=K); d.ellipse((2, 5, 5, 8), fill=K); d.line((8, 8, 12, 5), fill=K); d.rectangle((11, 3, 14, 5), fill=K)
def hid(d):
    d.rounded_rectangle((1, 5, 14, 12), 3, fill=L, outline=K); d.line((3, 8, 6, 8), fill=K); d.line((4, 7, 4, 10), fill=K); d.ellipse((10, 7, 12, 9), fill=R)
for f in (computer, cd, disk, display, floppy, fdc, hdc, kbd, mouse, net, other, port, sound, system, usb, hid): icon(f)

def idx(im):
    p = {c: i for i, c in enumerate(PAL)}
    def near(c): return p.get(c) if c in p else min(range(16), key=lambda i: sum((a - b) ** 2 for a, b in zip(PAL[i], c)))
    return [[near(im.getpixel((x, y))) for x in range(im.width)] for y in range(im.height)]
def dib4(rows):
    w = len(rows[0]); b = b''
    for r in reversed(rows):
        line = bytes((r[x] << 4) | (r[x + 1] if x + 1 < w else 0) for x in range(0, w, 2))
        b += line + b'\0' * (-len(line) % 4)
    return b
pal = b''.join(bytes((c[2], c[1], c[0], 0)) for c in PAL)
strip = Image.new('RGB', (16 * len(out), 16), W)
for i, im in enumerate(out): strip.paste(im, (16 * i, 0))
bits = dib4(idx(strip))
hdr = struct.pack('<IiiHHIIiiII', 40, strip.width, 16, 1, 4, 0, len(bits), 0, 0, 16, 0)
open('classes.bmp', 'wb').write(b'BM' + struct.pack('<IHHI', 14 + 40 + 64 + len(bits), 0, 0, 14 + 40 + 64) + hdr + pal + bits)
# the applet's icon: the computer, 32x32
big = out[0].resize((32, 32), Image.NEAREST)
rows = idx(big)
mask = [[1 if rows[y][x] == 15 else 0 for x in range(32)] for y in range(32)]
# only the outside counts as transparent
from collections import deque
seen = set(); q = deque([(x, y) for x in range(32) for y in (0, 31)] + [(x, y) for y in range(32) for x in (0, 31)])
while q:
    x, y = q.popleft()
    if (x, y) in seen or not (0 <= x < 32 and 0 <= y < 32) or rows[y][x] != 15: continue
    seen.add((x, y)); q.extend([(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)])
andm = b''
for y in range(31, -1, -1):
    v = 0
    for x in range(32): v = (v << 1) | ((x, y) in seen)
    andm += struct.pack('>I', v)
for x, y in seen: rows[y][x] = 0
xor = dib4(rows)
ico = struct.pack('<IiiHHIIiiII', 40, 32, 64, 1, 4, 0, len(xor) + len(andm), 0, 0, 0, 0) + pal + xor + andm
open('dmcpl.ico', 'wb').write(struct.pack('<HHH', 0, 1, 1) + struct.pack('<BBBBHHII', 32, 32, 16, 0, 1, 4, len(ico), 22) + ico)
print('icons', len(out))
