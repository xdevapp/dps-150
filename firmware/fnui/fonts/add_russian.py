#!/usr/bin/env python3
"""Adds the Russian letters that the text sets lack, made from the glyphs that they have:
Э and э are Є and є turned over, Ы is Ь and І side by side, ы is ь and і without its dot.
Usage: add_russian.py fn_font_text15.c fn_font_text17.c fn_font_text20.c   (a set that has them is left as it is)"""
import re, sys


def table(t, name): return re.search(r'(static const \w+ ' + name + r'_\w+\[)(\d+)(\] = \{\n)(.*?)(\n\};)', t, re.S)


def decode(px, off, n):
    out, half = [], [off * 2]
    def nib():
        b = px[half[0] >> 1]; v = b & 15 if half[0] & 1 else b >> 4; half[0] += 1; return v
    while len(out) < n:
        k = nib()
        out += [k] if 0 < k < 15 else [k] * (nib() + 1)
    return out[:n]


def encode(a):
    nibs, i = [], 0
    while i < len(a):
        if 0 < a[i] < 15: nibs.append(a[i]); i += 1; continue
        n = 1
        while i + n < len(a) and a[i + n] == a[i] and n < 16: n += 1
        nibs += [a[i], n - 1]; i += n
    if len(nibs) & 1: nibs.append(0)
    return [nibs[k] << 4 | nibs[k + 1] for k in range(0, len(nibs), 2)]


def main(path):
    t = open(path, encoding='utf8').read()
    cp = [int(x, 16) for x in re.findall(r'0x[0-9A-F]{4}', table(t, 'cp').group(4))]
    if 0x44B in cp: return print(path, 'has them')
    gl = [tuple(map(int, g.split(','))) for g in re.findall(r'\{([-\d,]+)\}', table(t, 'gl').group(4))]
    px = [int(x) for x in re.findall(r'\d+', table(t, 'px').group(4))]
    def get(c):                                                     # advance, x offset, y offset, rows
        lo, hi, adv, xo, yo, w, h = gl[cp.index(ord(c))]
        a = decode(px, lo | hi << 8, w * h)
        return adv, xo, yo, [a[r * w:(r + 1) * w] for r in range(h)]
    def turned(c):
        adv, xo, yo, rows = get(c); return adv, adv - xo - len(rows[0]), yo, [r[::-1] for r in rows]
    def pair(a, b):
        A, B = get(a), get(b)
        ha = len(A[3]); rows_b = B[3][-(ha + A[2] - B[2]):]         # the dot goes: nothing above the first letter
        assert A[2] == B[2] and len(rows_b) == ha, (path, a, b)
        gap = A[0] - A[1] - len(A[3][0]) + B[1]
        gap = max(2, gap - 1)
        return A[1] + len(A[3][0]) + gap + len(B[3][0]) + B[0] - B[1] - len(B[3][0]), A[1], A[2], [x + [0] * gap + y for x, y in zip(A[3], rows_b)]
    for c, g in (('Ы', pair('Ь', 'І')), ('Э', turned('Є')), ('ы', pair('ь', 'і')), ('э', turned('є'))):
        flat = [v for r in g[3] for v in r]; code = encode(flat)
        assert decode(code, 0, len(flat)) == flat
        at = sum(x < ord(c) for x in cp); off = len(px)
        cp.insert(at, ord(c)); gl.insert(at, (off & 255, off >> 8, g[0], g[1], g[2], len(g[3][0]), len(g[3]))); px += code
    assert len(px) < 65536 and cp == sorted(cp)
    def lines(items, per): return '\n'.join('    ' + ','.join(items[k:k + per]) + ',' for k in range(0, len(items), per))
    for name, body, n in (('cp', lines(['0x%04X' % x for x in cp], 16), len(cp)), ('px', lines([str(x) for x in px], 32), len(px)),
                          ('gl', '\n'.join('    ' + ', '.join('{%s}' % ','.join(map(str, g)) for g in gl[k:k + 6]) + ',' for k in range(0, len(gl), 6)), len(gl))):
        m = table(t, name); t = t[:m.start()] + m.group(1) + str(n) + m.group(3) + body + m.group(5) + t[m.end():]
    old = len(cp) - 4
    t = t.replace(f'{old} signs.', f'{len(cp)} signs.', 1).replace('   Do not edit.', '   Ы, Э, ы and э are added by add_russian.py.\n   Do not edit.', 1)
    t, k = re.subn(r'(const fn_font_t \w+ = \{[^}]*?, )%d,' % old, r'\g<1>%d,' % len(cp), t)
    assert k == 1
    open(path, 'w', encoding='utf8').write(t); print(path, len(cp), 'signs')


for p in sys.argv[1:]: main(p)
