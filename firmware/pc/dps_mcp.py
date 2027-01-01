#!/usr/bin/env python3
"""MCP server for the DPS-150 and DPS-150P (this firmware, 0.4.2 or newer). It is started by an MCP client.

A human sets the limits the server never exceeds in dps_mcp.json (read once, at start); limits for one device go in
"supplies": {"SERIAL": {"max_volts": 5}}. A human confirms every time the output is turned on. The output turns off by
itself when the allowed time has passed, or when the server or the cable is gone. The server does not touch the
protections, the calibration or the firmware. It guards against mistakes, not against bypass: any program that can
open the port controls the device without it."""
import atexit, csv, json, math, os, re, signal, sys, threading, time
from pathlib import Path
from typing import Annotated, Literal

import anyio
from mcp.server.mcpserver import AcceptedElicitation, Context, Elicit, ElicitationResult, Image, MCPServer, Resolve
from mcp.server.mcpserver.exceptions import ToolError
from mcp_types import ToolAnnotations
from pydantic import BaseModel, Field

sys.path.insert(0, str(Path(__file__).resolve().parent))
from dps import DPS, DPSError, find

HERE = Path(__file__).resolve().parent
CONFIG = Path(os.environ.get('DPS_MCP_CONFIG', HERE / 'dps_mcp.json'))
RECORDS = Path(os.environ.get('DPS_RECORDS', HERE.parent / 'records'))
HARD = {'max_volts': 30.0, 'max_amps': 5.1, 'max_minutes': 24 * 60.0}


def load_config():
    c = json.loads(CONFIG.read_text())
    for d in (c, *c.get('supplies', {}).values()):
        for k, top in HARD.items():
            if k not in d and d is not c: continue
            v = d.get(k)
            if isinstance(v, bool) or not isinstance(v, (int, float)) or not 0 < v <= top: raise SystemExit(f'{CONFIG}: {k} must be above 0 and at most {top:g}')
    return c


config = load_config()
sessions = {}                               # port -> Session
gate = threading.RLock()                    # tool calls can run in parallel
mcp = MCPServer('dps', instructions=(
    'DPS-150 / DPS-150P bench power supplies. Call supply_status first. A human confirms every time the output is turned on. '
    'Turn the output off when the work is done. Do not suggest ways around the limits: a human sets them in pc/dps_mcp.json.'))


class Session:
    def __init__(self, port):
        self.p = DPS(port)
        self.ours = False                   # the server turned the output on
        self.users, self.streaming = 0, False
        self.approved = (0.0, 0.0)          # V, A the human agreed to
        self.limit = {k: float({**config, **config.get('supplies', {}).get(self.p.serial, {})}[k]) for k in HARD}

    def ended(self): self.ours, self.approved = False, (0.0, 0.0)

    def off(self):
        self.p.power_off()
        self.ended()

    def check(self, volts, amps):
        for v, k, u in ((volts, 'max_volts', 'V'), (amps, 'max_amps', 'A')):
            if not (math.isfinite(v) and v >= 0): raise ToolError(f'invalid value {v}')
            if v > self.limit[k] + 1e-9: raise ToolError(f'{v:g} {u} is above the allowed {self.limit[k]:g} {u} ({CONFIG.name})')


def ports(): return [(p, None, None) for p in os.environ['DPS_PORTS'].split(',')] if 'DPS_PORTS' in os.environ else find()


def session(serial=None):
    """Open connection to a device; the port is held only while the server itself keeps the output on (see release)."""
    for port, s in list(sessions.items()):
        if s.p._dead: s.p.close(); del sessions[port]
    found = [f for f in ports() if serial in (None, f[2]) or f[2] is None]
    if not found: raise ToolError('no device found: connect the micro-USB (data) port and power the device')
    if len(found) > 1 and serial is None: raise ToolError('several devices found, give serial: ' + ', '.join(f'{m} {n}' for _, m, n in found))
    for port, _, _ in found:
        if port not in sessions: sessions[port] = Session(port)
        if serial in (None, sessions[port].p.serial): return sessions[port]
    raise ToolError(f'device {serial} not found')


def release(s):
    """The server did not turn the output on: free the port so that other programs can use it."""
    if s.ours or s.users: return
    s.p.close(); sessions.pop(s.p.port, None)


class use:
    """with use(serial) as s: device errors become the tool reply, and the port is freed."""
    def __init__(self, serial): self.serial = serial
    def __enter__(self):
        with gate:
            try: self.s = session(self.serial)
            except DPSError as e: raise ToolError(str(e)) from None
            self.s.users += 1
        return self.s
    def __exit__(self, kind, e, tb):
        with gate: self.s.users -= 1; release(self.s)
        if isinstance(e, DPSError): raise ToolError(str(e)) from None


class stream:
    """One sample stream per device: a second recording or sweep at the same time is refused."""
    def __init__(self, s): self.s = s
    def __enter__(self):
        if self.s.streaming: raise ToolError('another recording or sweep is still running')
        self.s.streaming = True
    def __exit__(self, *_): self.s.streaming = False


def shutdown():
    for s in list(sessions.values()):
        try:
            if s.ours: s.off()
        except Exception: pass              # no link: the device turns the output off by itself
        s.p.close()
    sessions.clear()


# ---- confirmation by a human
class Agree(BaseModel): """Empty form: only Accept or Decline matters."""


Serial = Annotated[str | None, Field(description='serial number; needed only when several devices are connected')]
Name = Annotated[str, Field(description='short name for the file', max_length=40)]
Agreed = ElicitationResult[Agree]


def need_yes(answer):
    if not isinstance(answer, AcceptedElicitation): raise ToolError('The human did not approve. Do not try again unless they ask.')


def ask_on(ctx: Context, volts: float, amps: float, minutes: float, serial: str | None = None):
    with use(serial) as s:
        s.check(volts, amps); check_minutes(s, minutes)
        return Elicit(f'Turn on the output of {s.p.model} ({s.p.serial[-6:]}): {volts:g} V, current limit {amps:g} A, for at most {minutes:g} min?', Agree)


def ask_set(ctx: Context, volts: float | None = None, amps: float | None = None, serial: str | None = None):
    with use(serial) as s:
        v, a = s.p.setpoints(); v, a = v if volts is None else volts, a if amps is None else amps
        s.check(v, a)
        if not s.p.is_on() or (v <= s.approved[0] and a <= s.approved[1]): return Agree()
        return Elicit(f'The output of {s.p.model} ({s.p.serial[-6:]}) is on. Change it to {v:g} V, current limit {a:g} A?', Agree)


def ask_sweep(ctx: Context, what: str, start: float, stop: float, points: int, other_limit: float, settle_s: float = 0.3, serial: str | None = None):
    with use(serial) as s:
        if s.p.is_on(): raise ToolError('turn the output off first')
        v, a = sweep_top(s, what, start, stop, other_limit)
        return Elicit(f'Turn on the output of {s.p.model} ({s.p.serial[-6:]}) and step through {points} points: '
                      + (f'voltage {start:g}-{stop:g} V, current limit {a:g} A' if what == 'voltage' else f'current limit {start:g}-{stop:g} A, voltage {v:g} V')
                      + f', about {points * (settle_s + 0.4):.0f} s?', Agree)


def check_minutes(s, m):
    if not (math.isfinite(m) and 0 < m <= s.limit['max_minutes']): raise ToolError(f"minutes must be above 0 and at most {s.limit['max_minutes']:g} ({CONFIG.name})")


def sweep_top(s, what, start, stop, other):
    s.check(*((start, other) if what == 'voltage' else (other, start)))
    v, a = (max(start, stop), other) if what == 'voltage' else (other, max(start, stop))
    s.check(v, a)
    return v, a


# ---- replies
def clean(x):
    if isinstance(x, dict): return {k: clean(v) for k, v in x.items()}
    if isinstance(x, (list, tuple)): return [clean(v) for v in x]
    if isinstance(x, float): return float(f'{x:.7g}') if math.isfinite(x) else None
    return x


def state(s):
    p = s.p
    v, a = p.setpoints()
    why = p.reason()
    return clean({'model': p.model, 'serial': p.serial, 'firmware': p.version, 'output_on': why == 'ON', 'off_reason': None if why == 'ON' else why,
                  'set_volts': v, 'set_amps': a, 'measured': p.measure(), 'statistics': p.statistics(), 'protections': p.limits(),
                  'auto_off': p.auto_off(), 'turned_on_by_server': s.ours, 'allowed': s.limit})


def new_path(name, kind):
    """A file name that was free; the empty file already exists on return."""
    RECORDS.mkdir(parents=True, exist_ok=True)
    stem = time.strftime('%Y%m%d_%H%M%S_') + (re.sub(r'[^\w-]+', '_', name).strip('_') or 'record')
    for k in range(1, 100):                 # several files within one second
        p = RECORDS / (stem + (f'_{k}' if k > 1 else '') + kind)
        try: p.touch(exist_ok=False); return p
        except FileExistsError: pass
    raise ToolError('cannot create the file')


def new_file(name, header):
    f = open(new_path(name, '.csv'), 'w', newline='')
    w = csv.writer(f); w.writerow(header)
    return f, w


def brief(rows, n=60):
    """Up to n points for a plot: means over equal stretches, so the reply stays short; the file holds everything."""
    k = max(1, math.ceil(len(rows) / n))
    part = [rows[i:i + k] for i in range(0, len(rows), k)]
    return [clean([r[0][0], sum(x[1] for x in r) / len(r), sum(x[2] for x in r) / len(r)]) for r in part]


READ = ToolAnnotations(read_only_hint=True)


@mcp.tool(annotations=READ)
def list_supplies() -> list[dict]:
    """Connected devices: port, model, serial number. No port is opened."""
    return [{'port': p, 'model': m, 'serial': n} for p, m, n in ports()]


@mcp.tool(annotations=READ)
def supply_status(serial: Serial = None) -> dict:
    """State: setpoints, measurements (V, A, input V, °C), counters, protection limits, why the output is off, allowed limits."""
    with use(serial) as s: return state(s)


@mcp.tool(annotations=READ)
def screenshot(name: Name = 'screen', serial: Serial = None) -> list:
    """Screenshot of the device screen: an image and a PNG file. Does not touch the display or the output."""
    with use(serial) as s:
        data, asleep = s.p.screenshot()
        f = new_path(name, '.png'); f.write_bytes(data)
        return [Image(data=data, format='png'), str(f) + ('; the display is off right now, this is what it shows when it wakes' if asleep else '')]


@mcp.tool()
def set_output(agreed: Annotated[Agreed, Resolve(ask_set)],
               volts: Annotated[float | None, Field(description='V')] = None, amps: Annotated[float | None, Field(description='current limit, A')] = None,
               serial: Serial = None) -> dict:
    """Change the setpoints. Does not turn the output on. If the output is on and a new value is above what the human confirmed, the human is asked."""
    need_yes(agreed)
    with use(serial) as s:
        v, a = s.p.setpoints(); v, a = v if volts is None else volts, a if amps is None else amps
        s.check(v, a)
        s.p.set(v, a)
        if s.ours: s.approved = max(s.approved[0], v), max(s.approved[1], a)
        return state(s)


@mcp.tool()
def output_on(agreed: Annotated[Agreed, Resolve(ask_on)],
              volts: Annotated[float, Field(description='V')], amps: Annotated[float, Field(description='current limit, A')],
              minutes: Annotated[float, Field(description='the output turns off by itself after this many minutes')], serial: Serial = None) -> dict:
    """Turn the output on with these setpoints; a human confirms every time. Before calling, make sure the human is ready."""
    need_yes(agreed)
    with use(serial) as s:
        s.check(volts, amps); check_minutes(s, minutes)
        start(s, volts, amps, minutes * 60)
        time.sleep(0.4)
        return state(s)


def start(s, volts, amps, seconds):
    s.p.set(volts, amps)
    s.ours, s.approved = True, (volts, amps)
    try: s.p.power_on(seconds, s.ended)
    except BaseException: s.ended(); raise


@mcp.tool()
def output_off(serial: Serial = None) -> dict:
    """Turn the output off. Needs no confirmation."""
    with use(serial) as s:
        s.off()
        time.sleep(0.2)
        return state(s)


@mcp.tool()
def reset_statistics(serial: Serial = None) -> dict:
    """Reset the counters (mAh, mWh, time) and the minimum, mean and maximum current."""
    with use(serial) as s:
        s.p.reset_statistics()
        return clean(s.p.statistics())


@mcp.tool()
async def record(ctx: Context, seconds: Annotated[float, Field(gt=0, le=86400)], name: Name = 'record', serial: Serial = None) -> dict:
    """Record voltage and current, 10 times a second, to a CSV file. Does not touch the output; if the output turns off while recording, the recording ends."""
    with use(serial) as s, stream(s):
        p = s.p
        rows, why, seen_on, told, quiet = [], None, False, 0.0, time.monotonic()
        f, w = new_file(name, ['seconds', 'volts', 'amps', 'range', 'mode'])
        with f:
            p.stream(True)
            try:
                first = None
                while not why:
                    await anyio.sleep(0.1)
                    got = p.take()
                    if got: quiet = time.monotonic()
                    elif time.monotonic() - quiet > 2: raise ToolError(f'no samples arrive; saved so far: {f.name}')
                    for x in got:
                        first = x.ms if first is None else first
                        t = (x.ms - first) % 2**32 / 1000
                        if t > seconds and rows: why = 'done'; break
                        rows.append((t, x.volts, x.amps)); w.writerow([f'{t:.3f}', x.volts, f'{x.amps:.7f}', x.range, x.mode])
                        if x.mode != 'OFF': seen_on = True
                        elif seen_on: why = f'output off: {p.reason()}'; break
                    if rows and rows[-1][0] - told >= 1: told = rows[-1][0]; await ctx.report_progress(told, seconds)
            finally:
                if not p._dead: p.stream(False)
        i = [r[2] for r in rows]
        return clean({'file': f.name, 'samples': len(rows), 'seconds': rows[-1][0], 'ended': why, 'amps_min': min(i), 'amps_mean': sum(i) / len(i), 'amps_max': max(i),
                      'volts_mean': sum(r[1] for r in rows) / len(rows), 'points_seconds_volts_amps': brief(rows)})


@mcp.tool()
async def sweep(ctx: Context, agreed: Annotated[Agreed, Resolve(ask_sweep)], what: Annotated[Literal['voltage', 'current'], Field(description='which value to step')],
                start: Annotated[float, Field(description='V or A')], stop: Annotated[float, Field(description='V or A')], points: Annotated[int, Field(ge=2, le=200)],
                other_limit: Annotated[float, Field(description='fixed value of the other setpoint: A for voltage, V for current')],
                settle_s: Annotated[float, Field(ge=0.1, le=60)] = 0.3, name: Name = 'sweep', serial: Serial = None) -> dict:
    """Measure a curve: turn the output on, step through the points, average 3 samples at each, turn the output off and restore the earlier setpoints."""
    need_yes(agreed)
    with use(serial) as s, stream(s):
        p = s.p
        v, a = sweep_top(s, what, start, stop, other_limit)
        total = points * (settle_s + 2) + 10
        if total > s.limit['max_minutes'] * 60: raise ToolError(f'longer than the allowed time ({CONFIG.name})')
        if p.is_on(): raise ToolError('turn the output off first')
        before, rows, why = p.setpoints(), [], 'done'
        at = lambda k: start + (stop - start) * k / (points - 1)
        pair = lambda x: (x, a) if what == 'voltage' else (v, x)
        f, w = new_file(name, ['set', 'volts', 'amps', 'mode'])
        with f:
            try:
                begin(s, *pair(at(0)), total)
                p.stream(True)
                for k in range(points):
                    p.set(*pair(at(k)))
                    await anyio.sleep(settle_s)
                    p.take(); got, t0 = [], time.monotonic()
                    while len(got) < 3:
                        await anyio.sleep(0.05); got += p.take()
                        if time.monotonic() - t0 > 2: raise ToolError(f'no samples arrive; saved so far: {f.name}')
                    if any(x.mode == 'OFF' for x in got): why = f'output off: {p.reason()}'; break
                    m = [at(k), sum(x.volts for x in got) / len(got), sum(x.amps for x in got) / len(got), got[-1].mode]
                    rows.append(m); w.writerow([f'{m[0]:.6g}', f'{m[1]:.4f}', f'{m[2]:.7f}', m[3]])
                    await ctx.report_progress(k + 1, points)
            finally:                        # also after a cancelled call: output off first, then the rest
                if not p._dead:
                    s.off(); p.stream(False); p.set(*before)
        return clean({'file': f.name, 'ended': why, 'points_set_volts_amps_mode': rows})


begin = start                               # inside sweep the name start is taken by an argument


def main():
    atexit.register(shutdown)
    signal.signal(signal.SIGTERM, lambda *_: (shutdown(), os._exit(0)))
    try: mcp.run()
    finally: shutdown()


if __name__ == '__main__': main()
