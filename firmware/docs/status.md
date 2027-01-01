# What does the firmware do on each model?

For anyone who wants to know what they get before they install it. This page has the table of functions of firmware
0.8.1 for the DPS-150 and the DPS-150P, a list of what is not there, and measured values with the conditions of each
measurement.

## Functions

"yes" means the function is in the firmware for that model. The last column links to the page that describes it.

### On the device

| Function | DPS-150 | DPS-150P | Page |
|---|---|---|---|
| Main screen: voltage, current, power, state `ON`/`OFF` and `CV`/`CC`/`Vin`, setpoints, limits, time, charge and energy | yes | yes | [main screen](use/main-screen.md) |
| Setpoints up to 30 V and 5.1 A, set digit by digit with the knob | yes | yes | [main screen](use/main-screen.md) |
| Memory cells M1–M6: load, save, edit | yes | yes | [main screen](use/main-screen.md) |
| Key lock; **RUN** still turns the output off | yes | yes | [main screen](use/main-screen.md) |
| Key labels on the screen, hold actions with a progress bar | yes | yes | [main screen](use/main-screen.md) |
| Limits: overvoltage, overcurrent, overpower, overheat, input undervoltage; checked every 5 ms on any screen | yes | yes | [protections](use/protections.md) |
| Output off when the measurements stop for 50 ms or the main loop stops for 2 s | yes | yes | [protections](use/protections.md) |
| Hardware overcurrent protection; its threshold follows the overcurrent limit | not there | yes, when the overcurrent limit is below 5.100 A | [protections](use/protections.md#fast-current-protection) |
| Fault screen that names the limit and the value that crossed it | yes | yes | [protections](use/protections.md) |
| Graph of voltage and current over 2, 4 or 8 minutes, with a cursor | yes, current scale from 20 mA | yes, current scale from 10 µA | [graph](use/graph-and-statistics.md) |
| Counters of charge and energy, from 0.001 mAh and 0.001 mWh | yes | yes | [graph](use/graph-and-statistics.md) |
| Statistics: minimum, average and maximum current, time, battery life estimate | yes | yes | [statistics](use/graph-and-statistics.md) |
| Auto off after a time: 1 min to 24 h | yes | yes | [auto off](use/auto-off.md) |
| Auto off at a charge: 40 mAh to 50 Ah | yes | yes | [auto off](use/auto-off.md) |
| Auto off below a current | 5 mA to 1 A | 1 mA to 1 A | [auto off](use/auto-off.md) |
| Fuse: off when the load stays at the current limit | yes | yes | [the fuse](use/auto-off.md#the-fuse) |
| Program: up to 8 voltages by the clock, or on-off cycles | yes | yes | [program](use/program.md) |
| Own OVP and OCP for each memory cell | yes | yes | [main screen](use/main-screen.md) |
| Soft start: 0.5 to 5 s | yes | yes | [soft start](use/auto-off.md#soft-start) |
| Current ranges µA, mA and A, switched automatically | not there: one range | yes | [current ranges](use/current-ranges.md) |
| Current range `A only`; current zero `Measured` | not there | yes | [current ranges](use/current-ranges.md) |
| Calibration on the screen with a multimeter: voltage and current | yes | yes, also the mA and µA ranges | [calibration](use/calibration.md) |
| Return to the factory calibration; the factory table is never written | yes | yes | [calibration](use/calibration.md) |
| USB-PD input voltage | 9, 12, 15, 20 V | 9, 12, 20, 28 V | [settings](use/settings.md) |
| Sound volumes, five alarm sounds, brightness, screen sleep, dark and light theme | yes | yes | [settings](use/settings.md) |
| Screens in English or Russian | yes | yes | [settings](use/settings.md#language) |
| Switches: **RUN** may turn the output on; the PC may turn it on; the PC may turn it off | yes | yes | [settings](use/settings.md) |
| About page and board check | yes | yes | [settings](use/settings.md) |
| Settings kept in the firmware's own flash sector; setpoints saved also while the output is on | yes | yes | [settings](use/settings.md) |
| Note when a PC ground can bypass the current shunt | yes | yes, also for the µA and mA ranges | [safety](safety.md) |

### From a PC

| Function | DPS-150 | DPS-150P | Page |
|---|---|---|---|
| USB serial port with SCPI text commands | yes | yes | [PC](pc/README.md) |
| Set and read setpoints, output, limits, measurements | yes | yes | [SCPI](pc/scpi.md) |
| Current in replies | 4 decimal places of an ampere | 7 decimal places of an ampere | [SCPI](pc/scpi.md) |
| Why the output is off: `OUTP:REAS?` | yes | yes, also `FAST` and `CC` | [SCPI](pc/scpi.md) |
| Output off when the PC goes silent: `OUTP:WATC` | yes | yes | [SCPI](pc/scpi.md) |
| Stream of measurements, 10 lines per second | yes | yes | [SCPI](pc/scpi.md) |
| Screenshot over USB: `SYST:SCR?` | yes | yes | [SCPI](pc/scpi.md) |
| Current range commands: `SENS:CURR:RANG`, `MEAS:CURR:RANG?`, `CAL:IUA`, `CAL:IMA` | not there | yes | [SCPI](pc/scpi.md) |
| Open the bootloader from the PC: `SYST:BOOT` | yes, for the bootloader build with CRC-32 `0x21695B05` | not there | [install](install.md) |
| Python library `pc/dps.py` | yes | yes | [Python](pc/python.md) |
| MCP server `pc/dps_mcp.py` with limits set by a human | yes | yes | [MCP](pc/mcp.md) |

## Not there

- DPS-150P: a command that opens the bootloader. Use the **M** key.
- DPS-150P: a 15 V USB-PD request. DPS-150: a 28 V request.
- A way back to the factory firmware on the DPS-150P, and to the exact factory version on the DPS-150: see
  [recovery.md](recovery.md).
- The debug commands `SYST:DEB:DITH`, `SYST:DEB:RAMP` and `SYST:DEB:SEQ`: they answer with error -200.

## What is tested in 0.8.1

0.8.1 changes only the layout of the main screen. The tests on a real device below were made with 0.8.0 and older.

| What | How |
|---|---|
| Install, start, reading back the flash, factory calibration unchanged | on one DPS-150: 0.5.0 to 0.7.0 copied from Linux. 0.8.0 was installed from the Mac app over the cable, without reading back the flash |
| All functions, both models, both languages | on a PC and with the image in an emulator |
| The checks that compare the C code with opendps150 in Rust (`make test`) | not run for this version |
| Accuracy of voltage, no load | one DPS-150 with the factory calibration, before 0.8.0: 2 to 10 mV below the set value from 3.3 to 5 V, 0.25 to 0.3 % below from 12 to 22 V, by a handheld multimeter |
| Accuracy of current | **not measured yet** |
| Charging a Li-ion cell | one nearly full cell: started from the Mac app, went on with the app closed, ended by itself when the current fell, 397 mAh in 37 minutes |
| Charging an empty Li-ion cell, LiFePO4, NiMH and lead-acid | **not tried on a real battery** |
| Fuse, soft start, program and cycles with a real load | **not tried yet** |
| Anything on a real DPS-150P | **not tried** |
| Return to FNIRSI V1.3 | **not tried**, the file was only compared on a PC |

## Measured values

These values come from the base project, dps-150p-open 0.4.2. The measuring code is the same.

"Display" is what the device shows and reports to the PC. "Multimeter" is a handheld meter with 6000 counts. The
devices use their factory calibration.

### DPS-150P

Voltage, no load:

| Input | Set | Display | Multimeter |
|---|---|---|---|
| 12.14 V | 1 V | 0.982 V | |
| 12.14 V | 3 V | 2.981 V | |
| 12.14 V | 5 V | 4.977 V | 5.015 V |
| 20.18 V | 1 V | 0.989 V | |
| 20.18 V | 5 V | 4.983 V | |
| 20.18 V | 10 V | 9.983 V | |
| 20.18 V | 15 V | 14.985 V | |
| 20.18 V | 18 V | 17.983 V | |

Current limit (CC), the output closed through the multimeter as an ammeter:

| Set | Display | Multimeter |
|---|---|---|
| 5 mA | 4.45 mA | |
| 20 mA | 19.51 mA | |
| 35 mA | 34.56 mA | |
| 50 mA | 49.52 mA | |
| 100 mA | 97.1 mA | |
| 500 mA | 497.3 mA | |
| 1 A | 997.4 mA | 0.998 A |

The same with 20.19 V at the input:

| Set | Display |
|---|---|
| 0.1 A | 0.0968 A |
| 1 A | 0.9970 A |
| 2 A | 1.9974 A |
| 3 A | 2.9975 A |
| 4.8 A | 4.7950 A |

The µA range, input 20.18 V, the only load is the multimeter as a voltmeter (about 10 MΩ):

| Set | Display | Computed for 10 MΩ |
|---|---|---|
| 5 V | 0.3 µA | 0.5 µA |
| 10 V | 0.8 µA | 1.0 µA |
| 15 V | 1.4 µA | 1.5 µA |
| 18 V | 1.6 µA | 1.8 µA |

Times and other values:

| What | Conditions | Result |
|---|---|---|
| Fall of the voltage setpoint | 18 V to 5 V, no load | 0.46 s |
| Overcurrent protection | limit 0.5 A, load current 1 A from switch-on | output off 0.8 s after switch-on |
| Overvoltage protection | limit 4 V, setpoint 5 V | output off within 0.14 s of the command |
| Range changes | mA to A under a rising current; A to mA to µA after the load is removed | the range follows |
| Auto off after a time | 1 min, 5 V, no load | output off after 60.0 s |
| Link watchdog | 10 s (the Python library), the script is killed while the output is on | output off 10 s later, reason `LINK` |

### DPS-150

| What | Conditions | Result |
|---|---|---|
| Voltage | set 1 V to 12 V, no load | display within 6 mV of the setpoint |
| Highest output | input 20.03 V, no load | 19.90 V |
| Fall of the voltage setpoint | 20 V to 5 V, no load, USB-PD source | 0.5 s; the source stays on |
| Current limit (CC) | set 0.1 A to 5 A, the output closed through an ammeter | display within 2.4 mA above the setpoint |
| Overcurrent protection | load current above the limit from switch-on | output off 0.81 s after switch-on |

Next: [safety.md](safety.md), then [getting-started.md](getting-started.md).
