#!/usr/bin/env python3
"""Runs a built image in a CPU core emulator: start-up, screen, safety of the pins. emulate.py settings|power|ranges|start BIN ELF OUT.ppm [FLASH [150P]]
Checks that the power lines (PA1, PB11, PB12, PB14, PB15) stay low until RUN, the turn-on and turn-off order, the
emergency turn-offs (protection, a fault in the middle of turn-on, ADC stopped, main loop hung, Fault_Handler) and the picture sent to the ST7789.
The real SysTick, TMR9 and DMA handlers of the image are called between instructions of the main loop; the output is a
simple model. The flash controller is modelled: writes are allowed only to the settings sector of this firmware (SEC).
Keys are pressed by a script, then the image is started a second time and must read back what it saved. USB is not modelled.
150P: also the range switches PC6/PC7, the comparators PC0/PC1 and the hardware protection PC8/PC9. start checks
the pin and timer set-up of the 150P before the first RUN."""
import struct, subprocess, sys
from unicorn import *
from unicorn.arm_const import *

part, binf, elf, out = sys.argv[1:5]
flash = open(sys.argv[5], 'rb').read() if len(sys.argv) > 5 else b'\xff' * 0x40000
P150 = len(sys.argv) > 6 and sys.argv[6] == '150P'
SEC, VDIV = (0x0803E800, 12.0) if P150 else (0x0803F000, 14.3)
img = open(binf, 'rb').read()
fl = bytearray(flash); fl[0x7800:0x7800 + len(img)] = img
sym = {p[2]: int(p[0], 16) for p in (l.split() for l in subprocess.check_output(['arm-none-eabi-nm', elf], text=True).splitlines()) if len(p) == 3}
u = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS); u.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M4)
u.mem_map(0x08000000, 0x40000); u.mem_write(0x08000000, bytes(fl))
u.mem_map(0x20000000, 0x8000); u.mem_write(0x20000000, b'\xa5' * 0x8000)
u.mem_map(0x1FFFF000, 0x1000, UC_PROT_READ)
regs, odt, bad, usb = {g + r: 0x44444444 for g in (0x40010800, 0x40010C00, 0x40011000, 0x40011C00) for r in (0, 4)}, {0x40010800: 0, 0x40010C00: 0, 0x40011000: 0, 0x40011C00: 0}, [], [0]
SAFE = {0x40010800: 1 << 1, 0x40010C00: 1 << 11 | 1 << 12 | 1 << 14 | 1 << 15}
frame, lcd = bytearray(320 * 240 * 2), dict(cmd=0, arg=[], x=0, y=0, win=[0, 319, 0, 239], n=0, on=False, cs=0)

def pc(): return hex(u.reg_read(UC_ARM_REG_PC))
def spi(v):
    dc, w16 = odt[0x40010C00] >> 10 & 1, regs.get(0x40013000, 0) >> 11 & 1
    if not dc:
        lcd.update(cmd=v & 255, arg=[], n=0); lcd['on'] |= v == 0x29; return
    if lcd['cmd'] in (0x2A, 0x2B):
        lcd['arg'].append(v & 255)
        if len(lcd['arg']) == 4:
            a = lcd['arg']; i = 0 if lcd['cmd'] == 0x2A else 2; lcd['win'][i:i + 2] = [a[0] << 8 | a[1], a[2] << 8 | a[3]]
    elif lcd['cmd'] == 0x2C:
        if not w16: bad.append('pixels sent in 8-bit mode ' + pc())
        x0, x1, y0, y1 = lcd['win']; w = x1 - x0 + 1; k = lcd['n']; lcd['n'] += 1; x, y = x0 + k % w, y0 + k // w
        if x > 319 or y > y1: bad.append('pixel outside the window'); return
        struct.pack_into('>H', frame, (y * 320 + x) * 2, v)
fc = dict(key=0, lock=True, ctrl=0, addr=0, erase=0, prog=0)
def flash_wr(a, v):
    r = a - 0x40022000
    if r == 0: return
    if r == 4:
        if v == 0x45670123: fc['key'] = 1
        elif v == 0xCDEF89AB and fc['key'] == 1: fc['lock'] = False
        else: bad.append('flash key ' + pc())
    elif r == 0x0C: pass
    elif r == 0x14: fc['addr'] = v
    elif r == 0x10:
        if v & 0x80: fc.update(lock=True, key=0, ctrl=0); return
        if fc['lock']: bad.append('flash is locked ' + pc())
        fc['ctrl'] = v
        if v & ~0x43: bad.append(f'flash mode {v:#x} {pc()}')
        if v & 0x40:
            if v != 0x42 or fc['addr'] != SEC: bad.append(f"ERASE {fc['addr']:#x} {pc()}")
            else: u.mem_write(SEC, b'\xff' * 0x800); fc['erase'] += 1
    else: bad.append(f'flash register {a:#x} {pc()}')
def flash_mem(uc, acc, a, size, v, d):
    if not SEC <= a <= SEC + 0x7FE or size != 2 or fc['lock'] or fc['ctrl'] != 1 or bytes(u.mem_read(a, 2)) != b'\xff\xff': bad.append(f'write to flash {a:#x} {pc()}')
    fc['prog'] += 1
u.hook_add(UC_HOOK_MEM_WRITE, flash_mem, begin=0x08000000, end=0x0803FFFF)
keys_down = set()
KEY = dict(HOME=(0x40010C00, 3), M=(0x40010C00, 4), LEFT=(0x40010C00, 5), RIGHT=(0x40010C00, 13), SWAP=(0x40010C00, 7), RUN=(0x40011000, 15))
pw, ev = {8: 0, 11: 0, 12: 0, 'ok': False}, []       # ok: from here the script may turn the output on
def timers_off():
    r = lambda a: regs.get(a, -1)
    return r(0x40000038) == 0 and r(0x40000018) == 0x7800 and r(0x40000020) == 0x30 and r(0x4000002C) == 360 and (P150 or r(0x40015034) == 1800) and \
        r(0x40014C18) == 0x7878 and r(0x40014C20) == 0x33 and r(0x40014C2C) == 20000 and abs(r(0x40014C34) - max(0, cal(32, 0.0)[1])) <= 1 and abs(r(0x40014C38) - (600 if P150 else cal(96, 0.0)[1])) <= 1 and \
        r(0x40010020) & 15 == 2
def wr(uc, off, size, v, base):
    a = base + off; g = a & ~0x3FF
    if g in odt:
        r = a & 0x3FF
        if r == 0x0C: odt[g] = v
        elif r == 0x10: odt[g] |= v
        elif r == 0x14: odt[g] &= ~v
        if g == 0x40010C00:
            for p in (8, 11, 12) if P150 else (11, 12):
                if (odt[g] >> p & 1) != pw[p]: pw[p] = odt[g] >> p & 1; ev.append((f'PB{p}', pw[p]))
        if P150 and g == 0x40011000:
            c = odt[g]
            if c >> 9 & 1 != sim['pc9']: sim['pc9'] = c >> 9 & 1; sim['pc9_log'].append((sim['n'], sim['pc9']))
            if regs[g] >> 24 & 15 == 2 and regs[g] >> 28 == 2:      # PC6, PC7 are outputs already
                now = c >> 6 & 3
                if now == 1: bad.append('PC6 = 1, PC7 = 0 ' + pc())
                if now != sim['rng']: sim['rng'] = now; sim['rng_log'].append((sim['n'], now))
        if odt[g] & SAFE.get(g, 0) and not (pw['ok'] and not odt[g] & SAFE[g] & ~(1 << 11 | 1 << 12)): bad.append(f'power line {a:#x} <- {v:#x} {pc()}')
        if g in SAFE and r in (0, 4):                       # power pins: plain push-pull output only (0010)
            for p in range(16):
                if SAFE[g] >> p & 1 and p // 8 == r // 4 and v >> 4 * (p % 8) & 15 != regs.get(a, 0) >> 4 * (p % 8) & 15 and (m := v >> 4 * (p % 8) & 15) not in (2, 4) and not (m == 11 and p in (1, 14, 15) and timers_off()): bad.append(f'pin mode {p} {m:#x} {pc()} ' + ' '.join(f'{x:x}={regs.get(x, -1):x}' for x in (0x40000038, 0x40000018, 0x40000020, 0x4000002C, 0x40015034, 0x40014C18, 0x40014C20, 0x40014C2C, 0x40014C34, 0x40014C38, 0x40010020)))
    if 0x40022000 <= a < 0x40022200: flash_wr(a, v)
    if a == 0x40000038:
        if v not in (0, 180) or v and not pw['ok']: bad.append(f'switch clock {v} {pc()}')
        if v != regs.get(a, 0): ev.append(('gate', v))
    if a == 0x40015034 and v != regs.get(a): ev.append(('PB8', v))
    if a in (0x40014C34, 0x40014C38) and v > 20000: bad.append(f'PWM {v} {pc()}')
    if a == 0x4001300C: spi(v)
    regs[a] = v
def rd(uc, off, size, base):
    a = base + off; r = regs.get(a, 0)
    if a == 0x40021000: r &= ~(1 << 25 | 2); return r | (r & 1) << 1 | (r >> 24 & 1) << 25
    if a == 0x40021004: return r & ~0xC | (r & 3) << 2
    if a == 0x40013008: return 2
    if a == 0x40012408: return r & ~0xC                     # ADC self-calibration finished
    if a == 0x40020000: return sim['half']
    if a & 0x3FF == 8 and a & ~0x3FF in odt:
        v = 0xFFFF if a & ~0x3FF != 0x40011000 else 0x8000 | sim['pc_in']
        for g, p in keys_down:
            if g == a & ~0x3FF: v &= ~(1 << p)
        return v
    if a == 0x4002200C: return 0x20
    if a == 0x40022010: return fc['ctrl'] | (0x80 if fc['lock'] else 0)
    if a == 0x40010800 + 0: return r
    return r
u.mmio_map(0x40000000, 0x30000, rd, 0x40000000, wr, 0x40000000)
def usbr(uc, off, size, d):
    usb[0] += 1
    return {0x10: 0x80000000, 0x40: 0x4F542000, 0x14: 0}.get(off, regs.get(0x50000000 + off, 0) if off not in (0x10,) else 0)
def usbw(uc, off, size, v, d): regs[0x50000000 + off] = v
u.mmio_map(0x50000000, 0x20000, usbr, None, usbw, None)
u.mmio_map(0xE000E000, 0x1000, lambda uc, o, s, d: 0, None, lambda uc, o, s, v, d: regs.__setitem__(0xE000E000 + o, v | (regs.get(0xE000E100, 0) if o == 0x100 else 0)), None)
# step: action. One step is 1 ms and 60 000 instructions (a full screen takes about 60 steps to draw); a number is
# knob clicks, written straight into the quarter-step counter of the interrupt handler; ('time', ms) jumps the clock
SCRIPT = {500: 'SWAP', 600: +3, 700: 'HOME', 800: ('time', 3200), 900: 'HOME', 1050: 'RIGHT', 1200: +6, 1300: 'SWAP', 1450: +1, 1550: 'SWAP',
          1700: 'HOME'}
# --- output and interrupts
sim = dict(dead=False, cc=False, i_err=1.0, rng=None, rng_log=[], pc9=0, pc9_log=[], pc_in=0, comp=True, vin=20.0, half=2, load=1e9, v=None, adc=True, main=True, n=0, trip_in_delay=False)
def cal(off, x):                                            # a segmented_t from p.cal
    f = struct.unpack('<8f', u.mem_read(sym['p'] + off, 32)); s = 0 if x < f[6] else 1 if x < f[7] else 2
    return f[2 * s], f[2 * s + 1]
def output():
    if not (pw[11] and regs.get(0x40000038)): return 0.0
    k, d = cal(32, 8.0); return max(0.0, (regs.get(0x40014C34, 0) - d) / k)
def irq(name, bit=None):
    if bit is not None and not regs.get(0xE000E100, 0) >> bit & 1: return
    c = u.context_save(); sp = u.reg_read(UC_ARM_REG_SP) - 104 & ~7      # room for the exception frame
    u.reg_write(UC_ARM_REG_SP, sp); u.reg_write(UC_ARM_REG_LR, 0x08000001); u.reg_write(UC_ARM_REG_XPSR, 0x01000000)
    u.emu_start(sym[name] | 1, 0x08000000, count=200000)
    if u.reg_read(UC_ARM_REG_PC) & ~1 != 0x08000000: bad.append(f'{name} did not return {pc()}')
    u.context_restore(c)
def adc_irq():
    ctrl, addr = regs.get(0x40020008, 0), regs.get(0x40020014, 0)
    if not (ctrl & 1 and sim['adc'] and regs.get(0x40012C00, 0) & 1): return
    if regs.get(0x40020010) != 0x4001244C or regs.get(0x4002000C) != (560 if P150 else 500) or regs.get(0x40012434) != (2 << 5 | 3 << 10 | 4 << 15 | 9 << 20 | (14 << 25 if P150 else 0)) or P150 and (regs.get(0x40012430) != 15 or regs.get(0x4001240C) != 0x3F000 or regs.get(0x40012C2C) != 124): bad.append('ADC/DMA setup')
    v = output() if sim['v'] is None else sim['v']; k, d = cal(0, 8.0); ki, di = struct.unpack('<2f', u.mem_read(sym['p'] + 64, 8))
    i = v / sim['load']
    pin = [sim['vin'] / VDIV, (v - d) / k, (i - di) / ki, 1.65, 3.3]
    if P150: ku, du, km, dm = struct.unpack('<4f', u.mem_read(sym['p'] + 160, 16)); pin += [0, 0] if sim['dead'] else [(i - du) / ku if sim['rng'] == 0 else 0, (i - dm) / km if sim['rng'] in (0, 2) else 0]
    if sim['cc']: pin[4] = 0.5
    sim['half'] = 6 - sim['half']                           # DMA status alternates: 2 = half-transfer flag, 4 = full-transfer flag
    raw = struct.pack(f'<{len(pin)}H', *(max(0, min(4095, int(x / 3.3 * 4096 + .5))) for x in pin)) * (40 if P150 else 50)
    u.mem_write(addr + (len(raw) if sim['half'] & 2 else 0), raw); irq('DMA1_CH1_Handler', 11)
def comparators():                                          # edge on PC0: current too high for the mA range; PC1: for the µA range
    if not (P150 and sim['comp'] and sim['rng'] in (0, 2)): return
    i, en = output() / sim['load'], regs.get(0x40010400, 0)
    if i > .06 and en & 1: irq('EXINT0_Handler', 6)
    elif i > .0006 and sim['rng'] == 0 and en & 2: irq('EXINT1_Handler', 7)
def step(a):                                                # 1 ms
    for part in range(4):
        if sim['main']:
            u.emu_start(a, 0, count=15000)
            for _ in range(2000):                           # wait while interrupts are disabled
                if not u.reg_read(UC_ARM_REG_PRIMASK) & 1: break
                u.emu_start(u.reg_read(UC_ARM_REG_PC) | 1, 0, count=20)
            else: bad.append('interrupts disabled for too long ' + pc())
            a = u.reg_read(UC_ARM_REG_PC) | 1
        if sim['trip_in_delay'] and pw[11] and not pw[12]: sim.update(v=40.0, trip_in_delay=False); adc_irq()
        if part % 2: irq('TMR9_Handler', 24)
        comparators()
        if bad: return a
    irq('SysTick_Handler'); sim['n'] += 1
    if sim['n'] % 5 == 0: adc_irq()
    return a
def run(until, script):
    for r in range(UC_ARM_REG_R0, UC_ARM_REG_R0 + 13): u.reg_write(r, 0)
    u.reg_write(UC_ARM_REG_XPSR, 0x01000000); u.reg_write(UC_ARM_REG_MSP, 0x20001000)
    a, q = struct.unpack_from('<I', img, 4)[0], 0
    for t in range(until):
        act = script.get(t)
        if script and t == min(script) - 1: sim['v_start'] = struct.unpack_from('<I', u.mem_read(sym['dev'], 4))[0]   # setpoint loaded from flash, before the first key
        if isinstance(act, int): q += 2 * act; u.mem_write(sym['enc_quarter'], struct.pack('<i', q))
        elif isinstance(act, tuple): u.mem_write(sym['ms'], struct.pack('<I', struct.unpack('<I', u.mem_read(sym['ms'], 4))[0] + act[1]))
        elif act: keys_down.add(KEY[act])
        if t - 60 in script: keys_down.clear()
        a = step(a)
        if sym['Fault_Handler'] <= a & ~1 < sym['Fault_Handler'] + 16: bad.append('Fault_Handler reached')
        if bad: break
    return t, a
def ppm(f):
    rgb = bytearray()
    for (v,) in struct.iter_unpack('>H', f): r, g, b = v >> 11, v >> 5 & 63, v & 31; rgb += bytes((r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2))
    return b'P6 320 240 255\n' + rgb
before = bytes(u.mem_read(SEC + 0x800, 0x08040000 - SEC - 0x800))
if part == 'settings':
    t, a = run(2000, SCRIPT)
    sec = bytes(u.mem_read(SEC, 0x800)); first = bytes(frame)
    if not bad:
        if sec[:4] != b'DPSC': bad.append('no settings record written')
        if fc['erase'] != 1: bad.append(f"{fc['erase']} erases, expected 1")
        v0 = struct.unpack_from('<I', u.mem_read(sym['dev'], 4))[0]
        n1 = (fc['erase'], fc['prog'])
        frame[:] = bytes(len(frame)); t, a = run(500, {})
        v1 = struct.unpack_from('<I', u.mem_read(sym['dev'], 4))[0]
        print(f'setpoint {v0} mV, after restart {v1} mV; erases {n1[0]}, half-words {n1[1]}')
        if v0 != v1 or v0 != sim['v_start'] + 3000: bad.append('setpoint was not saved')     # the script adds 3 clicks of 1 V
        if (fc['erase'], fc['prog']) != n1: bad.append('extra flash write after restart')
elif part == 'start':
    t, a = run(600, {}); first = bytes(frame)
    if pw[11] or pw[12] or regs.get(0x40000038) or any(e[1] for e in ev): bad.append(f'power lines moved before RUN {ev}')
    if sim['rng_log'] != [(0, 3)]: bad.append(f"range is not A only: {sim['rng_log']}")
    if [v for _, v in sim['pc9_log']] != [1, 0] or not 1 <= sim['pc9_log'][1][0] - sim['pc9_log'][0][0] <= 2: bad.append(f"PC9 {sim['pc9_log']}")
    if not odt[0x40010800] >> 15 & 1 or odt[0x40011C00] >> 7 & 1: bad.append('PD: must request 28 V')
    want = {0x40000C18: 0x78, 0x40000C20: 3, 0x40000C28: 1, 0x40000C2C: 17999, 0x40000C34: 18000, 0x40010024: 0x10000, 0x40010008: 0x22}
    if any(regs.get(x) != v for x, v in want.items()): bad.append('PF4/EXINT set-up: ' + ' '.join(f'{x:x}={regs.get(x, -1):x}' for x in want))
    if (regs[0x40011000], regs[0x40011004] & 0xFF) != (0x22004488, 0x28): bad.append(f'port C modes {regs[0x40011000]:#x} {regs[0x40011004]:#x}')
    print('start: output off, range A, PC9 pulse', sim['pc9_log'])
else:
    t, a = run(700, {}); first = bytes(frame); sp = struct.unpack('<I', u.mem_read(sym['dev'], 4))[0]
    if P150: sp = 5000; u.mem_write(sym['dev'], struct.pack('<II', sp, 1000))
    print(f'setpoint {sp} mV')
    # --- output
    def ms(n):
        global a
        for _ in range(n):
            a = step(a)
            if bad: break
    def key(k): keys_down.add(KEY[k]); ms(130); keys_down.clear(); ms(130)     # longer than a full screen redraw
    def is_off(): return not (pw[11] or pw[12] or regs.get(0x40000038)) and (not pw[8] and sim['rng'] == 3 if P150 else regs.get(0x40015034) == 1800)
    def need(c, what):
        if not c and not bad: bad.append(f'{what}: {ev[-8:]}')
    def until_off(limit):
        for i in range(limit):
            if is_off(): return i
            ms(1)
        return 9999
    def turn_on(what):
        key('RUN'); need(pw[11] and pw[12] and regs.get(0x40000038) == 180, what + ': did not turn on')
    ON, OFF = [('PB11', 1), ('gate', 180), ('PB8', 1 if P150 else 2491), ('PB12', 1)], [('gate', 0), ('PB11', 0), ('PB8', 0 if P150 else 1800), ('PB12', 0)]
    ms(300); ev.clear(); sim['load'] = 16.0; pw['ok'] = True
    keys_down.add(KEY['RUN']); ms(60); need(not ev, 'turned on before the key was released'); keys_down.clear(); ms(60); need(ev == ON, 'turn-on order')
    ms(300); vo = output(); need(abs(vo - sp / 1000) < .02, f'output {vo}'); open(out.replace('.ppm', '_on.ppm'), 'wb').write(ppm(frame))
    if part == 'power':
        ev.clear(); keys_down.add(KEY['RUN']); ms(40); need(ev == OFF, 'turn-off order'); keys_down.clear(); ms(100); need(is_off(), 'off')
        turn_on('before OVP'); ev.clear(); sim['v'] = 40.0; t1 = until_off(50); need(t1 <= 10 and ev == OFF, f'OVP in {t1} ms'); need(struct.unpack('<f', u.mem_read(sym['trip'] + 20, 4))[0] == 30, 'limit in the fault record'); sim['v'] = None
        ms(200); open(out.replace('.ppm', '_ovp.ppm'), 'wb').write(ppm(frame))
        key('RUN'); need(is_off(), 'first RUN after a fault'); ev.clear(); sim['trip_in_delay'] = True; key('RUN')
        need(is_off() and ('PB12', 1) not in ev and ('PB11', 1) in ev, 'fault in the middle of turn-on'); sim['v'] = None
        key('RUN'); turn_on('before the ADC stop'); sim['adc'] = False; t2 = until_off(200); need(40 <= t2 <= 60, f'ADC stopped: {t2} ms'); sim['adc'] = True
        ms(50); key('RUN'); turn_on('before the hang'); sim['main'] = False; t3 = until_off(3000); need(1900 <= t3 <= 2010, f'main loop hung: {t3} ms'); sim['main'] = True
        # OCP is silent for the first 800 ms, LVP is not
        ms(200); key('RUN'); sim['load'] = .5; n0 = sim['n']; key('RUN'); need(pw[11], 'OCP while the load capacitance charges'); t4 = until_off(1500); t4 = sim['n'] - n0 - 130; need(780 <= t4 <= 900, f'OCP after {t4} ms')
        ms(100); key('RUN'); sim['vin'] = 3.0; key('RUN'); need(is_off(), 'LVP at once')
        sim.update(vin=20.0, load=.5); key('RUN'); key('RUN'); need(pw[11], 'OCP silent'); sim['vin'] = 3.0; ms(12); need(is_off(), 'LVP while OCP is silent'); sim.update(vin=20.0, load=16.0)
        # down no faster than 50 V/s, up at once; TMR9 fires 2 times per ms here instead of 7.2
        key('RUN'); turn_on('before the ramp down'); o0 = output(); u.mem_write(sym['dev'], struct.pack('<I', sp - 3000))
        for _ in range(200):                                    # the main loop may be busy drawing a frame
            if output() < o0 - .01: break
            ms(1)
        n0 = sim['n']
        while not bad and output() > sp / 1000 - 2.98 and sim['n'] - n0 < 400: ms(1)
        t5 = round((sim['n'] - n0) * 2 / 7.2); need(55 <= t5 <= 66, f'3 V down in {t5} ms'); u.mem_write(sym['dev'], struct.pack('<I', sp)); ms(60); need(abs(output() - sp / 1000) < .02, 'up')
        print(f'turn-off: OVP {t1} ms, ADC {t2} ms, hang {t3} ms, OCP after {t4} ms; 3 V down in {t5} ms')
    else:                                                   # ranges: 150P only
        def amps():                                         # what the screen shows: adc_slow() over 100 ms
            c = u.context_save(); u.reg_write(UC_ARM_REG_SP, u.reg_read(UC_ARM_REG_SP) - 200 & ~7); b = u.reg_read(UC_ARM_REG_SP) + 40
            u.reg_write(UC_ARM_REG_R0, b); u.reg_write(UC_ARM_REG_LR, 0x08000001); u.emu_start(sym['adc_slow'] | 1, 0x08000000, count=20000)
            f = struct.unpack('<10f', u.mem_read(b, 40)); u.context_restore(c)
            ku, du, km, dm = struct.unpack('<4f', u.mem_read(sym['p'] + 160, 16)); ki, di = struct.unpack('<2f', u.mem_read(sym['p'] + 64, 8))
            need(abs(sum(f[7:]) - 1) < 1e-5, f'shares {f[7:]}'); return f[7] * (f[5] * ku + du) + f[8] * (f[6] * km + dm) + f[9] * (f[2] * ki + di)
        def wait_rng(r, limit, what):
            n0 = sim['n']
            while not bad and sim['rng'] != r and sim['n'] - n0 < limit: ms(1)
            need(sim['rng'] == r, what); return sim['n'] - n0
        key('RUN'); sim['load'] = 1e9; turn_on('ranges')
        sim['load'] = 250.0; ms(250); need(sim['rng'] == 3, 'no narrower range right after turn-on'); wait_rng(2, 450, '20 mA -> mA'); ms(250); need(abs(amps() - vo / 250) < 1e-4, f'mA reading {amps()}')
        sim['load'] = 20000.0; wait_rng(0, 100, '0.25 mA -> uA'); ms(250); need(abs(amps() - vo / 20000) < 1e-6, f'uA reading {amps()}')
        sim['load'] = 250.0; r1 = wait_rng(2, 5, 'comparator uA -> mA'); sim['load'] = 10.0; r2 = wait_rng(3, 5, 'comparator mA -> A'); ms(250); need(abs(amps() - vo / 10) < 3e-3, f'A reading {amps()}')
        sim['load'] = 20000.0; wait_rng(0, 200, 'back to uA'); ms(20); sim.update(comp=False, load=10.0); r3 = wait_rng(3, 60, 'without the comparator'); sim['comp'] = True
        # third line of defence: the comparators are silent, the uA channel is stuck at zero, only PA3 sees the current
        sim['load'] = 20000.0; wait_rng(0, 300, 'before the third line of defence'); sim.update(comp=False, dead=True, load=10.0); r6 = wait_rng(3, 60, 'third line of defence'); sim.update(comp=True, dead=False)
        # A only: at once and for as long as it is set, then uA again; a_only is byte 59 of device_t
        sim['load'] = 20000.0; wait_rng(0, 200, 'before A only'); u.mem_write(sym['dev'] + 59, b'\x01'); r5 = wait_rng(3, 100, 'A only'); ms(100); need(sim['rng'] == 3, 'A only holds')
        u.mem_write(sym['dev'] + 59, b'\x00'); wait_rng(0, 200, 'auto again'); sim['load'] = 10.0; ms(20)
        # hardware protection: a short pulse (falling edge) and a steady level
        ms(50); ev.clear(); sim['pc9_log'].clear(); irq('EXINT9_5_Handler', 23); need(ev == OFF and u.mem_read(sym['trip'], 1)[0] == 7, 'PC8, falling edge'); ms(4)
        need([v for _, v in sim['pc9_log']] == [1, 0], f"PC9 {sim['pc9_log']}"); sim['v'] = .5; ms(250); need(abs(amps() - .05) < 3e-3, f'reading with the output off {amps()}'); sim['v'] = None; ms(200); open(out.replace('.ppm', '_fast.ppm'), 'wb').write(ppm(frame))
        key('RUN'); turn_on('after a hardware protection trip'); sim['pc_in'] = 1 << 8; r4 = until_off(20); need(r4 <= 2, 'PC8, level'); ms(50); key('RUN'); ev.clear(); key('RUN')
        need(is_off() and not ev, 'latch still set: must not turn on'); sim['pc_in'] = 0; ms(2200); turn_on('latch cleared'); sim['load'] = 5000 / 1300.0; sim['cc'] = True; ms(900); r7 = until_off(100); need(r7 < 100 and u.mem_read(sym['trip'], 1)[0] == 8, f'CC does not hold {r7}'); sim.update(cc=False, load=16.0)
        sim['v'] = 12.0; ms(2000); need(not pw[8], 'PB8 before 3 s'); ms(1200); need(pw[8] and not pw[11] and not pw[12], 'PB8 with a battery on the output'); sim['v'] = None; ms(20); need(not pw[8], 'PB8 without a battery')
        key('RUN'); turn_on('after CC')
        print(f'third line of defence {r6} ms; ranges: comparators {r1} and {r2} ms, without them {r3} ms; hardware protection {r4} ms')
    key('RUN'); turn_on('before Fault'); u.emu_start(sym['Fault_Handler'] | 1, 0, count=2000)
    need(not pw[11] and not pw[12] and regs[0x40010800] >> 4 & 15 == 2 and regs[0x40010C04] >> 24 == 0x22 and not odt[0x40010800] & 2 and (not P150 or sim['rng'] == 3), 'Fault_Handler')
    print(f'output: {vo:.3f} V')
if bytes(u.mem_read(SEC + 0x800, len(before))) != before: bad.append('FACTORY PAGE CHANGED')
ram = bytes(u.mem_read(0x20000000, 0x8000)); e = sym['_ebss'] - 0x20000000
top = next((i for i in range(e, 0x8000) if ram[i] != 0xA5), 0x8000)
open(out, 'wb').write(ppm(first))
if not lcd['on']: bad.append('display not turned on')
if len(set(struct.unpack('>76800H', frame))) < 10: bad.append('screen is empty')
if regs.get(0xE000ED08) != 0x08007800: bad.append('VTOR')
if regs.get(0x50000038, 0) & 0x2D0000 != 0x290000: bad.append(f"GCCFG {regs.get(0x50000038, 0):#x}")
print(f"emulator: {sim['n']} ms, backlight {regs.get(0x40000834)}, stack at most {0x7FF0 - top} B, free {top - e} B, PC {a:#x}, USB accesses {usb[0]}")
print('ERRORS:\n  ' + '\n  '.join(bad[:8]) if bad else 'power lines watched, flash writes only to the settings sector: ok'); sys.exit(bool(bad))
