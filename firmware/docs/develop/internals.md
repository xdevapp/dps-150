# How is the code laid out?

For developers who want to change this firmware. This page says what is in which folder, where the two models
differ, how the settings are stored in the flash, and what to touch when you add a setting, a PC command or a
screen. How to build and run the checks: [build.md](build.md).

## Folders

| Folder | Content | Touches hardware |
|---|---|---|
| `app/core/` | logic: calibration, measurement, protections, setpoints, current ranges, settings record, command parser, device state | no |
| `app/ui/` | screens and keys: state (`app.c`), drawing (`app_draw.c`), board check (`screen_check.c`), screenshot for the PC (`shot.c`) | no |
| `app/hw/` | AT32F415 code: clocks, pins, ADC, power stage, flash, USB, bootloader entry, `main.c` | yes |
| `app/tests/` | checks that run on a PC, the emulator script, the device simulated on a PC | no |
| `app/third_party/tinyusb/` | TinyUSB, the USB device stack | |
| `fnui/` | the drawing library and the fonts of the screens | no |
| `pc/` | Python library `dps.py`, MCP server `dps_mcp.py` and its limits file `dps_mcp.json` | |
| `third_party/opendps150/` | the reference that the checks compare the C code with | |
| `release/` | where the prebuilt image is, and its checksum | |

`app/core` and `app/ui` do not include any hardware header. They reach the hardware only through the `hw_*`
functions that `app/core/device.h` declares. That is why the same code runs in the firmware, in the checks
(`app/tests/unit.c`, `unit150p.c`) and in the simulated device (`app/tests/sim.c`), each with its own `hw_*`
functions.

## One source, two models

The model is chosen when the code is compiled: `make fw150p` defines `BOARD_DPS150P`, `make fw` does not.
**`app/core/model.h` is the one place that holds the differences:**

| Constant | DPS-150 | DPS-150P | Meaning |
|---|---|---|---|
| `MODEL_NAME` | `DPS-150` | `DPS-150P` | name in `*IDN?` and on the About page |
| `HAS_RANGES` | 0 | 1 | three current ranges |
| `HAS_FAST_OCP` | 0 | 1 | hardware current protection |
| `CURR_DIGITS`, `POWER_DIGITS` | 4, 3 | 7, 6 | decimals in the replies to `MEAS:CURR?` and `MEAS:POW?` |
| `PD_LEVELS`, `PD_DEFAULT` | 9, 12, 15, 20; 20 | 9, 12, 20, 28; 28 | USB-PD input voltages |
| `VIN_DIVIDER` | 14.3 | 12.0 | input voltage divider |
| `STOCK_PAGE_ADDR` | `0x0803FC00` | `0x0803F000` | factory data, read only |
| `SECTOR_ADDR` | `0x0803F000` | `0x0803E800` | the settings sector of this firmware |

Code that exists on one model only stands under `#if HAS_RANGES` or `#if HAS_FAST_OCP`.

**Add a new function to both models, as far as the board allows it, with the same keys and the same commands.** Only
what the DPS-150 board cannot do (current ranges, current zero, hardware protection)
is DPS-150P only.

## Main loop and interrupts

| Where | How often | What |
|---|---|---|
| `TMR9_Handler` in `app/hw/power.c` | 7200 times per second | writes the voltage and current PWM; alternates neighbouring PWM steps for a finer setpoint; limits how fast the voltage setpoint falls |
| `DMA1_CH1_Handler` in `app/hw/adc.c` | every 5 ms | averages the ADC samples, then `power_protect`: protections and, on the DPS-150P, the current range |
| `SysTick_Handler` in `app/hw/board.c` | every 1 ms | time, buzzer, `power_watch`: turns the output off when measurements or the main loop stop |
| `EXINT0_Handler`, `EXINT1_Handler`, `EXINT9_5_Handler` (DPS-150P) | on an edge | comparators that widen the current range; trip of the hardware protection |
| `main` in `app/hw/main.c` | loop | USB, keys, commands, `device_measure` every 100 ms, saving, drawing every 50 ms |

The protections do not depend on the main loop: they run in the ADC interrupt. `Fault_Handler` in
`app/hw/startup.c` puts the power stage into its safe state and halts.

## Settings in the flash

This firmware writes one 2 KB sector, `SECTOR_ADDR`, and nothing else. `app/hw/flash.c` takes no address from its
callers, only an offset inside that sector. **The factory sectors are only read.**

<img src="../../images/flash-map.svg" width="760" alt="Drawing: flash map of both models with the bootloader, the application, the settings sector of this firmware and the factory sectors">

*Drawing: flash map of the DPS-150 (left) and the DPS-150P (right). Schematic, not to scale.*

The sector has three parts (`app/core/config.h`, `config.c`):

| Offset | Part | Format |
|---|---|---|
| `0x000` | main record, 476 bytes | the letters `DPSC`, 16-bit version (5), 16-bit length, data, CRC-32 |
| `0x200` | extra block, 36 bytes | the letters `DPSR`, 28 bytes of data, CRC-32 |
| `0x400`-`0x7FF` | setpoint journal | entries of 8 bytes, appended one after another |

- **Main record.** The same format as opendps150 v0.2.1 uses, versions 1 to 5: calibration, setpoints, USB-PD
  voltage, flags, memory cells, voltage calibration per input level, limits, brightness. The flags hold the three
  output permissions, the sound settings, the theme and, on the DPS-150P, `A only`.
- **Extra block** (`extra_t`). What the opendps150 record has no place for: the measured current zero of the µA and
  mA ranges, the battery capacity for the statistics, the three auto-off options, your own calibration of the µA and
  mA ranges. The auto-off options and the battery capacity are stored as indexes into the tables `out_min`,
  `battery_mah` and `out_ma` in `app/ui/app.c`. **Add new options only at the end of these tables**, otherwise
  stored settings change their meaning.
- **Journal.** A changed setpoint is appended here 2 s after the last change, without erasing, so it also works
  while the output is on. At start the last valid entry wins over the setpoint of the main record.

When what is written (`device_save`, `device_flush`, `device_poll` in `app/core/device.c`):

- The whole sector is erased and written only while the output is off, because the processor stands still during
  the erase. A change made with the output on waits until the output is off.
- When the journal is full, the next setpoint change causes a full save.
- A save is tried once. If the content does not read back correctly, the save has failed and the caller is told.

At start `device_load` first reads the factory page (limits, calibration, setpoints, memory cells) and then lets
the record of this firmware replace what it holds. Without a valid record the device runs on the factory data.

The factory formats: [../hardware/factory-firmware.md](../hardware/factory-firmware.md).

## How to add things

### A row in the System menu

1. Add a name to the `SET_…` list in `app/ui/app.h`. The rows are shown in this order; the three switches stay last.
2. In `app/ui/app.c` add the row to the table `setting` (text and number of options) and handle it in
   `setting_get` (the option in force), `setting_set` (apply an option) and `setting_text` (the text of an option).
3. Store the value: a free bit of the flags, or a new field at the end of `extra_t` (then change `EXTRA_LEN` and
   `extra_store` / `extra_load` in `app/core/config.c` so that an older block still loads).
4. Add the check and a screen to `app/tests/unit.c` and `app/tests/unit150p.c`.

### A PC command

1. Add the pattern to `table` in `app/core/scpi.c`: capitals are the short form, `[]` marks a node that may be left
   out. Add `CMD_…` names to `app/core/scpi.h`. If the argument is of a new kind, add an `A_…` kind and parse it in
   the same file.
2. Execute it in `run` in `app/core/device.c`. Return `SCPI_CONFLICT` (-221) for something that is not allowed in the
   present state and `SCPI_OUT_OF_RANGE` (-222) for a value outside its bounds.
3. Add the command to the checks, and to `pc/dps.py` if the library should offer it.
4. Describe it in [../pc/scpi.md](../pc/scpi.md).

### A screen

1. Add it to `screen_t` in `app/ui/app.h`.
2. Keys: `app_step` in `app/ui/app.c`. The texts of the key hints come from `app_hints` in the same file; it is the
   single source of what each key does, so change it together with the keys.
3. Drawing: `app_draw` in `app/ui/app_draw.c`. Draw only with the functions of `fnui/` (`fnui/include/fn_ui.h`),
   with colours by their role and the fonts that come with it.
4. **RUN** must keep turning the output off on the new screen: `app_step` does that before it looks at the screen.

### A screen picture for the documentation

The checks draw every screen with the same code that draws on the device.

1. In `app/tests/unit.c` put `SHOT("name")` where the screen is in the state you want (DPS-150). In
   `app/tests/unit150p.c` use `shot(dir, "name")` (DPS-150P).
2. Add a line to `SHOTS` in `app/tests/shots.py`: the name of the picture and the name you gave in step 1.
3. Run `make shots` in `app/`: the PNG files are in `app/build/shots/`, 320 x 240, without metadata. Copy the new one
   to `images/`.

Use a made-up serial number in pictures of the About page, as the checks do.

## How this code differs from opendps150

The code in `app/core` and `app/hw` is a port of opendps150 v0.2.1 from Rust to C (see
[THIRD_PARTY.md](../../THIRD_PARTY.md)); `make test` compares the two with the same inputs. The differences:

- A protection that trips in the middle of turn-on stops the turn-on: every step checks the state with interrupts
  disabled.
- The output turns off when no measurement arrives for 50 ms or the main loop stands still for 2 s.
- A full save of the settings, a change of the USB-PD voltage and the bootloader entry are refused while the output
  is on (-221).
- Numbers in commands must be finite: `nan` and `inf` give error -104.
- The binary measurement stream and the debug commands `SYSTem:DEBug:DITHer`, `RAMP` and `SEQuence` are not there;
  the three commands answer with error -200.
- The DPS-150P, the screens, the graph, the statistics, auto off, the calibration on the screen, the PC link
  supervision and the screenshot for the PC are additions.

Next: [build.md](build.md).
