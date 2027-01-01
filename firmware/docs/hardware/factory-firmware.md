# How does the factory firmware behave?

For people who study these devices or write another firmware for them. This page describes the behaviour of the
factory firmware **V1.6 of the DPS-150P** (board V0.7) and what is known about the firmware of the DPS-150 and of its
twin, the Joy-it JT-PSM01 (V1.0.1): the PC protocol, the bootloader, the flash formats and the handling of the power
stage. It contains no code of the manufacturer.

Facts about the DPS-150 come from the files that Joy-it publishes for the JT-PSM01 and from the opendps150 project.

Every table has an **Evidence** column:

| Value | Meaning |
|---|---|
| `seen in the firmware` | follows from the program of the factory firmware or of the bootloader |
| `measured on the test unit` | observed on a device |
| `reported by others` | published by the manufacturer, by Joy-it or by another project; the source is named |

What these facts mean for you as a user is on a separate page: [factory-firmware-issues.md](factory-firmware-issues.md).

## PC protocol

The factory firmware is a USB serial device (CDC) with the ID `2E3C:5740`. It speaks a binary protocol. This
firmware uses the same USB ID, has text commands ([../pc/scpi.md](../pc/scpi.md)) and answers the factory protocol as
well ([../pc/fnirsi-protocol.md](../pc/fnirsi-protocol.md)).

Sources: the protocol description that Joy-it publishes on the
[JT-PSM01 product page](https://joy-it.net/products/JT-PSM01), and the formal description in
[Philipp-IoT/fnirsi_protocol](https://github.com/Philipp-IoT/fnirsi_protocol).

A frame is: direction, command, register, length, data, checksum.

- Direction: `F1` from the PC, `F0` from the device.
- Checksum: (register + length + all data bytes) modulo 256.
- Example, read the input voltage: the PC sends `F1 A1 C0 01 00 C1`, the device answers `F0 A1 C0 04`, four bytes of
  a little-endian float, and the checksum.

| Command | Meaning | Evidence |
|---|---|---|
| `C1` | data 1: open the PC connection; data 0: close it | reported by others (Joy-it) |
| `A1` | read a register | reported by others (Joy-it) |
| `B1` | write a register | reported by others (Joy-it) |
| `C0` | data other than 0: restart into the bootloader | seen in the firmware (DPS-150P V1.6) |

| Register | Value | Type | Access |
|---|---|---|---|
| `C0` | input voltage | float | read |
| `C1`, `C2` | voltage and current setpoint | float | read, write |
| `C3` | output voltage, current, power | 3 floats | read |
| `C4` | temperature | float | read |
| `C5`-`D0` | memory cells 1 to 6 (voltage, current) | float | read, write |
| `D1`-`D5` | limits OVP, OCP, OPP, OTP, LVP | float | read, write |
| `D6`, `D7` | brightness, volume | byte | read, write |
| `D8` | charge and energy counting on or off | byte | read, write |
| `D9`, `DA` | charge, energy | float | read |
| `DB` | output on | byte | read, write |
| `DC` | 0 no fault, 1 OVP, 2 OCP, 3 OPP, 4 OTP, 5 LVP | byte | read |
| `DD` | 0 constant current, 1 constant voltage | byte | read |
| `E1` | device address | byte | read |
| `E2`-`E8` | upper bounds of the setpoints and limits | float | read |

On the DPS-150P V1.6:

| Fact | Evidence |
|---|---|
| The frame and the registers are the same as on the DPS-150. | seen in the firmware |
| Reading register `FF` returns all values in one reply. | seen in the firmware |
| That reply is 139 bytes long. The current in register `C3` has a resolution finer than 1 mA. | reported by others ([sunsided/fnirsi](https://github.com/sunsided/fnirsi)) |
| The current setpoint has a step of 1 mA; µA and mA are only measured. | reported by others (manufacturer's manual: set resolution of the current 1 mA) |
| All commands except `C1` work only while the PC connection is open. | seen in the firmware |
| While the PC connection is open, key presses are ignored. | seen in the firmware; also in the manufacturer's manual |
| Written setpoints are taken without a bounds check. | seen in the firmware |
| Command `C0` sets the first byte of the settings sector to 1, saves and restarts; the bootloader sees the 1 and stays active. | seen in the firmware |

## Bootloader of the DPS-150P

The bootloader occupies `0x08000000`-`0x080077FF` and shows the device as a USB disk (FAT16, label `DPS-150P`).
Everything in this table: seen in the firmware.

| Topic | Behaviour |
|---|---|
| Entry | The bootloader stays active if the first byte of the settings sector (`0x0803F800`) is 1, or if the **M** key is held at power-on. Otherwise it starts the application. |
| Start of the application | It takes the stack pointer and the entry address from `0x08007800` and `0x08007804` and jumps. It does not check the content. |
| Leaving without an update | Holding **RUN** for 50 ms in update mode starts the application that is already in the flash. Nothing is written. |
| Files it takes | A file with the extension `BIN` or `bin`, or any file whose first two words look like a vector table. |
| Write address | `0x08007800`. **Exception: if the file name starts with `A` followed by six hexadecimal digits in capitals, these digits are taken as the offset from `0x08000000`** (allowed from `0x7800` to the end of the flash). A file named `A03F000.BIN` is written over the factory calibration. |
| Erasing | Each 2 KB sector is erased when the writing reaches its start. Sectors that the image does not cover stay as they are. |
| Size | There is no check that the image ends below the calibration sector: a file larger than 227 328 bytes, written from `0x08007800`, reaches `0x0803F000`. |
| Verification | Every written block is compared with the source; a difference ends with the state "Failed". There is no checksum or signature of the whole image and no check that the image is for this device. |
| After every update | The bootloader reads the settings sector `0x0803F800`, erases it and writes it back with the first two bytes set to 0. The factory firmware then treats its settings as absent and starts as on first use. The calibration sector `0x0803F000` is not touched. |
| Update mark | The sector at `0x08007000`, inside the bootloader area, is erased at the start of every update and gets a mark at the end. The bootloader code (`0x08000000`-`0x08006FFF`) is never written. |
| Interrupted update | The application is incomplete; the bootloader code stays intact. Hold **M** at power-on and copy the file again. |
| Pins | The bootloader sets up only the **M** and **RUN** keys, the backlight, the display and the UART. The pins of the power stage and of the range switches stay inputs: the board alone holds their levels. |

What this means when you install: [../install.md](../install.md).

## Bootloader of the DPS-150

| Fact | Evidence |
|---|---|
| It occupies `0x08000000`-`0x080077FF`; the application starts at `0x08007800`. | reported by others (opendps150) |
| It stays active when **Home** is held at power-on, or when the low byte of the first half-word of the settings page (`0x0803FC00`) is not 0. | reported by others (opendps150) |
| It accepts an image that is not the manufacturer's; it does not check whom the image is for. | measured on the test unit |
| It erases the sectors that the image covers. It also erases the last sector, `0x0803F800`, and writes the same contents back; the factory calibration in that sector is the same after an update. | seen in the firmware; contents measured on the test unit |
| The build on the test unit has the CRC-32 `0x21695B05` (area `0x08000000`, 0x7800 bytes), the same as the build that opendps150 supports. | measured on the test unit |

## Flash formats

Neither page has a checksum. All numbers are little-endian; "float" is a 32-bit IEEE 754 number. A calibration pair
is (k, d) of a line y = x * k + d.

### DPS-150: settings and calibration page

400 bytes at `0x0803FC00`. Evidence: reported by others (opendps150); this firmware reads the page of the test unit
with the same layout (`stock_parse` in `app/core/stock.c`).

| Offset | Content |
|---|---|
| 0 | 16-bit word; low byte not 0 = stay in the bootloader |
| 2 | 53 floats, numbered from 0 below |
| floats 0-4 | limits OVP, OCP, OPP, OTP, LVP |
| floats 5-6 | voltage and current setpoint |
| floats 7-14 | four single pairs: current reading, voltage reading, current setpoint, voltage setpoint |
| floats 15-20 | voltage reading: three pairs |
| floats 21-26 | voltage setpoint: three pairs (PWM steps per volt) |
| floats 27-32 | current reading: three pairs |
| floats 33-38 | current setpoint: three pairs (PWM steps per ampere) |
| floats 41-52 | memory cells M1 to M6 (voltage, current) |

The segment bounds are not stored: 5 V and 15 V for voltage, 2 A and 3 A for the current setpoint.

### DPS-150P: calibration page

At `0x0803F000`. Evidence: seen in the firmware.

| Offset | Content |
|---|---|
| `0x00` | 16-bit word: 1 = the µA and mA ranges are calibrated |
| `0x02` | 16-bit word: 1 = the main calibration is valid |
| `0x04` | four single pairs: current reading, voltage reading, current setpoint, voltage setpoint |
| `0x24` | voltage reading: three pairs |
| `0x3C` | voltage setpoint: three pairs |
| `0x54` | current reading, A range: three pairs (the firmware uses the first two) |
| `0x6C` | current setpoint: three pairs |
| `0x84` | two floats that are not used |
| `0x8C` | µA range: one pair |
| `0x94` | mA range: one pair |

The segment bounds are not stored: 5 V and 15 V for voltage, 2 A and 3 A for the current setpoint. The two segments
of the current reading meet at 0.5127 V on PA3, about 1 A. If the low ranges are not marked as calibrated, the
firmware uses built-in nominal pairs for them.

### DPS-150P: settings page

At `0x0803F800`, written as 400 bytes. Evidence: seen in the firmware.

| Offset | Content |
|---|---|
| 0 | low byte: 1 = stay in the bootloader; high byte: `0x66` once the settings are valid |
| 2 | floats: limits OVP, OCP, OPP, OTP, LVP; voltage and current setpoint; six memory cells (voltage, current) |
| after the floats | language and interface style; counter switch, brightness and volume; number of the selected memory cell |

Defaults: 30 V, 5.1 A, 150 W, 80 °C, 4.8 V. The page is written 15 s after a setpoint changes, at once when a menu
setting changes, and when the PC connection opens or closes.

This firmware reads both pages and never writes them. Its own format:
[../develop/internals.md](../develop/internals.md).

## Power stage of the DPS-150P

The pin names are those of [dps150p.md](dps150p.md). Evidence for this whole section: seen in the firmware.

| Event | Order |
|---|---|
| Turn-on | PB11 = 1, clock on PA1 to 50 %, wait 1 ms, VSET to the setpoint, ISET to the setpoint, PB8 = 1, PB12 = 1 |
| Turn-off | VSET to the value for 0 V, ISET to 600 steps, clock to 0, PB11 = 0, PB8 = 0, PB12 = 0 |
| Turn-off by a protection | PB12 = 0, PB11 = 0, clock to 0, PB8 = 0; VSET and ISET keep the setpoints |
| Voltage setpoint lowered by 3 V or more with the output on | VSET changes at once; the clock and PB8 are off for 80 ms, on for 50 ms, off for 100 ms, then on |

- There is no ramp at turn-on.
- **RUN** lowers the voltage setpoint to the input voltage minus 0.2 V before turn-on, without a message, if the
  setpoint is higher.
- PB8 is 1 while the measured output voltage is above 0.2 V and 0 below it, with the output on or off. After
  turn-off it is 0 for 3 s.
- If the output is more than 1.5 V above the setpoint for 300 measurements in a row, the firmware turns the output
  off and turns it on again by itself when the voltage has fallen.

## Current ranges of the DPS-150P

Evidence: seen in the firmware.

- At start the range is A during the set-up and then µA (both switches open).
- Turning the output on or off does not change the range. With no load the output therefore turns on in the µA
  range.
- Down: from A to mA when the displayed current is below 40 mA (moving average over 350 ms); from mA to µA below
  0.4 mA (moving average over 50 ms).
- Up: only by the interrupts of the comparator inputs PC1 (to mA) and PC0 (to A). The program itself never widens
  the range. After such an interrupt the range is not narrowed for 10 ms.
- The firmware reacts to the rising edge of PC0 and PC1 and never reads their level.

## Hardware current protection of the DPS-150P

Evidence: seen in the firmware.

- The reference on PF4 is (OCP limit + 0.5 A) x 0.0054545 of the full duty; from an OCP limit of 5.1 A, which is
  the default, it is 100 %.
- PF4 is written at start only. A changed OCP limit reaches the hardware threshold after the next restart.
- The firmware reads PC8 every millisecond and has an interrupt on its falling edge. On a trip it turns the output
  off, gives a 1 ms pulse on PC9 and shows the fault as OCP.
- A trip in the first 2 s after start turns the output off without a message.

## Measurement on the DPS-150P

Evidence: seen in the firmware.

| Value | Processing |
|---|---|
| Input voltage | V(PA0) x 12.0, no calibration; moving average |
| Output voltage | moving average over 300 measurements; three calibration segments, chosen by the **setpoint** (up to 5 V, up to 15 V, above) |
| Current, A range | averages over 5 and over 350 measurements; two segments; below 1 mA the result is 0 |
| Current, mA and µA range | updated only while that range is active; average over 50 measurements; negative values become 0 |
| Temperature | every 500 ms, NTC 10 kΩ with B = 3950; a result of 100 °C or more is replaced by 0 |
| CV or CC | PB1 above 2.8 V = CV; not updated for 30 ms after turn-on |
| Power | every 500 ms: displayed voltage x displayed current |

The displayed voltage and current are not always the measured ones:
[factory-firmware-issues.md](factory-firmware-issues.md), rows 1 to 3.

## Software protections of the DPS-150P

Evidence: seen in the firmware. The limits are checked inside the routine that draws the status label, every 500 ms,
on the main screen and on the graph screen.

| Label | Condition | Cleared by |
|---|---|---|
| OVP | displayed output voltage above the OVP limit | **RUN** |
| OCP | displayed current above the OCP limit, or the hardware protection tripped | **RUN** |
| OPP | power above the OPP limit | **RUN** |
| OTP | temperature above the OTP limit | **RUN** |
| LVP | input voltage below the LVP limit | the input voltage coming back |
| REP | in CC mode with a setpoint above 0.08 A: current on the A channel above 1.1 times the setpoint (above 2 times for setpoints under 0.5 A) | **RUN** |

Every label turns the output off and sounds the buzzer. The output does not turn on again by itself.

## Other behaviour of the DPS-150P

| Fact | Evidence |
|---|---|
| USB-PD: PA15 = 1 and PF7 = 0 are written once at start. That is the 28 V request of the CH224A; the menu has no choice of the input voltage. | seen in the firmware |
| The firmware has no watchdog and does not control a fan. | seen in the firmware |
| Screens: main, settings (language, style, counter, brightness, volume), about (model, version, restore factory settings), graph. On first use it asks for the language. | seen in the firmware |
| At start the firmware sends `*IDN?` twice on the UART (pads P3, 9600 baud) and waits 100 ms each time. Any answer line starts the calibration with a test bench: the firmware then drives an electronic load with text commands on that UART. | seen in the firmware |
| With **<** and **>** held at power-on, the firmware calibrates the µA and mA ranges with resistors of 2000 Ω and 20 Ω on the output. | seen in the firmware |
| With SWD and micro-USB connected at the same time the firmware stops with a HardFault. | measured on the test unit |
| The USB description of the device gives model `DPS-150P`, hardware `V1.0`, firmware `V1.6`. | measured on the test unit |

## The JT-PSM01 image V1.0.1

Joy-it publishes the firmware of the JT-PSM01 on its [product page](https://joy-it.net/products/JT-PSM01). It is not
included in this repository.

| Fact | Evidence |
|---|---|
| The file is 136 424 bytes long and not encrypted. Its vector table fits the base address `0x08007800`. | seen in the firmware |
| It names itself model JT-PSM01, version 1.0.1, and has an English and a German interface. | seen in the firmware |
| It reads the settings page at `0x0803FC00` (200 half-words) at start. | seen in the firmware |
| It contains the same command texts (`*IDN?`, `FETCH?`, `LOAD:…`) as the DPS-150P V1.6. | seen in the firmware |
| It is functionally the same as the FNIRSI firmware of the DPS-150. | reported by others (opendps150) |
| At start it sets PA15 = 1 and PF7 = 0: the 20 V request of the CH224K. | seen in the firmware |

You can copy this image to a DPS-150 through the bootloader. That gives you Joy-it's firmware, not the FNIRSI one:
[../recovery.md](../recovery.md).

Next: [factory-firmware-issues.md](factory-firmware-issues.md).
