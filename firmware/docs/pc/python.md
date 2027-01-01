# How do I control the device from a Python script?

This page is for someone who writes a Python script for a DPS-150 or DPS-150P with this firmware. It describes the
library `pc/dps.py`: how to install it, every function, and examples you can run. The commands behind the functions
are in [scpi.md](scpi.md). For an AI assistant there is a ready server: [mcp.md](mcp.md).

**Needs:** this firmware, 0.4.2 or newer, on the device, the device connected and its port usable
([README.md](README.md)), Python 3.11 or newer. The commands on this page are for Linux.

> **A PC on the micro-USB port can let load current flow past the shunt.** If the minus of your load is connected to
> the ground of the PC, the current limit and the displayed current are too low. Use a USB isolator.
> See [../safety.md](../safety.md#a-pc-on-the-micro-usb-port-can-let-current-flow-past-the-shunt).

## Install

The library is one file, `pc/dps.py`. It needs the package `pyserial`. In the root of the repository:

```sh
python3 -m venv .venv
.venv/bin/pip install -r pc/requirements.txt
```

To import it, start your script in the folder `pc`, copy `dps.py` next to your script, or name the folder:

```sh
PYTHONPATH=pc .venv/bin/python my_script.py
```

Running the file itself prints the state of every connected device and changes nothing:

```sh
.venv/bin/python pc/dps.py
```

The line it prints is explained in [README.md](README.md#connect-and-say-hello).

## First script

Every example on this page starts the same way: `PORT` is the first argument of the script, or `None`. With `None`
the library finds the only connected device by itself. The outputs shown come from the simulated DPS-150 with a
100 Ω load ([below](#try-it-without-a-device)).

```python
import sys
from dps import DPS

PORT = sys.argv[1] if len(sys.argv) > 1 else None   # None: the only device connected

with DPS(PORT) as p:
    print(p.model, p.version)
    print(p.set(5, 0.1))
    with p.powered(max_seconds=60):
        for s in p.record(1):
            print(s.ms, s.volts, s.amps, s.range, s.mode)
    print(p.reason())
```

```text
DPS-150 0.8.0
(5.0, 0.1)
143933515 5.0 0.05 A CV
143933611 5.0 0.05 A CV
143933713 5.0 0.05 A CV
143933815 5.0 0.05 A CV
143933911 5.0 0.05 A CV
143934013 5.0 0.05 A CV
143934115 5.0 0.05 A CV
143934212 5.0 0.05 A CV
143934313 5.0 0.05 A CV
143934415 5.0 0.05 A CV
143934515 5.0 0.05 A CV
PC
```

The script sets 5 V with a current limit of 0.1 A, turns the output on, prints the measurements of one second and
turns the output off. `PC` is the reason the output is off: the PC turned it off.

## Turn the output on so that it turns off by itself

`on()` only sends `OUTP ON`. If the script then crashes, or the PC freezes, the output stays on.

`powered()` and `power_on()` turn the output on in a way that ends by itself. The output turns off:

| When | How | `reason()` afterwards |
|---|---|---|
| the `with powered(...)` block ends, also by an exception, or you call `power_off()` | the library sends `OUTP OFF` | `PC` |
| `max_seconds` have passed | the device counts the time itself (auto off) | `TIME` |
| the script is gone: killed, PC frozen, cable pulled | the device hears no command for 10 s (link watchdog) | `LINK` |
| a protection trips, or someone presses **RUN** | the device | `OVP`, `OCP`, …, `KEY` |

While the output is on, a background thread of the library asks the device once a second whether the output is
still on. These questions are what keeps the watchdog quiet, so your own code may sleep or compute as long as it
likes. When the thread sees that the output is off, it turns the watchdog off and puts back the time limit the
device had before.

Two things to know:

- If the device already has a shorter time limit (set in its **Output off after** menu row or with `auto_off()`),
  the shorter one stays. `power_on()` returns the limit that is in force.
- If the script is killed, nobody puts the earlier time limit back: the device keeps `max_seconds` as its time limit
  until power-off, a choice in the menu, or the next `auto_off(seconds=...)`.

A script that dies with the output on:

```python
import os, sys
from dps import DPS

PORT = sys.argv[1] if len(sys.argv) > 1 else None

p = DPS(PORT)
p.set(5, 0.1)
p.power_on(max_seconds=600)
print('on:', p.is_on(), flush=True)
os._exit(1)                             # the script dies without turning the output off
```

```text
on: True
```

A second script looks 11 s later:

```python
import sys, time
from dps import DPS

PORT = sys.argv[1] if len(sys.argv) > 1 else None

time.sleep(11)
with DPS(PORT) as p:
    print(p.is_on(), p.reason(), p.auto_off())
```

```text
False LINK {'seconds': 600.0, 'mah': 0.0, 'amps': 0.0}
```

## Reference

### Module

| Name | What it is |
|---|---|
| `find()` | list of `(port, model, serial number)` for every connected device with this firmware. It reads the USB descriptions only and opens no port. The USB ID must be `2E3C:5740` or `1209:0001` (the ID of opendps150) and the manufacturer string `dps150c` |
| `DPS(port=None, serial_number=None, timeout=1.0)` | a connection to one device: see below |
| `Sample` | one measurement of the stream, a named tuple `(ms, volts, amps, range, mode)` |
| `DPSError` | the device refused a command, or the device cannot be found or opened |
| `LinkLost` | a `DPSError`: the device no longer answers, or the port is gone |
| `WATCHDOG_S` | `10`: the watchdog time in seconds that `guard()` and `power_on()` set |
| `png(lines, head)` | turns the `SCR,…` lines of a screenshot into a PNG file; `screenshot()` uses it. Returns `(bytes, asleep)` |
| `main()` | what runs when you start the file: prints the state of every device |

### Opening a device

`DPS(port=None, serial_number=None, timeout=1.0)`

- `port`: the name of the port, for example `'/dev/ttyACM0'`. Without it the library uses `find()`.
- `serial_number`: picks one device when several are connected.
- `timeout`: seconds to wait for a reply.

Opening locks the port for this program, stops a measurement stream that another program may have left on, and
reads `*IDN?`. After that the object has `p.port`, `p.model` (`'DPS-150'` or `'DPS-150P'`), `p.serial` and
`p.version`.

`DPS` is a context manager: `with DPS() as p:` closes the port at the end. Without `with`, call `p.close()`.
Closing the port does not turn the output off.

It raises `DPSError` with one of these texts:

| Text | Cause |
|---|---|
| `no device found` | no port given and `find()` found none |
| `several devices found, give a serial number: …` | no port given and more than one device is connected |
| `cannot open port …` | another program holds the port, or your user may not open it |
| `… not this firmware: …` | the port answers `*IDN?` with something else |
| `…: firmware …, 0.4.2 or newer is required` | the device runs an older version of this firmware: update it ([../install.md](../install.md)) |

A port that opens but does not answer raises `LinkLost` with `link lost: the device does not answer`.

### Setpoints and output

| Method | Returns | What it does |
|---|---|---|
| `set(volts=None, amps=None)` | `(volts, amps)` | sets the voltage in V and the current limit in A; a value left out is not changed. Returns the setpoints the device now holds. It does not turn the output on |
| `setpoints()` | `(volts, amps)` | reads the setpoints |
| `on()` | | turns the output on, with no watchdog and no time limit |
| `off()` | | turns the output off |
| `is_on()` | `True` or `False` | |
| `reason()` | text | `'ON'`, or why the output is off: `NONE`, `KEY`, `PC`, `TIME`, `CHARGE`, `CURRENT`, `LINK`, `FUSE`, `PROGRAM`, `FAIL`, `CAL`, `OVP`, `OCP`, `OPP`, `OTP`, `LVP`, `HANG`, `FAST`, `CC`. The meanings: [scpi.md](scpi.md#why-the-output-is-off) |
| `power_on(max_seconds, on_end=None)` | seconds | turns the output on under the watchdog and with a time limit. Returns the time limit in force. `on_end()` is called, from the background thread, when the output has turned off. `ValueError` if `max_seconds` is not above 0 |
| `power_off()` | | turns the output off, then turns the watchdog off and puts back the earlier time limit |
| `powered(max_seconds)` | context manager | `power_on()` at the start of the `with` block, `power_off()` at its end |
| `auto_off(seconds=None, mah=None, amps=None)` | dict `seconds`, `mah`, `amps` | sets the auto-off limits of the device: time in s, charge in mAh, current in A; `0` means none; a value left out is not changed. Without arguments it only reads. The limits are described in [scpi.md](scpi.md#auto-off) |

### Measurements

| Method | Returns | What it does |
|---|---|---|
| `measure()` | dict `volts`, `amps`, `vin`, `temp` | the latest measurement: output V and A, input V, °C. A value the device does not have is `nan` |
| `statistics()` | dict `min_a`, `mean_a`, `max_a`, `mah`, `mwh`, `seconds` | lowest, mean and highest current, charge, energy and the time the output was on, since the last reset |
| `reset_statistics()` | | sets the counters to zero |
| `limits()` | dict `OVP`, `OCP`, `OPP`, `OTP`, `LVP` | the protection limits in V, A, W, °C, V. Read only |
| `stream(on)` | | turns the stream of measurements on or off and empties the buffer |
| `take()` | list of `Sample` | the samples that arrived since the last call; does not wait. The buffer holds 100000 samples, about 2.8 hours |
| `record(seconds)` | generator of `Sample` | turns the stream on, yields samples for `seconds` of the device clock, turns the stream off. Raises `LinkLost` if no sample arrives for 2 s |
| `screenshot()` | `(png, asleep)` | the picture on the display as the bytes of a PNG file, 320 × 240. `asleep` is `True` when the display is off; the picture is then what it shows when it wakes |

A `Sample` has:

| Field | Meaning |
|---|---|
| `ms` | the clock of the device in milliseconds; it wraps around after 2^32 ms |
| `volts`, `amps` | output voltage and current; the current is in A on both models |
| `range` | `'UA'`, `'MA'` or `'A'`: the current range of this sample; always `'A'` on the DPS-150 |
| `mode` | `'CV'`, `'CC'` or `'OFF'` |

The device sends 10 samples a second and does not wait for the PC: if the PC reads too slowly, samples are missing.
Compare `ms` of neighbours to see a gap.

### Any other command

`ask(line)` sends one line and returns the reply as text, `''` if the command has none. Several commands can be
joined with `;`; their replies come back joined with `;`. The line must not contain a line break (`ValueError`).

After every line the library asks the device for the error code. A failed command raises `DPSError`:

| Code from the device | Text of the exception, after `<line>: ` |
|---|---|
| -200 | starts with `the device refused` |
| -203 | `not allowed by the device menu` |
| -221 | `not possible right now` |
| -222 | `out of range` |
| any other | the text from the device, for example `Undefined header` |

If one command of a line fails, the exception is raised and the replies of the other commands of that line are
lost.

```python
import sys
from dps import DPS, DPSError, LinkLost

PORT = sys.argv[1] if len(sys.argv) > 1 else None

with DPS(PORT) as p:
    for line in ('VOLT 31', 'NOPE', 'SYST:SAVE;VOLT?', 'PROT:OVP?;PROT:OCP?'):
        try:
            print(repr(p.ask(line)))
        except DPSError as e:
            print('DPSError:', e)
```

```text
DPSError: VOLT 31: out of range
DPSError: NOPE: Undefined header
'5.000'
'30.000;5.100'
```

### The watchdog by hand

`power_on()` is built from these three. Use them when you need another order of steps.

| Method | What it does |
|---|---|
| `guard(on_end=None)` | sets the link watchdog of the device to 10 s and prepares the background thread |
| `guard_start()` | starts the thread. It asks `is_on()` once a second. When the output is off it turns the watchdog off, calls `on_end()` and ends |
| `unguard()` | stops the thread and turns the watchdog off |

Call them in this order: `guard()`, `on()`, `guard_start()`. A thread started while the output is still off ends at
once.

```python
import sys, time
from dps import DPS

PORT = sys.argv[1] if len(sys.argv) > 1 else None

with DPS(PORT) as p:
    p.set(5, 0.1)
    p.guard(on_end=lambda: print('the output went off'))
    p.on()
    p.guard_start()
    time.sleep(1)
    print(p.ask('OUTP:WATC?'), p.is_on())
    p.off()
    time.sleep(1.5)                     # the guard thread notices within 1 s
    print(p.ask('OUTP:WATC?'), p.reason())
```

```text
10 True
the output went off
0 PC
```

### When the link breaks

If the device does not answer within `timeout`, or the port disappears, the call raises `LinkLost`. From then on
every call on this object raises `LinkLost`. Make a new `DPS` object to go on.

The methods can be called from several threads: the library sends one line at a time.

## Examples

### Read everything

```python
import sys
from dps import DPS

PORT = sys.argv[1] if len(sys.argv) > 1 else None

with DPS(PORT) as p:
    print('setpoints ', p.setpoints())
    print('is_on     ', p.is_on())
    print('reason    ', p.reason())
    print('measure   ', p.measure())
    print('statistics', p.statistics())
    print('limits    ', p.limits())
    print('auto_off  ', p.auto_off())
```

Run after the first script:

```text
setpoints  (5.0, 0.1)
is_on      False
reason     PC
measure    {'volts': 0.0, 'amps': 0.0, 'vin': 20.0, 'temp': 25.0}
statistics {'min_a': 0.05, 'mean_a': 0.05, 'max_a': 0.05, 'mah': 0.01664, 'mwh': 0.08319, 'seconds': 1.2}
limits     {'OVP': 30.0, 'OCP': 5.1, 'OPP': 150.0, 'OTP': 80.0, 'LVP': 5.0}
auto_off   {'seconds': 0.0, 'mah': 0.0, 'amps': 0.0}
```

The same two scripts on the simulated DPS-150P with a 10 kΩ load show the finer current reading and the range:

```text
DPS-150P 0.8.0
(5.0, 0.1)
144144472 5.0 0.0005 MA CV
144144574 5.0 0.0005 MA CV
…
PC
```

```text
statistics {'min_a': 0.0005, 'mean_a': 0.0005, 'max_a': 0.0005, 'mah': 0.00015, 'mwh': 0.00076, 'seconds': 1.1}
```

### Record to a CSV file

```python
import csv, sys
from dps import DPS

PORT = sys.argv[1] if len(sys.argv) > 1 else None

with DPS(PORT) as p, open('record.csv', 'w', newline='') as f:
    w = csv.writer(f)
    w.writerow(['seconds', 'volts', 'amps', 'range', 'mode'])
    p.set(5, 0.1)
    first = None
    with p.powered(max_seconds=30):
        for s in p.record(2):
            first = s.ms if first is None else first
            w.writerow([f'{(s.ms - first) % 2**32 / 1000:.1f}', s.volts, s.amps, s.range, s.mode])
    print(p.statistics())
```

```text
{'min_a': 0.05, 'mean_a': 0.05, 'max_a': 0.05, 'mah': 0.02921, 'mwh': 0.14604, 'seconds': 2.1}
```

The start of `record.csv`:

```text
seconds,volts,amps,range,mode
0.0,5.0,0.05,A,CV
0.1,5.0,0.05,A,CV
0.2,5.0,0.05,A,CV
0.3,5.0,0.05,A,CV
```

The time column comes from the clock of the device, so it does not depend on how busy the PC is. `% 2**32` keeps it
right when the clock of the device wraps around. To record without touching the output, leave out `set()` and the
`powered()` block: `record()` itself never turns the output on or off.

### Step the voltage and measure

```python
import sys, time
from dps import DPS

PORT = sys.argv[1] if len(sys.argv) > 1 else None

with DPS(PORT) as p:
    p.set(1, 0.05)
    with p.powered(max_seconds=30):
        for volts in (1, 2, 3, 4, 5, 6):
            p.set(volts=volts)
            time.sleep(0.5)
            m = p.measure()
            print(volts, m['volts'], m['amps'], p.ask('OUTP:MODE?'))
```

```text
1 1.0 0.01 CV
2 2.0 0.02 CV
3 3.0 0.03 CV
4 4.0 0.04 CV
5 5.0 0.05 CV
6 5.0 0.05 CC
```

At 6 V the 100 Ω load would take 60 mA. The current limit of 50 mA acts, the voltage stays at 5 V and the mode is
`CC`.

### A time limit and a call when the output turns off

```python
import sys, time
from dps import DPS

PORT = sys.argv[1] if len(sys.argv) > 1 else None

with DPS(PORT) as p:
    p.set(3.3, 0.2)
    limit = p.power_on(max_seconds=2, on_end=lambda: print('the output went off'))
    print('on for at most', limit, 's')
    time.sleep(1)
    print(p.measure())
    time.sleep(2.5)                     # the time limit passes
    print(p.reason())
    p.power_off()
```

```text
on for at most 2 s
{'volts': 3.3, 'amps': 0.033, 'vin': 20.0, 'temp': 25.0}
the output went off
TIME
```

### Auto off without the watchdog

`auto_off()` sets the limits of the device and nothing else. They stay in the device after the script ends, until
power-off or a choice in the menu.

```python
import sys, time
from dps import DPS

PORT = sys.argv[1] if len(sys.argv) > 1 else None

with DPS(PORT) as p:
    p.set(5, 0.1)
    print(p.auto_off(seconds=3))        # stays in the device until power-off or a menu choice
    p.on()
    time.sleep(4)
    print(p.is_on(), p.reason())
    print(p.auto_off(seconds=0))
```

```text
{'seconds': 3.0, 'mah': 0.0, 'amps': 0.0}
False TIME
{'seconds': 0.0, 'mah': 0.0, 'amps': 0.0}
```

> **A battery on the output can feed current back into the device and the source.** Put a diode in series, as the
> vendor's manual says, before you use `auto_off(mah=...)` or `auto_off(amps=...)` to end a charge.
> See [../safety.md](../safety.md#a-battery-on-the-output-can-feed-current-back).

### Save a screenshot

```python
import sys
from dps import DPS

PORT = sys.argv[1] if len(sys.argv) > 1 else None

with DPS(PORT) as p:
    png, asleep = p.screenshot()
    with open('screen.png', 'wb') as f:
        f.write(png)
    print(len(png), 'bytes, display asleep:', asleep)
```

```text
7342 bytes, display asleep: False
```

<img src="../../images/150-pc-screenshot.png" width="320" alt="Main screen of the DPS-150 with the output on: 5.00 V, 0.050 A, 0.25 W, mode CV, and the note Off: 50 s">

*A screenshot taken with `screenshot()` from the simulated DPS-150 while the output was on. Screens are drawn by the
firmware's own code on a PC.*

A key press on the device stops the transfer. `screenshot()` then tries again, up to 5 times, and raises `DPSError`
with `screenshot interrupted: is someone pressing keys on the device?` if none got through. The screenshot does not
change what the display shows.

### The stream without `record()`

```python
import sys, time
from dps import DPS

PORT = sys.argv[1] if len(sys.argv) > 1 else None

with DPS(PORT) as p:
    p.stream(True)
    time.sleep(0.5)
    for s in p.take():
        print(s)
    p.stream(False)
```

```text
Sample(ms=143946214, volts=0.0, amps=0.0, range='A', mode='OFF')
Sample(ms=143946311, volts=0.0, amps=0.0, range='A', mode='OFF')
Sample(ms=143946413, volts=0.0, amps=0.0, range='A', mode='OFF')
Sample(ms=143946515, volts=0.0, amps=0.0, range='A', mode='OFF')
Sample(ms=143946611, volts=0.0, amps=0.0, range='A', mode='OFF')
```

### Several devices

`find()` lists them without opening a port. Open each one by its serial number or by its port:

```python
from dps import DPS, find

for port, model, serial in find():
    print(port, model, serial)

with DPS(serial_number='<serial>') as a, DPS('/dev/ttyACM1') as b:
    print(a.model, a.measure())
    print(b.model, b.measure())
```

`<serial>` is the 24 hex digits that `find()` and `.venv/bin/python pc/dps.py` print. With several devices connected, `DPS()`
without arguments raises `DPSError` and names them.

## Try it without a device

The repository has the device as a PC program: the same firmware code that handles the commands, behind a virtual
serial port, with a resistor as the load. Every output on this page comes from it. It runs on Linux and needs `gcc`,
`make` and `python3`. More about building: [../develop/build.md](../develop/build.md).

1. Build both models:

   ```sh
   cd app
   make build/sim build/sim150p build/flash150p.bin
   ```

2. Start one. The second argument is the load in ohms:

   ```sh
   build/sim ../third_party/opendps150/dps-core/testdata/stock_settings_page.bin 100
   ```

   for the DPS-150, or for the DPS-150P:

   ```sh
   build/sim150p build/flash150p.bin 100
   ```

   It prints the name of its port and keeps running until you stop it with Ctrl+C:

   ```text
   /dev/pts/6
   ```

3. In another terminal, in the root of the repository, give that name to your script as `PORT`:

   ```sh
   PYTHONPATH=pc .venv/bin/python my_script.py /dev/pts/6
   ```

The simulated device has an input of 20 V and a temperature of 25 °C. `find()` and `DPS()` without a port do not
see it: it is not a USB device, so always give the port.

## Known limits

- One program per port. A second `DPS` object on the same port raises `DPSError` with `cannot open port …`.
- `on()` has no protection against a script that stops. Use `powered()` or `power_on()`.
- After a killed script the device keeps the time limit that `power_on()` set, until power-off, a choice in the
  menu, or `auto_off(seconds=...)`.
- The library has no functions for the protection limits (it only reads them), the memory cells, the calibration
  and the sound. Use `ask()` with the commands from [scpi.md](scpi.md).
- The stream gives 10 samples a second; a faster one is not there.

Next: [scpi.md](scpi.md) for every command, [mcp.md](mcp.md) for an AI assistant.
