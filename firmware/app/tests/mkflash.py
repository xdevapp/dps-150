#!/usr/bin/env python3
"""Synthetic flash content for the tests and the emulator: mkflash.py 150|150P OUT [PAGE]. It holds no factory firmware code.
150: the factory settings page from the file PAGE at its address. 150P: the same page layout as in the device, with round nominal coefficients."""
import struct, sys

model, out = sys.argv[1:3]
fl = bytearray(b'\xff' * 0x40000)
if model == '150':
    page = open(sys.argv[3], 'rb').read()
    fl[0x3FC00:0x3FC00 + len(page)] = page
else:
    v_meas, v_set, i_set = (11.0, -0.02), (550.0, 55.0), (3200.0, 1800.0)
    i_meas = ((1.96, -0.005), (1.959, -0.0042), (1.958, -0.0035))
    cal = [*i_meas[0], *v_meas, *i_set, *v_set, *v_meas * 3, *v_set * 3, *sum(i_meas, ()), *i_set * 3, float('nan'), float('nan'), 0.0002, -2e-7, 0.0196, 1e-5]
    conf = [30, 5.1, 150, 80, 4.8, 3, 0.02] + [5, 1] * 6
    fl[0x3F000:0x3F000 + 4 + 4 * len(cal)] = struct.pack(f'<HH{len(cal)}f', 1, 1, *cal)
    fl[0x3F800:0x3F800 + 2 + 4 * len(conf)] = struct.pack(f'<H{len(conf)}f', 0, *conf)
open(out, 'wb').write(fl)
