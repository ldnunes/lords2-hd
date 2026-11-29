# The darker look of the seasonal Town Center ([Display] DarkTownCenter): brightness and contrast changes to the
# seasonal art of AllYourBases and CaptainRoberts. Nothing is repainted: every pixel keeps its place, its transparency
# and its frame's 1x copy, and only its colour changes. The strengths come from a darkened reference picture, which is
# of the SPRING Town Center, and from the original game's own frames (the numbers are by each setting below).
#
# It reads the shipped seasonal files from lords2hd.pak and writes, into the out folder, only the files that change:
#   vill_<season>_dark.bin      the picture: its castle
#   villani2_<season>_dark.bin  the overlays and animations that show a piece of that castle (the woods, frame 41, and
#                               the tent, frames 15 to 24). The same place in the picture gets the same change in every
#                               frame, so a frame's copy of the picture still matches it, and nothing jumps as it plays.
#   misc_cty_seasonal_dark.bin  the peasants (the figures below). Its other pictures (the side panel's slider and so on)
#                               are copied as they are.
# The patch uses <file>_dark.bin in place of the seasonal <file>.bin when DarkTownCenter and Seasons are both on
# (sprite_set_bind in hd\lords2hd.c). Put the files in lords2hd\sprites, or pack them with tools\make_pak.ps1.
#
# usage: python -I tools\town_dark.py <lords2hd.pak> <out folder> [-smiths] [-castle <0..1.5>] [-people <0..2>]
#   -smiths   the smiths too (darkened in the reference picture only as a test: off unless asked for)
#   -castle, -people   how much of the change: 1 (the default) = as below, 0 = none
# Needs Python with numpy, scipy and Pillow.
import os, struct, sys
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

SEASONS = ('spring', 'summer', 'autumn', 'winter')

# The castle: out = C * (in - 128) + 128 + B, the same for red, green and blue. In the reference picture the castle's
# pixels follow 40>7, 60>18, 80>33, 100>50, 120>66, 140>82, 160>98, 180>114, 200>131 (the open, unedited places checked match
# the shipped art to about 0.2%, so the picture's own colours are right). The castle's mean brightness goes from 117 to 65.
# Each season's B brings its castle to the same brightness: the art's castles differ a little (spring 117, summer 107,
# autumn 110, winter 119, 105 without its snow).
CASTLE_C = 0.815
CASTLE_B = {'spring': -56, 'summer': -46, 'autumn': -49, 'winter': -46}
# Winter: the snow on the battlements and roofs keeps this share of its brightness, or it would be grey beside the
# white snow on the ground.
SNOW = 0.92

# The people, by the game's own job table (0x4d6808: the first frame of each job's pair; the second is the selected
# one, and both get the same change, so a figure doesn't change colour when it's picked). Measured over each frame's
# own pixels, mean brightness in the original / in the seasonal art: axe 73 / 82 and 82 / 90, dairy 105 / 118 and
# 96 / 110, reclaim 77 / 85 and 84 / 96: about 10% too light. The idle peasants are already darker than the
# original (63 against 82, 69 against 75): they get a smaller change.
# (frames, contrast, brightness): out = contrast * (in - 128) + 128 + brightness, and no pixel gets lighter, so whites stay.
PEOPLE = (
    ((19, 20), 1.08, -5),       # woodcutters (axe)
    ((7, 8), 1.08, -9),         # dairy (its whites don't change)
    ((9, 10), 1.08, -5),        # reclaiming land
    ((1, 2), 1.04, -1),         # idle (also surplus workers at any job)
)
SMITHS = ((21, 22), 1.0, -31)   # in the reference picture: 96 down to 61 (the original: 61)

def curve(x, c, b, k=1.0):
    """brightness and contrast that never turn dark detail solid black or make a pixel lighter; k: how much of it"""
    T = 24.0
    y = c * (x - 128.0) + 128.0 + b
    y = np.where(y < T, T * np.exp((np.minimum(y, T) - T) / T), y)   # eases off towards black
    return x + k * (np.minimum(y, x) - x)

def read_pak(pak):
    with open(pak, 'rb') as f:
        _, n, idx, _ = struct.unpack('<4I', f.read(16))
        f.seek(idx)
        out = {}
        for _ in range(n):
            r = f.read(56)
            out[r[:48].split(b'\0')[0].decode()] = struct.unpack('<II', r[48:])
    def get(name):
        off, size = out['sprites/%s.bin' % name]
        with open(pak, 'rb') as f:
            f.seek(off)
            return bytearray(f.read(size))
    return get

def frame(b, i):
    """frame i's 1x indices and a view of its 2x pixels (B, G, R, 0) in b, or None"""
    n = struct.unpack_from('<I', b)[0]
    off = struct.unpack_from('<I', b, 4 + 4 * i)[0] if i < n else 0
    if not off: return None
    w, h = struct.unpack_from('<HH', b, off)
    idx = np.frombuffer(b, np.uint8, w * h, off + 4).reshape(h, w)
    px = np.frombuffer(b, np.uint8, w * h * 16, off + 4 + w * h).reshape(2 * h, 2 * w, 4)
    return idx, px

# The castle's side of the 726x640 picture: the rest of it is never touched, whatever its colours.
CASTLE_SIDE = [(478, 236), (486, 222), (512, 216), (540, 228), (612, 230), (628, 190), (690, 180), (703, 180), (703, 617),
    (676, 617), (640, 600), (556, 590), (510, 586), (498, 560), (484, 490), (462, 480), (462, 440), (474, 425), (474, 398),
    (456, 388), (454, 350), (470, 300)]

def castle_mask(get):
    """how much of the castle's change each 2x pixel gets: 1 on its stone, 0 on the grass and earth round it. One mask for
    all the seasons, as their castles stand on the same pixels (winter's snow on the ground looks like stone)."""
    def ground(season):
        a = frame(get('vill_' + season), 0)[1][..., 2::-1].astype(float)
        r, g, b = (ndimage.gaussian_filter(a[..., c], 1.0) for c in range(3))
        grass = (g > r * 1.06) & (g > b * 1.25)
        earth = ((r - b) / np.maximum(r, 1) > 0.42) & (r > 60)
        return grass | earth
    sp, su, au = ground('spring'), ground('summer'), ground('autumn')
    soil = (sp & su) | ((sp | su) & au)
    side = Image.new('1', (726, 640))
    ImageDraw.Draw(side).polygon(CASTLE_SIDE, fill=1)
    stone = ndimage.binary_opening(np.asarray(side) & ~soil)
    def big(m, least):   # only m's pieces of more than `least` pixels
        lab, n = ndimage.label(m)
        return np.isin(lab, 1 + np.flatnonzero(ndimage.sum(m, lab, range(1, n + 1)) > least)) if n else m
    stone = big(stone, 250)
    holes = ndimage.binary_fill_holes(stone) & ~stone
    stone |= holes & ~big(holes, 219)   # (the moss and specks on the walls; the yard inside them stays)
    return ndimage.gaussian_filter(stone.astype(float), 0.6)   # a soft edge of about a pixel

def snow(a):
    """how much of each pixel is snow: bright, and bluish or grey, not the battlements' beige stone"""
    lum = a[..., 0] * 0.299 + a[..., 1] * 0.587 + a[..., 2] * 0.114
    light = np.clip((lum - 150) / 50, 0, 1)
    cold = np.clip((24 - (a[..., 0] - a[..., 2])) / 16, 0, 1)
    return light * cold

def darken_castle(px, mask, season, k):
    a = px[..., 2::-1].astype(float)
    y = curve(a, CASTLE_C, CASTLE_B[season])
    if season == 'winter' and SNOW:
        s = snow(a)[..., None]
        y = y * (1 - s) + np.maximum(y, a * SNOW) * s
    y = a + (y - a) * (mask * k)[..., None]
    px[..., 2::-1] = np.clip(np.rint(y), 0, 255).astype(np.uint8)

def darken_people(b, frames, c, bright, k):
    for f in frames:
        idx, px = frame(b, f)
        m = np.kron(idx != 0, np.ones((2, 2))).astype(bool)   # (only the figure: never its transparent part)
        a = px[..., 2::-1].astype(float)
        a[m] = np.clip(np.rint(curve(a[m], c, bright, k)), 0, 255)
        px[..., 2::-1] = a.astype(np.uint8)

def build(get, smiths=False, castle=1.0, people=1.0):
    """{file name: its bytes}"""
    out = {}
    mask = castle_mask(get)
    for s in SEASONS:
        b = get('vill_' + s)
        darken_castle(frame(b, 0)[1], mask, s, castle)
        out['vill_%s_dark' % s] = b
        b = get('villani2_' + s)
        # the place in the picture each frame's copy of it comes from, so its stone gets the change (the game draws the
        # woods, 41, one game pixel higher, at (216, 458), with the art's small step there in both looks)
        for f, (x, y) in [(41, (216, 460))] + [(f, (604, 586)) for f in range(15, 25)]:
            px = frame(b, f)[1]
            m = mask[y:y + px.shape[0], x:x + px.shape[1]]
            m = np.pad(m, ((0, px.shape[0] - m.shape[0]), (0, px.shape[1] - m.shape[1])))
            darken_castle(px, m, s, castle)
        out['villani2_%s_dark' % s] = b
    b = get('misc_cty_seasonal')
    for frames, c, bright in PEOPLE + ((SMITHS,) if smiths else ()):
        darken_people(b, frames, c, bright, people)
    out['misc_cty_seasonal_dark'] = b
    return out

def main():
    args, opt = [], {}
    it = iter(sys.argv[1:])
    for a in it:
        if a == '-smiths': opt['smiths'] = True
        elif a in ('-castle', '-people'): opt[a[1:]] = float(next(it))
        else: args.append(a)
    if len(args) != 2:
        sys.exit(__doc__ or 'usage: town_dark.py <lords2hd.pak> <out folder> [-smiths] [-castle 1] [-people 1]')
    os.makedirs(args[1], exist_ok=True)
    total = 0
    for name, b in build(read_pak(args[0]), **opt).items():
        with open(os.path.join(args[1], name + '.bin'), 'wb') as f: f.write(b)
        total += len(b)
        print('%s.bin: %d bytes' % (name, len(b)))
    print('%.1f MB in all' % (total / 1e6))

if __name__ == '__main__': main()
