# Open firmware for the FNIRSI DPS-150 and DPS-150P

Firmware in C that replaces the factory firmware of two bench power supplies, the FNIRSI DPS-150 and the FNIRSI
DPS-150P, with a Python library and an MCP server to control the device from a PC. The project is not made or
supported by FNIRSI: you install and use it at your own risk.

It is based on [dps-150p-open](https://github.com/mykobzar/dps-150p-open) 0.4.2 by Mykola Kobzar. Version 0.5.0 adds
battery charging, a fuse, soft start, a program of steps, on-off cycles, Russian screens and the factory USB protocol:
[CHANGELOG.md](CHANGELOG.md). It has been installed on one DPS-150 and never run on a DPS-150P:
[what is tested](docs/status.md#what-is-tested-in-050).

| | |
|---|---|
| <img src="images/150-main-cv.png" width="320" alt="Main screen of the DPS-150: output on, CV, 12.00 V, 0.960 A, 11.52 W, setpoints 12.00 V and 2.000 A, limits, time, charge and energy"> | <img src="images/150p-main-ua.png" width="320" alt="Main screen of the DPS-150P: output on, CV, 5.00 V, 123.4 µA, 0.617 mW"> |
| DPS-150: the main screen | DPS-150P: the same screen with a load of 123.4 µA |

*Screens are drawn by the firmware's own code on a PC.*

## Getting started

You need the device, a PC and a micro-USB cable that carries data.

**1. Download the file for your model.** The model name is printed on the case.

| Your device | Download |
|---|---|
| **DPS-150P** | no 0.5.0 file yet, see [Firmware files](release/README.md) |
| **DPS-150** | **[Download DPS-150.bin](https://github.com/xdevapp/dps-150/releases/download/firmware-v0.5.0/DPS-150.bin)** |

> **Before you copy the file**
>
> - **Copy from Windows or Linux, not from macOS** ([why](docs/install.md#not-from-macos)).
> - **The way back:** DPS-150 to FNIRSI V1.3, not to the version it came with. DPS-150P: none.
> - **Take the file for your own model, and do not rename it.**
> - **Do not unplug the cable while the file is copied.**
>
> Why, and the other risks: [docs/safety.md](docs/safety.md).

**2. Unplug everything** from the device: the power, the USB cable and anything on the output. Leave the power and
the output unplugged until the end.

**3. Hold the key and plug in the micro-USB cable from the PC.** Keep the key down until the PC shows a new USB
disk.

| Your device | Key to hold | USB disk that appears |
|---|---|---|
| **DPS-150P** | **M** | `DPS-150P` |
| **DPS-150** | **Home** (the key with a house) | `DPS-150` |

**4. Copy the downloaded file onto that disk.** The file is named like the disk. If the names differ, stop: it is
the file for the other model.

**5. Wait and do not touch the cable.** The disk disappears and the device restarts by itself. You see the main
screen. Done: unplug the micro-USB cable and use the device.

No disk in step 3? The key was not down when the cable went in, or the cable has no data wires. Unplug it and
do step 3 again. Anything else: [docs/install.md](docs/install.md#if-something-goes-wrong).

The same steps in more detail: [docs/getting-started.md](docs/getting-started.md).

**More on this page:** [Documentation](#documentation) · [What you get](#what-you-get-on-each-device) ·
[Features](#features) · [Compared with the factory firmware](#compared-with-the-factory-firmware) ·
[Safety](#safety)

## Documentation

| Topic | Pages |
|---|---|
| **Install** | [Getting started](docs/getting-started.md) · [Installation](docs/install.md) · [Firmware files](release/README.md) · [Safety](docs/safety.md) · [Way back and recovery](docs/recovery.md) |
| **Use** | [Main screen and keys](docs/use/main-screen.md) · [Charging](docs/use/charging.md) · [Program and cycles](docs/use/program.md) · [Protections](docs/use/protections.md) · [Current ranges](docs/use/current-ranges.md) · [Graph and statistics](docs/use/graph-and-statistics.md) · [Auto off](docs/use/auto-off.md) · [Calibration](docs/use/calibration.md) · [Settings](docs/use/settings.md) |
| **Control from a PC** | [Overview](docs/pc/README.md) · [SCPI commands](docs/pc/scpi.md) · [Python library](docs/pc/python.md) · [MCP server](docs/pc/mcp.md) |
| **Hardware** | [DPS-150](docs/hardware/dps150.md) · [DPS-150P](docs/hardware/dps150p.md) |
| **Factory firmware** | [How it works](docs/hardware/factory-firmware.md) · [Its shortcomings](docs/hardware/factory-firmware-issues.md) |
| **Development** | [Build and check](docs/develop/build.md) · [Internals](docs/develop/internals.md) |
| **State of the project** | [What works on which device](docs/status.md) · [Changes](CHANGELOG.md) |

The same list with a short description of each page: [docs/README.md](docs/README.md).

## What you get on each device

| | DPS-150 | DPS-150P |
|---|---|---|
| Firmware file | [`DPS-150.bin`](https://github.com/xdevapp/dps-150/releases/download/firmware-v0.5.0/DPS-150.bin) | `DPS-150P.bin` ([Firmware files](release/README.md)) |
| Setpoints | up to 30 V and 5.1 A | up to 30 V and 5.1 A |
| Current on the screen | amperes, in steps of 1 mA | µA, mA or A, chosen automatically; steps of 0.1 µA in the µA range |
| Power on the screen | watts, in steps of 10 mW | from mW with steps of 1 µW up to watts |
| Finest scale of the current graph | 20 mA full scale | 10 µA full scale |
| Overcurrent protection | in the firmware, every 5 ms | in the firmware, every 5 ms; also in hardware, when the overcurrent limit is below 5.100 A ([details](docs/use/protections.md#fast-current-protection)) |
| Auto off below a current | from 5 mA | from 1 mA |
| Calibration on the screen | voltage, current | voltage, current, the mA range, the µA range |
| USB-PD input voltage | 9, 12, 15 or 20 V | 9, 12, 20 or 28 V |
| Open the bootloader | **Home** key, or the command `SYST:BOOT` | **M** key |
| Everything else in [Features](#features) | yes | yes |

The full table of functions for each model, and measured values:
[docs/status.md](docs/status.md).

## Features

### The main screen and the keys

Voltage, current and power in large digits; the state `ON`/`OFF` and `CV`/`CC`; the setpoints and the limits; the
time the output is on; charge and energy. You change a setpoint digit by digit with the knob. The labels at the bottom
of the screen always name what each key does now. **RUN** turns the output on when you release it and off at the
moment you press it, on any screen. After power-up the output is always off.

| | |
|---|---|
| <img src="images/150-main-cc.png" width="320" alt="Main screen in current limit: ON, CC, 8.00 V, 2.000 A, 16.00 W, with an orange bar under the current"> | <img src="images/150-cells.png" width="320" alt="Memory cells screen: M3 selected, columns Now 12.34 V 2.500 A and M3 5.00 V 1.000 A, the line Nothing changes before Load., keys Back, Save, left, right, Load"> |
| The current limit holds the current: `CC` | Memory cells M1–M6: compare, then load, save or edit |

More: [docs/use/main-screen.md](docs/use/main-screen.md).

### Protections

Limits for overvoltage, overcurrent, overpower, overheat and input undervoltage. They are checked every 5 ms on any
screen, also in the menus. The output also goes off when the measurements stop for 50 ms or the main loop stops for
2 s. The fault screen names the limit and the value that crossed it. The DPS-150P adds its hardware overcurrent
protection. Its threshold follows the overcurrent limit you set. It has a threshold only when that limit is below
5.100 A; 5.100 A is the value the limit has at first.

<img src="images/150-fault-ocp.png" width="320" alt="Fault screen: OCP, OCP: output off, 5.012 A is over the 5.000 A limit, keys Menu and Reset">

*The fault screen after the overcurrent limit trips.*

More: [docs/use/protections.md](docs/use/protections.md).

### Microamperes on the DPS-150P

The DPS-150P measures current in three ranges: µA, mA and A. The firmware switches between them by itself and shows
the reading in the unit of the range, down to 0.1 µA. The output always turns on in the A range. You can fix the range
to `A only` and measure the zero of the low ranges.

| | |
|---|---|
| <img src="images/150p-main-ma.png" width="320" alt="DPS-150P main screen in the mA range: 5.00 V, 12.34 mA, 61.70 mW"> | <img src="images/150p-graph-ua.png" width="320" alt="DPS-150P graph: 5.00 V and a current that pulses between about 25 µA and 35 µA, current axis marked 25µ and 50µ, span 02:00"> |
| The mA range | The graph of a load that pulses around 30 µA |

More: [docs/use/current-ranges.md](docs/use/current-ranges.md).

### Graph, counters and statistics

A graph of voltage and current over the last 2, 4 or 8 minutes, with a cursor. Counters of charge and energy, from
0.001 mAh and 0.001 mWh. A statistics screen with the minimum, average and maximum current, and an estimate of how
long a battery of the capacity you choose lasts with this load.

| | |
|---|---|
| <img src="images/150-graph-cursor.png" width="320" alt="Graph over 8 minutes: voltage steps between 12 V and about 5 V, current up to 2 A, a cursor at 02:00 showing 12.00 V and 0.462 A"> | <img src="images/150p-stats.png" width="320" alt="Statistics screen of the DPS-150P: Minimum 20.0 µA, Average 2.99 mA, Maximum 0.030 A, Time 1.6 min, Battery 220 mAh, Lasts 73.6 h"> |
| The graph with the cursor | Statistics: a 220 mAh battery lasts 73.6 h with this load |

More: [docs/use/graph-and-statistics.md](docs/use/graph-and-statistics.md).

### Auto off

The output turns off by itself after a time (1 min to 24 h), at a charge (40 mAh to 50 Ah), or when the current falls
below a value. Use it as a timer or to end a charge.

| | |
|---|---|
| <img src="images/150p-auto-menu.png" width="320" alt="System page of the DPS-150P with the rows USB-PD input 28 V, Calibration Factory, Output off after Never, Output off at Never, Output off below Never, Current range Auto"> | <img src="images/150-auto-time.png" width="320" alt="Main screen with the output off and the note Auto off: 5 min passed"> |
| The three auto-off rows of the **System** page | After the time has passed |

More: [docs/use/auto-off.md](docs/use/auto-off.md).

### Calibration on the screen

The device leads you through the points; you type in what your multimeter shows. Nothing changes before you save.
Your calibration is kept apart from the factory one: the factory table is never written, and **Restore factory**
returns to it.

<img src="images/150p-cal-volt-entry.png" width="320" alt="Voltage calibration, point 2 of 6: Meter shows 4.525 V with one digit marked, Set 4.50 V, This unit shows 4.477 V, keys Cancel, left, right, Next">

*Voltage calibration: the reading of the multimeter is entered with the knob.*

More: [docs/use/calibration.md](docs/use/calibration.md).

### Settings

Volumes of the key sound, the melodies and the alarm; five alarm sounds; brightness; screen sleep; a dark and a light
theme; English or Russian; the USB-PD input voltage; switches for what may turn the output on: the **RUN** key, the PC. Settings are
kept in the firmware's own flash sector. More: [docs/use/settings.md](docs/use/settings.md).

### Control from a PC

The micro-USB port is a USB serial port with SCPI text commands:

```text
VOLT 5;CURR 0.1;VOLT?;CURR?
5.000;0.100
```

- Commands for setpoints, the output, limits, measurements, statistics, auto off and calibration. `OUTP:REAS?` tells
  why the output is off. A stream sends 10 measurements per second. `SYST:SCR?` sends a screenshot.
  [docs/pc/scpi.md](docs/pc/scpi.md)
- A Python library, `pc/dps.py`. With `powered()` the output turns off by itself when the script ends or dies.
  [docs/pc/python.md](docs/pc/python.md)
- An MCP server, `pc/dps_mcp.py`, for AI assistants. A human sets the limits in a file and confirms every switch-on.
  [docs/pc/mcp.md](docs/pc/mcp.md)

The firmware also answers the binary protocol of the factory firmware: [docs/pc/fnirsi-protocol.md](docs/pc/fnirsi-protocol.md).
The PC program of FNIRSI itself has not been tried.

## Compared with the factory firmware

The rows compare this firmware with the factory firmware V1.6 of the DPS-150P.

| | Factory firmware | This firmware |
|---|---|---|
| Voltage on the screen | within 0.05 V of the setpoint the setpoint is shown in place of the measurement | always the measurement |
| Protections | checked every 500 ms, and only on the main screen and the graph | checked every 5 ms on any screen |
| Threshold of the hardware overcurrent protection | set at power-up only | follows the overcurrent limit, when the limit is below 5.100 A |
| Firmware that stops running | the output stays on | the output goes off after 50 ms without measurements or 2 s without the main loop |
| Setpoints from the PC | not range-checked | above 30 V or 5.1 A: error -222 |

The evidence for each row and the full list:
[docs/hardware/factory-firmware-issues.md](docs/hardware/factory-firmware-issues.md).
The limits of this firmware: [docs/status.md](docs/status.md).

## Status

The firmware runs on the DPS-150 and the DPS-150P. On both models it shows and sets voltage and current, protects,
draws the graph, counts, turns off by itself, calibrates and talks to a PC; on the DPS-150P it also switches the
current ranges and uses the hardware overcurrent protection (when the overcurrent limit is below 5.100 A). The table,
the measured values and what version 0.5.0 was tested on: [docs/status.md](docs/status.md).

## Safety

- DPS-150P: there is no way back to the factory firmware. DPS-150: only to FNIRSI V1.3. Use the file for your model.
- A PC on the micro-USB port can let load current flow past the shunt: the current limit and the displayed current
  are then too low. Use a USB isolator.
- A battery on the output can feed current back into the device and the source. Put a diode in series.
- Do not feed the device from two inputs at once. Treat 30 V as the highest input voltage.
- The MCP server guards against mistakes, not against bypass: a program with access to the port controls the device
  without it.

All of it, with the reasons: [docs/safety.md](docs/safety.md).

## Repository layout

| Path | What |
|---|---|
| `app/core/` | the logic: calibration, measurements, protections, settings, commands; no hardware access |
| `app/hw/` | the hardware: start-up, ADC, power stage, flash, USB |
| `app/ui/` | the screens and the keys |
| `app/tests/` | the checks that run on a PC, and the device simulated on a PC |
| `app/third_party/tinyusb/` | the USB stack |
| `fnui/` | the drawing library and the fonts |
| `pc/` | the Python library and the MCP server |
| `third_party/opendps150/` | the part of opendps150 that the checks compare this code with |
| `release/` | where the prebuilt file is, and its checksum |
| `docs/`, `images/` | the documentation and its pictures |

How to build and check: [docs/develop/build.md](docs/develop/build.md).

## Licences

The code and the documentation of this project are under the MIT licence: [LICENSE](LICENSE). The parts that come
from other projects, with their licences: [THIRD_PARTY.md](THIRD_PARTY.md).

## Credits and related projects

- [dps-150p-open](https://github.com/mykobzar/dps-150p-open) by Mykola Kobzar, the base of this firmware (MIT).
- [opendps150](https://github.com/nerdmaennchen/opendps150), open firmware for the DPS-150 in Rust. The C code in
  `app/` is a port of it; the board pinout, the calibration format and the power sequence come from that project.
- [JOY-IT-PSM01-rebuilt](https://github.com/1ennard/JOY-IT-PSM01-rebuilt), firmware in C for the twin device Joy-it
  JT-PSM01.
- [sunsided/fnirsi](https://github.com/sunsided/fnirsi), an analysis of the firmware of the related FNIRSI IPS3608.
- [Philipp-IoT/fnirsi_protocol](https://github.com/Philipp-IoT/fnirsi_protocol), a description of the factory
  protocol.
- [TinyUSB](https://github.com/hathach/tinyusb), the USB stack.
- Board pictures and measurements published by others:
  [Curious Scientist](https://www.youtube.com/watch?v=H3nD1R0gRrA) (DPS-150P),
  [mysku](https://mysku.club/blog/aliexpress/101206.html) (DPS-150), the
  [EEVblog thread](https://www.eevblog.com/forum/testgear/new-miniature-programmable-dc-power-supply-fnirsi-dps-150/).
- Programs for the factory protocol, such as [cho45/fnirsi-dps-150](https://github.com/cho45/fnirsi-dps-150),
  [dps150tool](https://github.com/svenk123/dps150tool) and
  [DPS-150-python-library](https://github.com/KochC/DPS-150-python-library), work with the factory firmware only.
