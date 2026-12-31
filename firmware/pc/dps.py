#!/usr/bin/env python3
"""Control a DPS-150 or DPS-150P that runs this firmware (0.4.2 or newer).

    from dps import DPS
    with DPS() as p:                    # the only device connected; otherwise DPS(serial_number='...') or DPS('/dev/ttyACM0')
        p.set(5, 0.1)
        with p.powered(max_seconds=60): # the output turns off by itself: at the end, after 60 s, or if the script dies
            for s in p.record(10): print(s.volts, s.amps)

Running this file prints the state of the connected devices and changes nothing."""
import binascii, re, struct, sys, threading, time, zlib
from collections import deque, namedtuple
from contextlib import contextmanager
import serial
from serial.tools import list_ports

# USB VID/PID pairs of this firmware. Other devices use the same numbers, so the manufacturer string is checked too.
IDS, MAKER = ((0x2E3C, 0x5740), (0x1209, 0x0001)), 'dps150c'
WATCHDOG_S = 10
Sample = namedtuple('Sample', 'ms volts amps range mode')      # ms: device clock; mode: CV, CC, OFF


class DPSError(Exception): pass
class LinkLost(DPSError): pass


def find():
    """[(port, model, serial number)], taken from the USB descriptors only; no port is opened."""
    return [(p.device, (p.product or '').split(' ')[0], p.serial_number) for p in list_ports.comports()
            if (p.vid, p.pid) in IDS and p.manufacturer == MAKER]


def png(lines, head):
    _, _, w, h, state = head.split(',')
    w, h, rows = int(w), int(h), []
    for s in lines:
        if s == 'SCR,=': rows.append(rows[-1]); continue
        if not s.startswith('SCR,R,'): raise DPSError('screenshot data is damaged')
        d = binascii.a2b_base64(s[6:]); row = bytearray()
        for n, c in struct.iter_unpack('>BH', d):
            r, g, b = c >> 11, c >> 5 & 63, c & 31
            row += bytes((r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2)) * (n + 1)
        rows.append(bytes(row))
    if len(rows) != h or any(len(r) != 3 * w for r in rows): raise DPSError('screenshot data is damaged')
    part = lambda k, d: struct.pack('>I', len(d)) + k + d + struct.pack('>I', zlib.crc32(k + d))
    return (b'\x89PNG\r\n\x1a\n' + part(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
            + part(b'IDAT', zlib.compress(b''.join(b'\0' + r for r in rows))) + part(b'IEND', b'')), state == 'SLEEP'


class DPS:
    def __init__(self, port=None, serial_number=None, timeout=1.0):
        if port is None:
            got = [f for f in find() if serial_number in (None, f[2])]
            if len(got) != 1:
                raise DPSError('no device found' if not got else 'several devices found, give a serial number: ' + ', '.join(f'{m} {s}' for _, m, s in got))
            port = got[0][0]
        self.port, self.timeout = port, timeout
        self._lock, self._cv = threading.RLock(), threading.Condition()
        self._replies, self._samples = deque(), deque(maxlen=100000)
        self._screen = []
        self._dead = None
        self._guard = None
        try: self._s = serial.Serial(port, 115200, timeout=0.1, write_timeout=timeout, exclusive=True)
        except (OSError, serial.SerialException) as e: raise DPSError(f'cannot open port {port}: {e}') from None
        self._reader = threading.Thread(target=self._read, daemon=True)
        self._reader.start()
        try:
            self._write('\nMEAS:STRE OFF')          # ends a half-typed line and stops a stream left by another program
            time.sleep(0.15)
            self._replies.clear(); self._samples.clear()
            f = self.ask('*IDN?').split(',')
            if len(f) != 4 or f[0] != MAKER: raise DPSError(f'{port}: not this firmware: {",".join(f)}')
            self.model, self.serial, self.version = f[1:]
            if tuple(int(x) for x in re.findall(r'\d+', self.version)[:3]) < (0, 4, 2):
                raise DPSError(f'{self.model}: firmware {self.version}, 0.4.2 or newer is required')
        except BaseException:
            self.close(); raise

    # ---- exchange with the device
    def _read(self):
        buf = b''
        try:
            while not self._dead:
                buf += self._s.read(max(1, self._s.in_waiting))
                *lines, buf = buf.split(b'\n')
                for raw in lines:
                    s = raw.decode('ascii', 'replace').strip()
                    with self._cv:
                        if s.startswith('DATA,'):
                            c = s.split(',')
                            try: self._samples.append(Sample(int(c[1]), float(c[2]), float(c[3]), c[4], c[5]))
                            except (ValueError, IndexError): pass
                        elif s.startswith('SCR,'): self._screen.append(s)
                        elif s: self._replies.append(s)
                        self._cv.notify_all()
        except Exception as e:                      # cable pulled out or port closed
            with self._cv: self._dead = self._dead or str(e) or 'port closed'; self._cv.notify_all()

    def _write(self, line):
        if self._dead: raise LinkLost(f"link lost: {self._dead}")
        try: self._s.write(line.encode('ascii') + b'\n')
        except (OSError, serial.SerialException) as e:
            self._dead = str(e); raise LinkLost(f"link lost: {e}") from None

    def ask(self, line):
        """One command, or several joined with ';'. Returns the reply ('' if there is none); a device error raises DPSError."""
        if '\n' in line or '\r' in line: raise ValueError('one line only')
        with self._lock:
            with self._cv: self._replies.clear()
            self._write(line + ';SYST:ERR?')
            with self._cv:
                if not self._cv.wait_for(lambda: self._replies or self._dead, self.timeout): self._dead = 'the device does not answer'
                if not self._replies: raise LinkLost(f"link lost: {self._dead}")
                r = self._replies.popleft()
        body, _, err = r.rpartition(';')
        code, _, text = err.partition(',')
        if code != '0': raise DPSError(f'{line}: ' + {'-200': 'the device refused: a fault is on its screen, or this model does not support the command', '-203': 'not allowed by the device menu',
                                       '-221': 'not possible right now', '-222': 'out of range'}.get(code, text.strip('"') or err))
        return body

    def close(self):
        self._stop_guard()
        self._dead = self._dead or 'port closed'
        if self._reader is not threading.current_thread(): self._reader.join(1)      # stop the reader first: the OS may hand the same descriptor number to another port
        try: self._s.close()
        except Exception: pass

    def __enter__(self): return self
    def __exit__(self, *_): self.close()

    # ---- actions
    def set(self, volts=None, amps=None):
        """Set voltage (V) and current limit (A); returns the values the device really holds."""
        c = ([f'VOLT {volts:.3f}'] if volts is not None else []) + ([f'CURR {amps:.3f}'] if amps is not None else [])
        if c: self.ask(';'.join(c))
        return self.setpoints()

    def setpoints(self): return tuple(float(x) for x in self.ask('VOLT?;CURR?').split(';'))
    def is_on(self): return self.ask('OUTP?') == '1'
    def reason(self):
        """ON, or why the output is off: NONE KEY PC TIME CHARGE CURRENT LINK FUSE PROGRAM FAIL CAL BATTERY OVP OCP OPP OTP LVP HANG FAST CC."""
        return self.ask('OUTP:REAS?')

    def on(self): self.ask('OUTP ON')
    def off(self): self.ask('OUTP OFF')

    def measure(self):
        """volts, amps, vin, temp; a value the device does not have is nan."""
        return dict(zip(('volts', 'amps', 'vin', 'temp'), (float(x) for x in self.ask('MEAS:ALL?').split(','))))

    def statistics(self): return dict(zip(('min_a', 'mean_a', 'max_a', 'mah', 'mwh', 'seconds'), (float(x) for x in self.ask('MEAS:STAT?').split(','))))
    def reset_statistics(self): self.ask('MEAS:STAT:RES')
    def limits(self): return {k: float(self.ask(f'PROT:{k}?')) for k in ('OVP', 'OCP', 'OPP', 'OTP', 'LVP')}

    def auto_off(self, seconds=None, mah=None, amps=None):
        """Auto-off limits (s, mAh, A); 0 means none; without arguments only reads. The device menu is not changed."""
        c = [f'OUTP:AUTO:{k} {v:.6f}' for k, v in (('TIME', seconds), ('CHAR', mah), ('CURR', amps)) if v is not None]
        if c: self.ask(';'.join(c))
        return dict(zip(('seconds', 'mah', 'amps'), (float(x) for x in self.ask('OUTP:AUTO:TIME?;OUTP:AUTO:CHAR?;OUTP:AUTO:CURR?').split(';'))))

    # ---- watchdog: the device turns the output off if this program disappears
    def guard(self, on_end=None):
        """The device expects to hear from the PC every WATCHDOG_S seconds; a separate thread talks to it while the output is on. on_end() is called when the output has turned off."""
        self._stop_guard()
        self.ask(f'OUTP:WATC {WATCHDOG_S}')
        stop = threading.Event()
        def ping():
            try:
                while not stop.wait(1.0):
                    if self.is_on(): continue
                    with self._lock:
                        if stop.is_set(): return
                        self.ask('OUTP:WATC 0')
                        if on_end: on_end()
                    return
            except DPSError: pass
        self._guard = (stop, threading.Thread(target=ping, daemon=True))

    def guard_start(self): self._guard[1].start()

    def _stop_guard(self):
        g, self._guard = self._guard, None
        if g: g[0].set()

    def unguard(self):
        self._stop_guard()
        self.ask('OUTP:WATC 0')

    def power_on(self, max_seconds, on_end=None):
        """Turn the output on under the watchdog and for max_seconds at most. A shorter time limit already set in the device stays."""
        if not max_seconds > 0: raise ValueError('max_seconds')
        with self._lock:
            before = self.auto_off()['seconds']
            if getattr(self, '_before', None) is None: self._before = before
            limit = min(max_seconds, self._before or max_seconds)
            def ended():
                self._restore()
                if on_end: on_end()
            self.guard(ended)
            try:
                self.auto_off(seconds=limit)
                self.on()
            except DPSError:
                try: self.off()
                finally: self.unguard(); self._restore()
                raise
            self.guard_start()
        return limit

    def _restore(self):
        b, self._before = getattr(self, '_before', None), None
        if b is not None: self.auto_off(seconds=b)

    def power_off(self):
        with self._lock:
            self.off()                              # the output goes off before anything else
            self.unguard(); self._restore()

    @contextmanager
    def powered(self, max_seconds):
        self.power_on(max_seconds)
        try: yield self
        finally: self.power_off()

    # ---- screen
    def screenshot(self):
        """(PNG 320x240, True if the display is asleep). A key press on the device interrupts the transfer; it is then repeated."""
        for _ in range(5):
            with self._cv: self._screen = []
            self.ask('SYST:SCR?')
            with self._cv:
                if not self._cv.wait_for(lambda: self._dead or self._screen and self._screen[-1] in ('SCR,END', 'SCR,ABORT'), 3): raise DPSError('no screenshot received')
                got, self._screen = self._screen, []
            if self._dead: raise LinkLost(f"link lost: {self._dead}")
            if got[-1] == 'SCR,END': return png(got[1:-1], got[0])
            time.sleep(0.3)
        raise DPSError('screenshot interrupted: is someone pressing keys on the device?')

    # ---- stream, 10 samples per second
    def stream(self, on):
        self.ask('MEAS:STRE ' + ('ON' if on else 'OFF'))
        with self._cv: self._samples.clear()

    def take(self):
        """Samples that arrived since the last call; does not wait."""
        with self._cv:
            if self._dead: raise LinkLost(f"link lost: {self._dead}")
            r = list(self._samples); self._samples.clear()
        return r

    def record(self, seconds):
        """Yield samples for `seconds`, counted by the device clock."""
        self.stream(True)
        try:
            first, last = None, time.monotonic()
            while True:
                got = self.take()
                if got: last = time.monotonic()
                elif time.monotonic() - last > 2: raise LinkLost('no samples arrive')
                for s in got:
                    first = s.ms if first is None else first
                    if (s.ms - first) % 2**32 > seconds * 1000: return
                    yield s
                time.sleep(0.05)
        finally:
            if not self._dead: self.stream(False)


def main():
    if len(sys.argv) > 1: sys.exit(__doc__)
    if not find(): sys.exit('no devices found')
    for port, model, number in find():
        try:
            with DPS(port) as p: print(f'{port} {p.model} {p.serial} v{p.version}: set {p.setpoints()}, output {p.reason()}, {p.measure()}')
        except DPSError as e: print(f'{port} {model} {number}: {e}')


if __name__ == '__main__': main()
