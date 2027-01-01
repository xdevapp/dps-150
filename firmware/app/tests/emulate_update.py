#!/usr/bin/env python3
"""Installs an image through the firmware and its updater in a CPU core emulator. emulate_update.py DPS-150.bin DPS-150.elf updater.elf [DUMP]
The firmware gets the request over USB (the functions of TinyUSB are replaced by this script), copies the updater, jumps into
it; the updater takes a made-up image. The flash controller is modelled: each of the two may write only where it should, and the
updater must not run a single instruction from flash. Then the power is cut at many points and the device is started again:
the updater must come back by itself and finish. Where it cannot (the first sector itself is being written), the factory
bootloader, the settings and the calibration must still be whole: the HOME key works. Also a picture of the screen.
DUMP: a dump of a real device; then its own factory bootloader starts the application after every restart."""
import os, random, struct, subprocess, sys, zlib
from multiprocessing import Pool
from unicorn import *
from unicorn.arm_const import *
binf, elf, uelf = sys.argv[1:4]
dump = open(sys.argv[4], 'rb').read() if len(sys.argv) > 4 else None
def nm(f): return {p[2]: int(p[0], 16) for p in (l.split() for l in subprocess.check_output(['arm-none-eabi-nm', f], text=True).splitlines()) if len(p) == 3}
FW, UP, img = nm(elf), nm(uelf), open(binf, 'rb').read()
APP, COPY, SET = 0x08007800, 0x0803B000, 0x0803F000
random.seed(1)
def image(n): return struct.pack('<8I', 0x20007FF0, APP + 0x401, 0, 0, 0, 0, 0, 0x30353144) + random.randbytes(n - 32)
def crc(b): return struct.pack('<I', zlib.crc32(b))
def req(cmd, arg=0, data=b''): b = struct.pack('<BBIH', 0xA5, cmd, arg, len(data)) + data; return b + crc(b)

ub = open(os.path.join(os.path.dirname(binf), 'updater.bin'), 'rb').read(); at = UP['updater_start'] - 0x20000000 & ~1
GUARD = struct.pack('<II', 0x20007FF0, APP + 9) + ub[at:at + 52]
class Device:
    def __init__(s, flash, cut=None, key=False):
        s.cut, s.ops, s.bad, s.mode, s.rx, s.tx, s.reset, s.log = cut, 0, [], 'boot' if dump else 'fw', bytearray(), bytearray(), False, []
        s.R, s.fc, s.odt, s.px, s.lcd = {}, dict(key=0, lock=True, ctrl=0, addr=0), {}, bytearray(320 * 240 * 2), dict(cmd=0, arg=[], win=[0, 319, 0, 239], n=0)
        u = s.u = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS); u.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M4)
        u.mem_map(0x08000000, 0x40000); u.mem_write(0x08000000, bytes(flash)); u.mem_map(0x20000000, 0x8000); u.mem_write(0x20000000, b'\xa5' * 0x8000); u.mem_map(0x1FFFF000, 0x1000)
        u.mmio_map(0x40000000, 0x30000, s.rd, 0, s.wr, 0); u.mmio_map(0x50000000, 0x20000, lambda u, o, n, d: 0x80000000 if o == 0x10 else 0, None, lambda *a: None, None)
        u.mmio_map(0xE000E000, 0x1000, lambda u, o, n, d: 0x10000 if o == 0x10 else 0, None, s.core, None)
        u.hook_add(UC_HOOK_MEM_WRITE, s.fwrite, begin=0x08000000, end=0x0803FFFF)
        for t in (FW, UP):
            for name, f in dict(tud_cdc_n_available=lambda: len(s.rx), tud_cdc_n_connected=lambda: 1, tud_task_ext=lambda: 0, tusb_rhport_init=lambda: 1, tud_cdc_n_write_flush=lambda: 0,
                                tud_disconnect=lambda: 1, tud_cdc_n_read=s.read, tud_cdc_n_write=s.write).items(): s.replace(t[name], f)
        u.hook_add(UC_HOOK_CODE, s.enter, begin=UP['Reset_Handler'] & ~1, end=UP['Reset_Handler'] | 1)
        base = 0x08000000 if dump else APP
        sp, s.pc = struct.unpack('<II', u.mem_read(base, 8)); u.reg_write(UC_ARM_REG_MSP, sp)
        s.sp_ok = 0x20000000 < sp <= 0x20008000
    def reg(s, i): return s.u.reg_read(UC_ARM_REG_R0 + i)
    def replace(s, a, f):
        def h(u, addr, n, d): u.reg_write(UC_ARM_REG_R0, f() & 0xFFFFFFFF); u.reg_write(UC_ARM_REG_PC, u.reg_read(UC_ARM_REG_LR))
        s.u.hook_add(UC_HOOK_CODE, h, begin=a & ~1, end=a & ~1)
    def read(s): n = min(s.reg(2), len(s.rx)); s.u.mem_write(s.reg(1), bytes(s.rx[:n])); del s.rx[:n]; return n
    def write(s): s.tx += s.u.mem_read(s.reg(1), s.reg(2)); return s.reg(2)
    def enter(s, u, a, n, d):
        if a != UP['Reset_Handler'] & ~1 or s.mode == 'upd': return
        s.mode = 'upd'; u.hook_add(UC_HOOK_CODE, lambda u, a, n, d: s.bad.append(f'runs from flash {a:#x}'), begin=0x08000000, end=0x0803FFFF)
    def core(s, u, o, n, v, d):
        if o == 0xD0C and v == 0x05FA0004: s.reset = True; u.emu_stop()
    def cut_now(s):
        s.ops += 1
        if s.cut is not None and s.ops >= s.cut: s.u.emu_stop()
    def may(s, a):
        if s.mode == 'upd': return APP <= a < COPY
        return COPY <= a < SET + 0x800
    def wr(s, u, o, n, v, d):
        a = 0x40000000 + o
        if a == 0x40022004:
            if v == 0x45670123: s.fc['key'] = 1
            elif v == 0xCDEF89AB and s.fc['key']: s.fc['lock'] = False
        elif a == 0x40022014: s.fc['addr'] = v
        elif a == 0x40022010:
            if v & 0x80: s.fc.update(lock=True, key=0, ctrl=0); return
            if s.fc['lock']: s.bad.append('locked')
            s.fc['ctrl'] = v
            if v & 0x40:
                x = s.fc['addr']
                if v != 0x42 or x % 0x800 or not s.may(x): s.bad.append(f'{s.mode}: erase {x:#x}')
                else: u.mem_write(x, b'\xff' * 0x800); s.log.append(x); s.cut_now()
        elif a == 0x4001300C: s.spi(v)
        g, r = a & ~0x3FF, a & 0x3FF
        if 0x40010800 <= g <= 0x40011C00:
            if r == 0x0C: s.odt[g] = v
            elif r == 0x10: s.odt[g] = s.odt.get(g, 0) | v
            elif r == 0x14: s.odt[g] = s.odt.get(g, 0) & ~v
            if s.odt.get(0x40010800, 0) & 2 or s.odt.get(0x40010C00, 0) & 0xD800: s.bad.append('power line')
        s.R[a] = v
    def rd(s, u, o, n, d):
        a = 0x40000000 + o; r = s.R.get(a, 0)
        if a == 0x40021000: r &= ~(1 << 25 | 2 | 1 << 17); return r | (r & 1) << 1 | (r >> 24 & 1) << 25 | (r >> 16 & 1) << 17
        if a == 0x40021004: return r & ~0xC | (r & 3) << 2
        if a == 0x40013008: return 2
        if a == 0x40012408: return r & ~0xC
        if a == 0x4002200C: return 0x20
        if a == 0x40022010: return s.fc['ctrl'] | (0x80 if s.fc['lock'] else 0)
        if a & 0x3FF == 8 and 0x40010800 <= a < 0x40012000: return 0xFFFF
        return r
    def fwrite(s, u, acc, a, n, v, d):
        if not s.may(a) or n != 2 or s.fc['lock'] or s.fc['ctrl'] != 1 or bytes(u.mem_read(a, 2)) != b'\xff\xff': s.bad.append(f'{s.mode}: write {a:#x}')
        if a % 0x200 == 0x100: s.cut_now()
    def spi(s, v):
        l = s.lcd
        if not s.odt.get(0x40010C00, 0) >> 10 & 1: l.update(cmd=v & 255, arg=[], n=0); return
        if l['cmd'] in (0x2A, 0x2B):
            l['arg'].append(v & 255); x = l['arg']
            if len(x) == 4: i = 0 if l['cmd'] == 0x2A else 2; l['win'][i:i + 2] = [x[0] << 8 | x[1], x[2] << 8 | x[3]]
        elif l['cmd'] == 0x2C:
            x0, x1, y0, _ = l['win']; w = x1 - x0 + 1; k = l['n']; l['n'] += 1; struct.pack_into('>H', s.px, ((y0 + k // w) * 320 + x0 + k % w) * 2, v & 0xFFFF)
    def flash(s): return bytes(s.u.mem_read(0x08000000, 0x40000))
    def ms(s, n, until=lambda: False):
        for _ in range(n):
            s.u.emu_start(s.pc | 1, 0, count=20000); s.pc = s.u.reg_read(UC_ARM_REG_PC)
            if s.bad or s.reset or s.dead(): return until()
            t = (UP if s.mode == 'upd' else FW)['ms']
            if s.mode == 'upd' or s.pc >= APP + 0x800: s.u.mem_write(t, struct.pack('<I', struct.unpack('<I', s.u.mem_read(t, 4))[0] + 1))
            if until(): return True
        return until()
    def dead(s): return s.cut is not None and s.ops >= s.cut
    def ask(s, b, n=11, t=600): s.tx.clear(); s.rx += b; s.ms(t, lambda: len(s.tx) >= n); return bytes(s.tx)

def install(s, new):
    """True: finished and restarted."""
    def ok(r, cmd): return len(r) == 11 and r[:3] == bytes([0x5A, cmd, 0]) and r[7:] == crc(r[:7])
    if not ok(s.ask(req(1), t=1500), 1): return False
    if not ok(s.ask(req(2, len(new), crc(new))), 2): return False
    for o in range(0, len(new), 2048):
        if not ok(s.ask(req(3, o, new[o:o + 2048])), 3): return False
    if not ok(s.ask(req(4), t=3000), 4): return False
    return s.ms(600, lambda: s.reset)
def first():
    fl = bytearray(dump or b'\xff' * 0x40000)
    if not dump: fl[0x3F800:] = random.randbytes(0x800)
    fl[0x7800:0x7800 + len(img)] = img; return fl
def request(s):
    s.ms(700)                                               # start-up, the display
    b = bytes([0xB1, 0xEC, 4]) + b'UPD1'; f = b'\xF1' + b + bytes([sum(b[1:]) & 255])
    return s.ask(f, 6, 1500) == bytes([0xF0, 0xA1, 0xEC, 1, 0, 0xED])
def case(cut):
    new = image(9000); fl = first(); s = Device(fl, cut)
    done = request(s) and install(s, new)
    if s.bad: return cut, 'ERROR ' + '; '.join(s.bad[:3])
    mid = s.flash()
    if cut is not None and not s.dead(): return cut, 'end'
    same = lambda f: f[:0x7800] == bytes(fl[:0x7800]) and f[0x3F800:] == bytes(fl[0x3F800:])
    if not same(mid): return cut, 'ERROR factory area'
    if cut is None: return cut, 'ok' if done and mid[0x7800:0x7800 + 9000] == new else 'ERROR not installed'
    sec = mid[0x7800:0x8000]; intact = mid[0x7800:0x7800 + len(img)] == img
    if sec == new[:0x800]: return cut, 'already new' if mid[0x7800:0x7800 + 9000] == new else 'ERROR first sector before the rest'
    if not intact and sec[:len(GUARD)] != GUARD: return cut, 'HOME key' if s.log[-1] == APP else 'ERROR first sector'
    r = Device(mid)
    if intact: done = request(r) and install(r, new)
    else: done = install(r, new) and r.mode == 'upd'
    f = r.flash()
    return cut, ('the firmware was still there' if intact else 'the updater came back') if done and not r.bad and same(f) and f[0x7800:0x7800 + 9000] == new else f'ERROR after restart {r.bad[:3]} {r.mode} {hex(r.pc)}'

if __name__ == '__main__':
    with Pool(min(6, os.cpu_count() or 1)) as p: res = p.map(case, [None] + list(range(1, 62)), chunksize=1)
    count = {}
    for c, r in res: count.setdefault(r, []).append(c)
    for r, c in count.items(): print(f'{r}: {len(c)}', c if len(c) < 12 else f'{c[0]}..{c[-1]}')
    s = Device(first()); new = image(len(img)); ok = request(s) and install(s, new) and s.flash()[0x7800:0x7800 + len(img)] == new and not s.bad
    print('a full-size image:', 'ok' if ok else f'ERROR {s.bad[:3]} {s.mode}')
    rgb = bytearray()
    for (v,) in struct.iter_unpack('>H', s.px): r, g, b = v >> 11, v >> 5 & 63, v & 31; rgb += bytes((r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2))
    open(os.path.join(os.path.dirname(binf), 'emu_update.ppm'), 'wb').write(b'P6 320 240 255\n' + rgb)
    need = {'ok', 'the firmware was still there', 'the updater came back', 'HOME key'}
    sys.exit(not ok or any('ERROR' in r for r in count) or not need <= set(count))
