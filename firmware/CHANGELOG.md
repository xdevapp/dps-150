# What does each version contain?

For someone who takes a prebuilt file or updates. Each entry lists what the firmware of that version does. Where the
file is: [release/](release/README.md). Up to 0.4.2 this is the history of the base project, dps-150p-open.

## 0.8.1

- The key labels are always on the main screen. Before, power, charge and energy took their place 3 s after a key press;
  now these have a row of their own.

## 0.8.0

- A program on a PC can start a charge that the device runs by itself, with its own voltage, current and stops: it goes
  on when the program is closed or the cable is pulled out. New register `ED` of the
  [FNIRSI protocol](docs/pc/fnirsi-protocol.md#registers-of-this-firmware). The Mac app uses it, and through the Mac the
  iPad and the iPhone.

## 0.7.0

- The Mac app can install a new firmware over the serial port, without the key and without the disk. An update that was
  interrupted continues after the cable is connected again. DPS-150 only. See
  [install.md](docs/install.md#update-from-the-mac-app).

## 0.6.0

- A program on a PC can set and run what 0.5.0 added: fuse, soft start, program, on-off cycles and the limits of a
  memory cell. New [registers of the FNIRSI protocol](docs/pc/fnirsi-protocol.md#registers-of-this-firmware); the apps
  for the Mac, iPad and iPhone use them.
- Fixed: when the output did not switch on in the middle of a program, the reason was given as `PROGRAM`, not `FAIL`.

## 0.5.0

- Fuse: the output goes off when the load stays at the current limit for 0.2 to 3 s. Off by default.
- Soft start: the voltage rises from 0 V in 0.5 to 5 s. Off by default.
- Program: up to 8 voltages, each for its own time, repeated as many times as needed.
- On-off cycles with their own on and off times, for relays and for power-cycling a device.
- A memory cell can carry its own OVP and OCP. Cells without them work as before.
- Russian screens: **Menu** > **System** > **Language**. English by default.
- The statistics show the resistance of the load. With a timer set, the main screen shows the time that is left.
- Compared with 0.4.2 also: charging of batteries, the factory USB protocol, OVP that follows the voltage, status-colour
  screens, screen sleep with the output on.

## 0.4.2

Firmware for the DPS-150 (`DPS-150.bin`) and the DPS-150P (`DPS-150P.bin`), the Python library `pc/dps.py` and the MCP
server `pc/dps_mcp.py`.

### Screen and keys

- Main screen with voltage, current and power, the state `ON`/`OFF` and `CV`/`CC`/`Vin`, setpoints, limits, time,
  charge and energy.
- Setpoints up to 30 V and 5.1 A, edited digit by digit with the knob.
- Memory cells M1–M6: load, save, edit.
- Key lock. **RUN** turns the output off at the moment of the press, also when the keys are locked.
- Key labels on the screen; hold actions with a progress bar.
- Dark and light theme, 14 brightness steps, screen sleep.

### Protections

- Limits for overvoltage, overcurrent, overpower, overheat and input undervoltage, checked every 5 ms on any screen.
- Output off when the measurements stop for 50 ms or the main loop stops for 2 s.
- DPS-150P: hardware overcurrent protection whose threshold follows the overcurrent limit, when that limit is below
  5.100 A; output off when the current limit does not hold.
- Fault screen that names the limit and the value that crossed it.
- The voltage setpoint falls no faster than 50 V/s.

### Graph and statistics

- Graph of voltage and current over 2, 4 or 8 minutes, with a cursor.
- Counters of charge and energy.
- Statistics: minimum, average and maximum current, time, and how long a battery of 40 mAh to 50 Ah lasts.

### Auto off

- Output off after a time (1 min to 24 h), at a charge (40 mAh to 50 Ah), or below a current (DPS-150: from 5 mA;
  DPS-150P: from 1 mA; up to 1 A).

### Current ranges (DPS-150P)

- Ranges µA, mA and A, switched automatically; readings in the unit of the range.
- **Current range**: `Auto` or `A only`. **Current zero**: `Factory` or `Measured`.

### Calibration

- Calibration on the screen with a multimeter: voltage and current; on the DPS-150P also the mA and µA ranges.
- Your own calibration is kept in the firmware's own flash sector. The factory table is never written;
  **Restore factory** returns to it.

### Settings

- Key sound, melody volume, alarm volume, five alarm sounds.
- USB-PD input voltage: 9, 12, 15 or 20 V on the DPS-150; 9, 12, 20 or 28 V on the DPS-150P.
- Switches for what may turn the output on and off: the **RUN** key, the PC.
- About page and board check.

### PC

- USB serial port with SCPI text commands; USB ID `2E3C:5740`, manufacturer string `dps150c`.
- Commands for setpoints, output, limits, measurements, statistics, auto off, calibration, sound, USB-PD and saving.
- `OUTP:REAS?` tells why the output is off. `OUTP:WATC` turns the output off when the PC goes silent.
- `MEAS:STRE ON` sends 10 measurements per second. `SYST:SCR?` sends a screenshot.
- DPS-150: `SYST:BOOT` opens the factory bootloader.
- Python library `pc/dps.py`.
- MCP server `pc/dps_mcp.py` with nine tools; a human sets the limits and confirms every switch-on.
