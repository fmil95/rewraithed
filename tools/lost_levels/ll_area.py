"""Lost Levels (the Soul Reaver 1-2 Remastered's bonus areas) for the port:
an area's units, with their textures as the PSX lays them out. Work in
progress: the area geometry and textures load (the Undercity, through the
mods folder); objects' textures, animated textures and sound are not done.

The Remaster's areas take their textures from 256x256 16-bit pages: the
TextureFT3 clut field is the page number (0x1FFF bits; the top bits give the
texture's original depth), u/v are page coordinates and the tpage only marks
the 64-pixel column. The Remaster finds a page through TEXTURES.BIG,
MOVIES.BIG, BONUS.BIG and E3.BIG, in that order (see page()).

The PSX game has one 512x256 VRAM block for an area's textures (x 512, y 0),
loaded from the .crm of the unit Raziel is in, and draws the units seen
through its doorways with it: a unit's .crm holds its neighbours' textures
too, where their own entries point. So all the units of an area share one
layout, in which two textures may share room only if no unit needs both.

Here the regions the entries use are cut out of the pages (identical
pictures kept once), encoded as 4-bit or 8-bit textures with colour tables,
and placed in that shared layout; each unit's .drm points its entries there
and its .crm holds what it and its neighbours use. The Lost Levels' textures
have more colours than the PSX's, and a unit's don't always fit its block:
then its largest ones are given fewer colours (256, then 16) until they do.

usage: ll_area.py <Remaster dir "1"> <out dir> <header.crm or -> <unit.PCM>...
  LL_DEMAND=1: only print the units that need the most room
  LL_MARK8=1:  test: 8-bit colour tables magenta
"""
import os
import struct
import sys

ROOT, OUT_DIR, HEADER_FROM = sys.argv[1:4]
SOURCES = sys.argv[4:]
HEADER = open(HEADER_FROM, 'rb').read(36) if HEADER_FROM != '-' else bytes(36)

BLOCK_W, BLOCK_H = 512, 256
# As the Remaster finds a page: through these files in this order, each
# header's page count (16 bits at +2); past a file, the number drops by its
# count less 2 (a later file's first two pages are never used)
PAGE_FILES = ['TEXTURES.BIG', 'MOVIES.BIG', 'BONUS.BIG', 'E3.BIG']
_pages = {}


def page(n):
    if n not in _pages:
        i = n
        for name in PAGE_FILES:
            path = os.path.join(ROOT, name)
            with open(path, 'rb') as f:
                count = struct.unpack('<H', f.read(4)[2:4])[0]
                if i < count:
                    f.seek(4096 + i * 131072)
                    px = struct.unpack('<65536H', f.read(131072))
                    _pages[n] = [px[y * 256:(y + 1) * 256] for y in range(256)]
                    break
            i -= count - 2
        else:
            raise ValueError('page %d is past the .BIG files' % n)
    return _pages[n]


# --- units, their entries and neighbours
units = {}
for src in SOURCES:
    data = bytearray(open(src, 'rb').read())
    n = struct.unpack_from('<I', data, 0)[0]
    body = ((n + 512) // 512) * 512 * 4
    name = os.path.splitext(os.path.basename(src))[0].lower()

    def u32(off, data=data, body=body):
        return struct.unpack_from('<I', data, body + off)[0]

    terrain = u32(0)
    su = u32(terrain + 0x30)
    count = struct.unpack_from('<i', data, body + su)[0]
    neighbours = set()
    for i in range(count):
        raw = bytes(data[body + su + 4 + i * 0x5C:body + su + 4 + i * 0x5C + 16])     # StreamUnitPortal: 0x5C bytes
        neighbours.add(raw.split(b'\0')[0].decode(errors='replace').split(',')[0].lower())
    entries = []
    tex_start, tex_end = u32(terrain + 0x34), u32(terrain + 0x38)
    for off in range(tex_start, tex_end, 12):
        u0, v0, clut, u1, v1, tpage, u2, v2, attr = struct.unpack_from('<BBHBBHBBH', data, body + off)
        us, vs = (u0, u1, u2), (v0, v1, v2)
        entries.append({'off': off, 'page': clut & 0x1FFF, 'tpage': tpage, 'us': us, 'vs': vs,
                        'box': [min(us), min(vs), max(us), max(vs)]})
    units[name] = {'name': name, 'data': data, 'body': body, 'terrain': terrain, 'ani': u32(terrain + 0x28),
                   'neighbours': neighbours, 'entries': entries}
for u in units.values():
    u['neighbours'] = {n for n in u['neighbours'] if n in units and n != u['name']}

# --- regions per unit: overlapping boxes on one page merged
by_content = {}
regions = []
for u in units.values():
    local = []
    for e in u['entries']:
        b = list(e['box'])
        members = [e]
        merged = True
        while merged:
            merged = False
            for r in local:
                if r['page'] == e['page'] and not (b[2] < r['box'][0] or r['box'][2] < b[0] or b[3] < r['box'][1] or r['box'][3] < b[1]):
                    b = [min(b[0], r['box'][0]), min(b[1], r['box'][1]), max(b[2], r['box'][2]), max(b[3], r['box'][3])]
                    members += r['members']
                    local.remove(r)
                    merged = True
                    break
        local.append({'page': e['page'], 'box': b, 'members': members})
    for r in local:
        rows = page(r['page'])
        x0, y0, x1, y1 = r['box']
        pix = tuple(tuple(rows[y][x0:x1 + 1]) for y in range(y0, y1 + 1))
        key = pix
        if key not in by_content:
            cols = sorted({c for row in pix for c in row})
            mode = 0 if len(cols) <= 16 else (1 if len(cols) <= 256 else 2)
            tw, th = x1 - x0 + 1, y1 - y0 + 1
            per = (4, 2, 1)[mode]
            reg = {'pix': pix, 'colours': cols, 'mode': mode, 'tw': tw, 'th': th, 'pw': (tw + per - 1) // per,
                   'members': [], 'users': set()}
            by_content[key] = reg
            regions.append(reg)
        reg = by_content[key]
        for m in r['members']:
            m['region'] = reg
            m['region_box'] = r['box']
        reg['members'] += [(u, m) for m in r['members']]
        reg['users'].add(u['name'])

# which units' .crm must hold a region: its users, and the units that have a
# user as a neighbour (they draw it through a doorway)
neighbour_of = {n: set() for n in units}
for u in units.values():
    for n in u['neighbours']:
        neighbour_of[n].add(u['name'])
for r in regions:
    r['blocks'] = set(r['users'])
    for user in r['users']:
        r['blocks'] |= neighbour_of[user]

if os.environ.get('LL_DEMAND'):
    for n in sorted(units, key=lambda n: -sum(r['pw'] * r['th'] for r in regions if n in r['blocks']))[:8]:
        rs = [r for r in regions if n in r['blocks']]
        own = [r for r in rs if n in r['users']]
        print('%-9s needs %6d pixels in %3d regions (own %6d in %3d; 8-bit %d, 16-bit %d), neighbours %s' % (n, sum(r['pw'] * r['th'] for r in rs), len(rs), sum(r['pw'] * r['th'] for r in own), len(own), sum(1 for r in rs if r['mode'] == 1), sum(1 for r in rs if r['mode'] == 2), ' '.join(sorted(units[n]['neighbours']))))
    raise SystemExit(0)

# --- placement: per unit, a row bitmask of what its .crm already holds
class NoRoom(Exception):
    def __init__(self, unit, what):
        Exception.__init__(self, what)
        self.unit = unit


def fits(blocks, x, y, w, h):
    mask = ((1 << w) - 1) << x
    for n in blocks:
        rows = occupied[n]
        for yy in range(y, y + h):
            if rows[yy] & mask:
                return False
    return True


def take(blocks, x, y, w, h):
    mask = ((1 << w) - 1) << x
    for n in blocks:
        rows = occupied[n]
        for yy in range(y, y + h):
            rows[yy] |= mask


def texture_xs(w, span=64):
    # a tpage's u spans 256 texels from a 64-pixel boundary: a 4-bit region
    # stays within 64 pixels of one, an 8-bit one within 128, a 16-bit one
    # within 256
    for x in range(0, BLOCK_W - w + 1, 4):
        if (x % 64) + w <= span:
            yield x


def fullness(n):
    return sum(bin(row).count('1') for row in occupied[n])


def layout():
    """Places every region and colour table; NoRoom names the unit whose
    block ran out."""
    global occupied, tables, dropped
    occupied = {n: [0] * BLOCK_H for n in units}
    for r in regions:
        r['blocks'] = set(r['users'])
        for user in r['users']:
            r['blocks'] |= neighbour_of[user]

    # A unit's own textures must be in its block; its neighbours' go in where
    # there is room (where there isn't, the unit shows those through a
    # doorway wrong until Raziel walks in and the neighbour's own .crm is
    # loaded). A place free in every block that wants the texture comes first.
    dropped = 0
    for r in sorted(regions, key=lambda r: (-len(r['users']), -(r['pw'] * r['th']))):
        span = (64, 128, 256)[r['mode']]
        if r['pw'] > span:
            raise SystemExit('a region is too wide (%d pixels)' % r['pw'])
        at = None
        for group in (r['blocks'], r['users']):
            for y in range(0, BLOCK_H - r['th'] + 1):
                for x in texture_xs(r['pw'], span):
                    if fits(group, x, y, r['pw'], r['th']):
                        at = (x, y)
                        break
                if at:
                    break
            if at:
                break
        if at is None:
            worst = max(r['users'], key=fullness)
            raise NoRoom(worst, 'no room for a %dx%d texture (unit %s is %d%% full)' % (
                r['pw'], r['th'], worst, 100 * fullness(worst) // (BLOCK_W * BLOCK_H)))
        x, y = at
        take(r['users'], x, y, r['pw'], r['th'])
        r['at'] = at
    # then the neighbours' blocks, where the place is still free
    for r in sorted(regions, key=lambda r: -(r['pw'] * r['th'])):
        x, y = r['at']
        keep = set(r['users'])
        for n in sorted(r['blocks'] - r['users']):
            if fits([n], x, y, r['pw'], r['th']):
                take([n], x, y, r['pw'], r['th'])
                keep.add(n)
        dropped += len(r['blocks']) - len(keep)
        r['blocks'] = keep

    # colour tables, shared: a region takes a table whose colours and its own
    # still fit (16 for 4-bit, 256 for 8-bit); 4-bit ones are made first, from
    # the most colours down
    tables = []
    for r in sorted((r for r in regions if r['mode'] < 2), key=lambda r: (r['mode'], -len(r['colours']))):
        cap = 16 if r['mode'] == 0 else 256
        cols = set(r['colours'])
        best = None
        for t in tables:
            if t['mode'] == r['mode'] and len(t['set'] | cols) <= cap:
                if (best is None) or (len(t['set'] | cols) < len(best['set'] | cols)):
                    best = t
        if best is None:
            best = {'mode': r['mode'], 'set': set(), 'users': [], 'blocks': set(), 'own': set()}
            tables.append(best)
        best['set'] |= cols
        best['users'].append(r)
        best['blocks'] |= r['blocks']
        best['own'] |= r['users']
        r['table'] = best
    for t in tables:
        t['colours'] = sorted(t['set'])
    # placed like the textures: in the blocks of the units whose textures use
    # it, then the neighbours' where there's room
    for t in sorted(tables, key=lambda t: (t['mode'], -len(t['own']))):
        length = 16 if t['mode'] == 0 else 256
        xs = range(0, BLOCK_W - length + 1, 16)
        at = None
        for group in (t['blocks'], t['own']):
            for y in range(BLOCK_H - 1, -1, -1):
                for x in xs:
                    if fits(group, x, y, length, 1):
                        at = (x, y)
                        break
                if at:
                    break
            if at:
                break
        if at is None:
            worst = max(t['own'], key=fullness)
            raise NoRoom(worst, 'no room for a colour table (%d tables, unit %s)' % (len(tables), worst))
        x, y = at
        keep = set(t['own'])
        take(keep, x, y, length, 1)
        for n in sorted(t['blocks'] - t['own']):
            if fits([n], x, y, length, 1):
                take([n], x, y, length, 1)
                keep.add(n)
        t['blocks'] = keep
        t['at'] = at
        for r in t['users']:
            r['clut_at'] = at
            # a region's texels show in a block only if its table is there too
            r['blocks'] &= keep | r['users']


# --- fewer colours where a block is too full: the Lost Levels' own textures
# have more colours than PSX ones, and some units' don't all fit at 8 bits.
# The largest texture of the unit that ran out goes down a step (16-bit to
# 256 colours, 8-bit to 16), until everything fits.
def median_cut(counts, k):
    """counts: {colour: pixels}; returns {colour: replacement}, at most k
    replacements. Colour 0 (transparent) stays."""
    keep0 = 0 in counts
    cols = [c for c in counts if c != 0]
    k -= 1 if keep0 else 0
    rgb = lambda c: (c & 31, (c >> 5) & 31, (c >> 10) & 31)
    boxes = [cols]
    while len(boxes) < k:
        best = None
        for i, b in enumerate(boxes):
            if len(b) < 2:
                continue
            ranges = [max(rgb(c)[ch] for c in b) - min(rgb(c)[ch] for c in b) for ch in range(3)]
            score = max(ranges) * sum(counts[c] for c in b)
            if best is None or score > best[0]:
                best = (score, i, ranges.index(max(ranges)))
        if best is None or best[0] == 0:
            break
        _, i, ch = best
        b = sorted(boxes.pop(i), key=lambda c: rgb(c)[ch])
        total = sum(counts[c] for c in b)
        acc = 0
        for cut in range(1, len(b)):
            acc += counts[b[cut - 1]]
            if acc * 2 >= total:
                break
        boxes += [b[:cut], b[cut:]]
    out = {0: 0} if keep0 else {}
    for b in boxes:
        w = sum(counts[c] for c in b)
        avg = [round(sum(rgb(c)[ch] * counts[c] for c in b) / w) for ch in range(3)]
        stp = 0x8000 if sum(counts[c] for c in b if c & 0x8000) * 2 > w else 0
        rep = stp | avg[0] | (avg[1] << 5) | (avg[2] << 10)
        if rep == 0:
            rep = 0x8000        # black, not transparent
        for c in b:
            out[c] = rep
    return out


def reduce(r):
    counts = {}
    for row in r['pix']:
        for c in row:
            counts[c] = counts.get(c, 0) + 1
    to = median_cut(counts, 256 if r['mode'] == 2 else 16)
    r['pix'] = tuple(tuple(to[c] for c in row) for row in r['pix'])
    r['colours'] = sorted(set(to.values()))
    r['mode'] -= 1
    r['pw'] = (r['tw'] + (4, 2, 1)[r['mode']] - 1) // (4, 2, 1)[r['mode']]


reduced = 0
# first without trying: each unit's own textures down to 70% of its block
BUDGET = BLOCK_W * BLOCK_H * 70 // 100
for n in sorted(units):
    while True:
        own = [r for r in regions if n in r['users']]
        if sum(r['pw'] * r['th'] for r in own) <= BUDGET:
            break
        cands = [r for r in own if r['mode'] > 0]
        if not cands:
            break
        reduce(max(cands, key=lambda r: (r['pw'] * r['th'], r['mode'])))
        reduced += 1
print('textures given fewer colours before placing: %d' % reduced, flush=True)
while True:
    try:
        layout()
        break
    except NoRoom as e:
        cands = [r for r in regions if e.unit in r['users'] and r['mode'] > 0]
        if not cands:
            raise SystemExit(str(e) + ', at 16 colours already')
        for r in sorted(cands, key=lambda r: (r['pw'] * r['th'], r['mode']), reverse=True)[:4]:
            reduce(r)
            reduced += 1
        print(str(e) + '; fewer colours for 4 more', flush=True)
print('neighbour textures left out of a block: %d; textures given fewer colours: %d' % (dropped, reduced))

# --- each unit's .crm: what it and its neighbours use
images = {n: [[0] * BLOCK_W for _ in range(BLOCK_H)] for n in units}
for r in regions:
    ax, ay = r['at']
    if r['mode'] == 2:
        words = [list(row) for row in r['pix']]
    else:
        index = {c: i for i, c in enumerate(r['table']['colours'])}
        per = 4 if r['mode'] == 0 else 2
        bits = 16 // per
        words = []
        for row in r['pix']:
            line = []
            for px in range(r['pw']):
                w = 0
                for k in range(per):
                    t = px * per + k
                    if t < r['tw']:
                        w |= index[row[t]] << (k * bits)
                line.append(w)
            words.append(line)
    for n in r['blocks']:
        img = images[n]
        for y, line in enumerate(words):
            img[ay + y][ax:ax + len(line)] = line
for t in tables:
    cx, cy = t['at']
    cols = list(t['colours'])
    if os.environ.get('LL_MARK8') and t['mode'] == 1:
        cols = [0x7C1F | 0x8000] * len(cols)     # test: 8-bit tables magenta
    for n in t['blocks']:
        images[n][cy][cx:cx + len(cols)] = cols

# --- the entries
for r in regions:
    ax, ay = r['at']
    base = (ax // 64) * 64
    per = (4, 2, 1)[r['mode']]
    texel0 = (ax - base) * per
    for u, e in r['members']:
        abr = (e['tpage'] >> 5) & 3
        tpage = (r['mode'] << 7) | (abr << 5) | ((512 + base) >> 6)
        if r['mode'] < 2:
            cx, cy = r['clut_at']
            clut = (cy << 6) | ((512 + cx) >> 4)
        else:
            clut = 0
        bx0, by0 = e['region_box'][0], e['region_box'][1]
        us = [x - bx0 + texel0 for x in e['us']]
        vs = [v - by0 + ay for v in e['vs']]
        assert all(0 <= x <= 255 for x in us) and all(0 <= v <= 255 for v in vs), (us, vs)
        o = u['body'] + e['off']
        attr = struct.unpack_from('<H', u['data'], o + 10)[0]
        struct.pack_into('<BBHBBHBBH', u['data'], o, us[0], vs[0], clut, us[1], vs[1], tpage, us[2], vs[2], attr)

for u in units.values():
    struct.pack_into('<4h', u['data'], u['body'] + 0x9C, 0, 0, BLOCK_W, BLOCK_H)
    if u['ani']:
        # animated textures move VRAM rectangles, in the Remaster's
        # coordinates: none for now
        struct.pack_into('<i', u['data'], u['body'] + u['ani'], 0)
    open(os.path.join(OUT_DIR, u['name'] + '.drm'), 'wb').write(bytes(u['data']))
    with open(os.path.join(OUT_DIR, u['name'] + '.crm'), 'wb') as f:
        f.write(HEADER)
        for row in images[u['name']]:
            f.write(struct.pack('<%dH' % BLOCK_W, *row))

fill = {n: sum(bin(row).count('1') for row in occupied[n]) * 100 // (BLOCK_W * BLOCK_H) for n in units}
modes = [r['mode'] for r in regions]
print('%d units, %d textures, %d different regions (4-bit %d, 8-bit %d, 16-bit %d), %d colour tables' % (
    len(units), sum(len(u['entries']) for u in units.values()), len(regions), modes.count(0), modes.count(1), modes.count(2),
    len(tables)))
print('fullest blocks: ' + ', '.join('%s %d%%' % kv for kv in sorted(fill.items(), key=lambda kv: -kv[1])[:6]))
print('neighbours: ' + '; '.join('%s: %s' % (n, ' '.join(sorted(u['neighbours']))) for n, u in sorted(units.items())))
