"""Tests the pc/dps.py library and the MCP server against the device simulator: pc.py SIM FLASH_FILE library|legacy|auto (legacy and auto: older and newer MCP protocol). The server runs as a separate process; the client comes from the same SDK."""
import csv, json, os, signal, subprocess, sys, tempfile, time
from pathlib import Path
import anyio, serial
from mcp import Client, StdioServerParameters, types
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'pc'))
from dps import DPS, DPSError, LinkLost

n = 0
def check(ok, what):
    global n
    n += 1
    if not ok: raise SystemExit(f'MISMATCH: {what}')
def fails(f, text, kind=DPSError):
    try: f()
    except kind as e: check(text in str(e), f'{text!r} in {e}')
    else: check(False, f'expected an error: {text}')
def close(a, b, e): return abs(a - b) <= e


class Sim:
    """The device simulator; bench() sends bench events past the library (same port, opened without exclusive)."""
    def __init__(self, ohm=100):
        self.q = subprocess.Popen([sys.argv[1], sys.argv[2], str(ohm)], stdout=subprocess.PIPE, text=True)
        self.port = self.q.stdout.readline().strip()
    def bench(self, line):
        fd = os.open(self.port, os.O_RDWR | os.O_NOCTTY); os.write(fd, line.encode() + b'\n'); os.close(fd)
    def __enter__(self): return self
    def __exit__(self, *_): self.q.kill(); self.q.wait()


def library():
    with Sim() as sim:
        with DPS(sim.port) as p:
            check(p.set(5, 0.1) == (5, 0.1) and not p.is_on() and p.reason() == 'NONE', 'start')
            fails(lambda: p.set(31), 'out of range'); fails(lambda: p.ask('NOPE'), 'Undefined'); fails(lambda: p.ask('VOLT 1\nOUTP ON'), 'one line only', ValueError)
            check(p.set(5) == (5, 0.1), 'after errors')
            p.auto_off(seconds=50)
            with p.powered(100):
                check(p.auto_off()['seconds'] == 50, 'the shorter limit of the device stays')
                s = list(p.record(1.5)); check(14 <= len(s) <= 17 and all(close(x.volts, 5, .01) and close(x.amps, .05, .001) and x.mode == 'CV' for x in s), f'record {s}')
                Path('build/pc_screen.png').write_bytes(p.screenshot()[0])     # the main screen with the output on: the picture for the documentation
                sim.bench('!LOAD 10'); time.sleep(.4); m = p.measure(); check(close(m['volts'], 1, .02) and close(m['amps'], .1, .002) and p.ask('OUTP:MODE?') == 'CC', f'CC {m}')
            check(not p.is_on() and p.reason() == 'PC' and p.auto_off()['seconds'] == 50 and p.ask('OUTP:WATC?') == '0', 'everything restored after use')
            p.auto_off(seconds=0); got = []
            p.power_on(100, lambda: got.append(1)); check(p.auto_off()['seconds'] == 100, 'time limit'); sim.bench('!TRIP 2'); time.sleep(1.6)
            check(p.reason() == 'OCP' and got == [1] and p.auto_off()['seconds'] == 0 and p.ask('OUTP:WATC?') == '0', 'fault: watchdog removed')
            p.ask('OUTP:PERM:USB:ON OFF'); fails(lambda: p.power_on(5), 'not allowed'); check(p.auto_off()['seconds'] == 0 and p.ask('OUTP:WATC?') == '0', 'a refused start leaves nothing behind'); p.ask('OUTP:PERM:USB:ON ON')
            fails(lambda: DPS(sim.port), 'cannot open')
            png, asleep = p.screenshot(); check(png[:8] == b'\x89PNG\r\n\x1a\n' and not asleep and p.set(5) == (5, .1), 'screenshot')
            sim.bench('!CUT 2'); check(p.screenshot()[0], 'interrupted screenshot repeated'); sim.bench('!CUT 9'); fails(p.screenshot, 'interrupted'); sim.bench('!CUT 0')
            p.stream(True); time.sleep(.3); check(p.screenshot()[0] and p.take(), 'screenshot while streaming'); p.stream(False)
            p.power_on(2); time.sleep(3.2); check(p.reason() == 'TIME', 'time')
        # the script is killed while the output is on: the device turns it off by itself
        code = f'import sys,time; sys.path.insert(0,{str(ROOT / "pc")!r}); from dps import DPS; p=DPS({sim.port!r}); p.power_on(100); print("on",flush=True); time.sleep(99)'
        q = subprocess.Popen([sys.executable, '-c', code], stdout=subprocess.PIPE, text=True); check(q.stdout.readline() == 'on\n', 'script'); time.sleep(12)
        q.kill(); q.wait(); t = time.monotonic()
        while time.monotonic() - t < 12:
            fd = os.open(sim.port, os.O_RDWR | os.O_NOCTTY); os.close(fd); time.sleep(1)       # the port is opened, but nothing is sent
        with DPS(sim.port) as p: check(p.reason() == 'LINK', f'after the kill: {p.reason()}')
    p = None
    with Sim() as sim:
        p = DPS(sim.port); sim.q.kill(); sim.q.wait(); time.sleep(.3); fails(lambda: p.is_on(), "link lost", LinkLost); p.close()


async def server(mode):
    asked, answer = [], ['accept']
    async def human(ctx, params): asked.append(params.message); return types.ElicitResult(action=answer[0], content={} if answer[0] == 'accept' else None)
    with Sim() as sim, tempfile.TemporaryDirectory() as tmp:
        cfg = Path(tmp) / 'c.json'; cfg.write_text(json.dumps({'max_volts': 12, 'max_amps': 1, 'max_minutes': 5}))
        par = StdioServerParameters(command=sys.executable, args=[str(ROOT / 'pc/dps_mcp.py')], env={**os.environ, 'DPS_PORTS': sim.port, 'DPS_MCP_CONFIG': str(cfg), 'DPS_RECORDS': tmp})
        async with Client(par, elicitation_callback=human, mode=mode) as c:
            async def call(tool, want_error=None, **a):
                r = await c.call_tool(tool, a)
                text = ' '.join(x.text for x in r.content if hasattr(x, 'text'))
                check(bool(r.is_error) == bool(want_error) and (not want_error or want_error in text), f'{mode} {tool} {a}: {text}')
                return None if r.is_error else json.loads(text)
            tools = {t.name for t in (await c.list_tools()).tools}
            check(tools == {'list_supplies', 'supply_status', 'set_output', 'output_on', 'output_off', 'reset_statistics', 'record', 'sweep', 'screenshot'}, f'{tools}')
            for t in (await c.list_tools()).tools: check('agreed' not in t.input_schema['properties'], 'consent cannot be passed as an argument')
            r = await call('supply_status'); check(not r['output_on'] and r['off_reason'] == 'NONE' and r['allowed']['max_volts'] == 12, f'{r}')
            r = (await c.call_tool('screenshot', {})).content; check(r[0].type == 'image' and r[0].mime_type == 'image/png' and Path(r[1].text).stat().st_size > 500, f'{r[1:]}')
            with DPS(sim.port): pass                                            # the port is free between calls
            r = await call('set_output', volts=5, amps=.1); check(r['set_volts'] == 5 and not asked, 'output off: no question')
            await call('set_output', 'above the allowed', volts=12.5); await call('output_on', 'above the allowed', volts=5, amps=1.5, minutes=1); await call('output_on', 'minutes', volts=5, amps=.1, minutes=6)
            check(not asked, 'above the limits: no question')
            answer[0] = 'decline'; await call('output_on', 'did not approve', volts=5, amps=.1, minutes=1); check(len(asked) == 1, f'{asked}')
            answer[0] = 'cancel'; await call('output_on', 'did not approve', volts=5, amps=.1, minutes=1)
            r = await call('supply_status'); check(not r['output_on'], 'off without consent')
            answer[0] = 'accept'; asked.clear()
            r = await call('output_on', volts=5, amps=.1, minutes=2); check(r['output_on'] and r['turned_on_by_server'] and r['auto_off']['seconds'] == 120 and close(r['measured']['amps'], .05, .001), f'{r}'); check(len(asked) == 1 and '5 V' in asked[0] and '0.1 A' in asked[0], f'{asked}')
            await call('set_output', volts=4); check(len(asked) == 1, 'below the agreed values: no question')
            answer[0] = 'decline'; await call('set_output', 'did not approve', volts=8); r = await call('supply_status'); check(r['set_volts'] == 4 and len(asked) == 2, 'above: asked')
            r = await call('record', seconds=2, name='../a b'); rows = list(csv.reader(open(r['file']))); check(Path(r['file']).parent == Path(tmp) and 19 <= r['samples'] <= 22 and len(rows) == r['samples'] + 1 and close(r['amps_mean'], .04, .001) and r['ended'] == 'done', f'{r}')
            for sec in (.31, .47, .55, .63, .78): check((await call('record', seconds=sec))['ended'] == 'done', 'any duration')
            async with anyio.create_task_group() as g:
                async def later(): await anyio.sleep(1); sim.bench('!KEY')
                g.start_soon(later); r = await call('record', seconds=30); check(r['ended'] == 'output off: KEY' and r['seconds'] < 3, f'{r}')
            r = await call('output_off'); check(not r['output_on'] and r['off_reason'] == 'KEY' and r['auto_off']['seconds'] == 0, f'{r}')
            # sweep
            asked.clear(); answer[0] = 'accept'
            r = await call('sweep', what='voltage', start=1, stop=6, points=6, other_limit=.05, settle_s=.2); q = r['points_set_volts_amps_mode']
            check(len(q) == 6 and all(close(x[2], min(x[0] / 100, .05), .001) for x in q) and q[0][3] == 'CV' and len(asked) == 1 and '1-6 V' in asked[0], f'{r}')
            r = await call('supply_status'); check(not r['output_on'] and r['off_reason'] == 'PC' and r['set_volts'] == 4 and r['set_amps'] == .1, f'setpoints restored {r}')
            await call('sweep', 'above the allowed', what='current', start=.1, stop=.2, points=3, other_limit=13)
            # the call is cancelled in the middle of a sweep
            with anyio.move_on_after(2.5): await call('sweep', what='voltage', start=1, stop=6, points=100, other_limit=.05)
            await anyio.sleep(1); r = await call('supply_status'); check(not r['output_on'] and r['set_volts'] == 4 and not r['turned_on_by_server'], f'after cancel {r}')
            # parallel calls: a status call does not break a recording, a second recording is refused, output_off stops a sweep
            async def side():
                await anyio.sleep(.8); await call('supply_status'); await call('record', 'still running', seconds=1)
            async with anyio.create_task_group() as g: g.start_soon(side); r = await call('record', seconds=2); check(r['ended'] == 'done' and r['samples'] >= 19, f'{r}')
            async def stop(): await anyio.sleep(2); await call('output_off')
            async with anyio.create_task_group() as g: g.start_soon(stop); r = await call('sweep', what='voltage', start=1, stop=6, points=50, other_limit=.05); check(r['ended'] == 'output off: PC' and len(r['points_set_volts_amps_mode']) < 10, f'{r}')
            # a human turned the output on: the server does not treat it as its own
            with DPS(sim.port) as p: p.on()
            r = await call('supply_status'); check(r['output_on'] and not r['turned_on_by_server'], 'output turned on by someone else')
            answer[0] = 'decline'; asked.clear(); await call('set_output', 'did not approve', volts=3); check(len(asked) == 1, 'output turned on by someone else: always asks'); await call('output_off')
            answer[0] = 'accept'; await call('output_on', volts=5, amps=.1, minutes=2)
        time.sleep(1)
        with DPS(sim.port) as p: check(p.reason() == 'PC' and p.auto_off()['seconds'] == 0, f'server closed: {p.reason()}')
        # a client that cannot ask the human: the output does not turn on
        async with Client(par, mode=mode) as c:
            try: check((await c.call_tool('output_on', {'volts': 5, 'amps': .1, 'minutes': 1})).is_error, 'no question: refused')
            except Exception as e: check('licit' in str(e) or 'apabilit' in str(e), f'{e!r}')
        with DPS(sim.port) as p: check(not p.is_on(), 'off without a question')
        cfg.write_text(json.dumps({'max_volts': 40, 'max_amps': 1, 'max_minutes': 5})); q = subprocess.run([sys.executable, *par.args], env=par.env, stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=20); check(q.returncode and 'max_volts' in q.stderr, 'bad limits file')


def first(e):
    while isinstance(e, BaseExceptionGroup): e = e.exceptions[0]
    return e

if len(sys.argv) != 4: sys.exit(__doc__)
signal.signal(signal.SIGALRM, lambda *_: (_ for _ in ()).throw(SystemExit(f'MISMATCH: {what} hung')))
signal.alarm(80)
what = sys.argv[3]
try: library() if what == 'library' else anyio.run(server, what)
except BaseExceptionGroup as e: raise first(e) from None
print(f'{what}: ok, {n} checks')
