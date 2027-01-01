#!/usr/bin/env python3
"""Writes the screens that the unit checks draw as PNG files for the documentation: shots.py BUILD_DIR OUT_DIR.
The checks (build/unit, build/unit150p) draw each screen with the firmware's own drawing code and leave it in BUILD_DIR as
<source>.ppm; this script converts the ones listed below to OUT_DIR/<name>.png, 320 x 240, with no metadata.
BUILD_DIR/pc_screen.png (a screenshot fetched by the Python library from the simulated DPS-150) is copied as it is."""
import os, struct, sys, zlib

# <name>: <source>.  Names start with the model: 150 = DPS-150, 150p = DPS-150P.
SHOTS = {
    # main screen
    '150-main-off': 's01_main', '150-main-cv': 'p02_on_cv', '150-main-cc': 'p03_on_cc',
    '150-edit': 's03_edit', '150-edit-tens': 's03_edit_tens', '150-hints': 's04_hints',
    '150-cells': 's14_cells', '150-cell-saved': 's16_saved', '150-cell-edit': 's17_cell_edit', '150-cell-ask': 'p07_ask',
    '150-locked': 's18_locked', '150-hold': 's15_hold',
    '150-input-limits': 'p14_vin', '150-input-limits-chip': 'p15_vin_chip', '150-run-refused': 'p01_refused',
    '150-pc-ground': 'p27_ground', '150p-pc-ground': 'p150_ground',
    '150p-main-ua': 'p150_ua', '150p-main-ma': 'p150_ma', '150p-main-a': 'p150_a',
    # charging
    '150-charge-setup': 'c01_setup', '150-charge-nimh': 'c02_nimh', '150-charge-cc': 'c03_cc', '150-charge-cv': 'c04_cv',
    '150-charge-done': 'c06_done', '150-charge-stopped': 'c07_stopped', '150-charge-no-battery': 'c08_nobattery',
    # protections
    '150-power': 's02_power', '150-limit-edit': 's05_limit_edit',
    '150-fault-ovp': 'p20_ovp', '150-fault-ocp': 'p21_ocp', '150-fault-opp': 'p22_opp', '150-fault-otp': 'p23_otp',
    '150-fault-lvp': 'p24_lvp', '150-fault-hang': 'p25_hang', '150-fault-sensor': 'p26_sensor',
    '150p-run-refused': 'p150_0', '150p-fault-fast-ocp': 'p150_1', '150p-fault-cc-lost': 'p150_3',
    # graph, counters, statistics
    '150-graph-2min': 'p09_graph2', '150-graph-4min': 'p10_graph4', '150-graph-8min': 'p11_graph8', '150-graph-cursor': 'p12_cursor',
    '150p-graph-ua': 'p150_graph_ua', '150p-graph-ma': 'p150_graph_ma', '150p-graph-a': 'p150_graph_a',
    '150-counters': 'p13_counters', '150-stats': 'p16_stats', '150p-stats': 'p150_stats', '150p-stats-empty': 'p150_stats_empty',
    # auto off, link to the PC
    '150p-auto-menu': 'p150_auto_menu', '150p-auto-choice': 'p150_auto_choice',
    '150-auto-time': 'auto_time', '150-auto-charge': 'auto_charge', '150-auto-current': 'auto_current', '150-auto-all': 'auto_all',
    '150-link-lost': 'link_lost',
    '150-fuse-choice': 'f01_fuse_choice', '150-fuse': 'f03_fuse', '150-load': 'f05_load', '150-timer': 'f06_timer',
    # program, limits of memory cells
    '150-program': 'g03_list', '150-program-edit': 'g02_edit', '150-cycles': 'g07_cycles', '150-program-on': 'g04_on', '150-program-pause': 'g05_pause',
    '150-cell-limits': 'm03_set',
    # settings
    '150-russian': 'ru_p02_on_cv', '150-russian-system': 'l02_system',
    '150-system': 's06_system', '150-system-2': 's22_system_mid', '150-system-3': 's11_switches',
    '150p-system': 'p150_4', '150p-system-2': 'p150_pd_row',
    '150-brightness': 's07_brightness', '150-light': 's08_light', '150-main-light': 's09_main_light',
    '150-pd-choice': 's10_pd', '150p-pd-choice': 'p150_pd_choice',
    '150-about': 's12_about', '150p-about': 'p150_2', '150-board-check': 's13_check',
    # DPS-150P current ranges
    '150p-range': 'p150_range', '150p-zero-off': 'p150_zero_off', '150p-zeroing': 'p150_zeroing', '150p-zero-fail': 'p150_zero_fail',
    # calibration
    '150p-cal-menu': 'p150_cal_menu',
    **{f'150p-cal-how-{k}': f'p150_cal_how{k}' for k in range(5)},
    **{f'150p-cal-volt-{k}': f'p150_cal_volt_{k}' for k in ('wait', 'entry', 'result', 'stopped')},
    '150p-cal-amp-no-ammeter': 'p150_cal_amp_noamm', '150p-cal-amp-result': 'p150_cal_amp_result', '150p-cal-amp-rejected': 'p150_cal_amp_rejected',
    **{f'150p-cal-{r}-{k}': f'p150_cal_{r}_{k}' for r in ('ma', 'ua') for k in ('wait', 'entry', 'result')},
    **{f'150-cal-volt-{k}': f'cal0_{k}' for k in ('wait', 'entry', 'result', 'stopped')},
    '150-cal-amp-no-ammeter': 'cal1_noamm', '150-cal-amp-result': 'cal1_result', '150-cal-amp-rejected': 'cal1_rejected',
}


def chunk(kind, data):
    return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))


def png(ppm):
    head = b'P6 320 240 255\n'
    if not ppm.startswith(head) or len(ppm) != len(head) + 320 * 240 * 3: raise ValueError('not a 320 x 240 PPM')
    rgb = ppm[len(head):]
    rows = b''.join(b'\0' + rgb[y * 960:y * 960 + 960] for y in range(240))
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 320, 240, 8, 2, 0, 0, 0))
            + chunk(b'IDAT', zlib.compress(rows, 9)) + chunk(b'IEND', b''))


def chunks(data):
    out, i = [], 8
    while i < len(data):
        n = struct.unpack_from('>I', data, i)[0]; out.append(data[i + 4:i + 8]); i += 12 + n
    return out


build, out = sys.argv[1:3]
os.makedirs(out, exist_ok=True)
missing = []
for name, src in sorted(SHOTS.items()):
    try: data = open(os.path.join(build, src + '.ppm'), 'rb').read()
    except OSError: missing.append(src); continue
    open(os.path.join(out, name + '.png'), 'wb').write(png(data))
try: pc = open(os.path.join(build, 'pc_screen.png'), 'rb').read()
except OSError: missing.append('pc_screen.png')
else:
    if set(chunks(pc)) != {b'IHDR', b'IDAT', b'IEND'}: sys.exit('pc_screen.png: unexpected PNG chunks')
    open(os.path.join(out, '150-pc-screenshot.png'), 'wb').write(pc)
if missing: sys.exit('no such screens in ' + build + ': ' + ' '.join(missing))
print(f'{len(SHOTS) + 1} screens in {out}')
