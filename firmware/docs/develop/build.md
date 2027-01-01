# How do I build and check the firmware?

For developers. This page lists what you need, the commands that build both images, the checks that run on a PC, and
how to run the device as a program on the PC. Nothing on this page talks to a real device: no command here opens a
serial port of an instrument or writes to one.

**Needs:** a Linux PC. The commands below were run on Debian 13 (x86-64) with the versions in the table.

## What you need

| Tool | Debian package | Version used here | Needed for |
|---|---|---|---|
| GNU Make | `make` | 4.4.1 | everything |
| Arm GNU Toolchain | `gcc-arm-none-eabi`, `binutils-arm-none-eabi` | GCC 14.2.Rel1, binutils 2.44 | the firmware images |
| newlib-nano for Arm | `libnewlib-arm-none-eabi` | 4.5.0 | the firmware images |
| GCC for the PC, with the address and undefined-behaviour sanitizers | `gcc` | 14.2.0 | the checks and the device on the PC |
| Python 3 with `venv` | `python3`, `python3-venv` | 3.13.5 | image check, emulator, PC checks |
| Rust with Cargo, edition 2024 (1.85 or newer) | `cargo`, or [rustup](https://rustup.rs) | 1.100.1 | `make test`: builds the opendps150 reference |

Python packages (installed in step 2):

| Package | Version used here | Needed for |
|---|---|---|
| `pyserial` | 3.5 | `pc/dps.py` |
| `mcp` | 2.4.1 | `pc/dps_mcp.py` |
| `anyio` | 4.16.0 | `make testpc` |
| `unicorn` | 2.1.4 | `make emu`, `make test150p` |

To build only the two images you need Make, the Arm toolchain, newlib and Python 3 without any package.

## Build

1. Get the source and go to its top folder.

   ```sh
   git clone https://github.com/xdevapp/dps-150
   cd dps-150/firmware
   ```

2. Make a Python environment in the top folder and install the packages. The Makefile uses `.venv/bin/python`
   automatically when it exists.

   ```sh
   python3 -m venv .venv
   .venv/bin/pip install -r pc/requirements.txt unicorn anyio
   ```

3. Build both images.

   ```sh
   cd app
   make fw fw150p
   ```

   The last lines for each image look like this:

   ```text
   arm-none-eabi-size build/DPS-150P.elf
      text	   data	    bss	    dec	    hex	filename
    126688	     36	  24228	 150952	  24da8	build/DPS-150P.elf
   python3 ../third_party/opendps150/tools/check_image.py build/DPS-150P.bin
   build/DPS-150P.bin: 126724 bytes, SP=0x20007ff0, Reset=0x8013115, sha256=…
   Image-Checks OK
   ```

   | Target | Result | For |
   |---|---|---|
   | `make fw` | `app/build/DPS-150.bin`, 145 424 bytes | **DPS-150 only** |
   | `make fw150p` | `app/build/DPS-150P.bin`, 150 792 bytes | **DPS-150P only** |

   `check_image.py` (from opendps150) checks the size, the initial stack pointer and the reset vector of the image.
   If it prints `ERROR`, do not install the image.

4. Compare with the released file: `sha256sum build/DPS-150.bin` gives the value in
   [`release/README.md`](../../release/README.md). The release was built with Arm GNU Toolchain 16.2.Rel1; with another
   compiler version the image works the same, but the checksum differs.

**Before you install an image that you built**, read [../install.md](../install.md). In short:

- **`DPS-150.bin` is only for the DPS-150, `DPS-150P.bin` only for the DPS-150P.** If the DPS-150 image runs on a
  DPS-150P, it writes its settings into the flash sector `0x0803F000` that holds the 150P's factory calibration.
- **DPS-150P: no factory image is published. After you install this firmware there is no way back to the factory
  firmware.**
- **DPS-150: the way back leads to FNIRSI V1.3 or to the image of the twin Joy-it JT-PSM01.**
- **Do not rename an image to `A` followed by six hexadecimal digits:** the DPS-150P bootloader reads such a name as
  the address to write to.

## Checks

Run them in `app/`. Each prints its result in the last lines and ends with a non-zero exit code on a mismatch.

| Command | What it checks | Time here |
|---|---|---|
| `make test` | DPS-150: the C code of `app/core` against the Rust code of opendps150 `dps-core` with the same inputs, also built with sanitizers; then commands, keys and every screen on the PC | 45 s |
| `make emu` | the DPS-150 image in a processor emulator: see below | 1 min with `-j3` |
| `make test150p` | DPS-150P: the same PC checks with the current ranges, then the DPS-150P image in the emulator | 55 s |
| `make all` | `test`, `fw`, `emu`, `fw150p`, `test150p` together | 2 min |
| `make -j6 testpc` | the Python library `pc/dps.py` and the MCP server `pc/dps_mcp.py` against the device simulated on the PC, both models | 45 s |
| `make shots` | writes every documentation screen as a PNG file to `app/build/shots/` | 45 s |

Expected last lines:

```text
$ make test
…
logic: PORT = REFERENCE, checks: 22453580
build/unit build ../third_party/opendps150/dps-core/testdata/stock_settings_page.bin
calibration 0: output error 0.025300 -> 0.000342, reading error 0.0618219 -> 0.0003393
calibration 1: output error 0.033192 -> 0.000027, reading error 0.0551434 -> 0.0000224
commands and screens: OK, checks: 6476157
```

```text
$ make emu
…
setpoint 3560 mV
turn-off: OVP 5 ms, ADC 52 ms, hang 2000 ms, OCP after 823 ms; 3 V down in 59 ms
output: 3.563 V
emulator: 9595 ms, backlight 300, stack at most 1312 B, free 9844 B, PC 0x8015969, USB accesses 24
power lines watched, flash writes only to the settings sector: ok
```

```text
$ make test150p
…
DPS-150P, pages, ranges, commands, screens: OK, checks: 2208990; largest screenshot 43 KB
…
third line of defence 5 ms; ranges: comparators 1 and 1 ms, without them 5 ms; hardware protection 1 ms
…
start: output off, range A, PC9 pulse [(3, 1), (4, 0)]
emulator: 600 ms, backlight 300, stack at most 1288 B, free 7196 B, PC 0x8011b59, USB accesses 24
power lines watched, flash writes only to the settings sector: ok
```

```text
$ make -j6 testpc
…
legacy: ok, 72 checks
legacy: ok, 72 checks
auto: ok, 72 checks
auto: ok, 72 checks
library: ok, 22 checks
library: ok, 22 checks
```

`make testpc` also prints lines such as `Tool 'set_output' failed: … The human did not approve.` These are refusals
that the check expects; the result is in the `ok` lines.

```text
$ make shots
…
94 screens in build/shots
```

### What the emulator checks

`app/tests/emulate.py` runs the built image in an emulator of the processor core (Unicorn), with models of the pins,
the timers, the ADC, the flash controller and the display:

- the pins of the power stage (PA1, PB11, PB12, PB14, PB15) stay low until **RUN**;
- the order of turn-on and turn-off;
- the output turns off on a protection, on a fault in the middle of turn-on, when the ADC stops, when the main loop
  hangs, and in the fault handler;
- the image writes to the flash only in its own settings sector, and reads back after a restart what it saved;
- the picture that the image sends to the display (`app/build/emu_*.ppm`);
- DPS-150P: the range switches PC6 and PC7, the comparator inputs PC0 and PC1, the hardware protection on PC8 and
  PC9, and the state of the pins and timers before the first **RUN** (output off, range A, the pulse on PC9).

`app/tests/emulate_update.py` installs an image through the [updater](../install.md#update-from-the-mac-app): which of
the two programs may write where, that the updater never runs from flash, and what happens after a power cut at each
step. With a dump of your own device as the last argument, its factory bootloader takes part in every restart.

The output itself is a simple model, and USB is not modelled. The flash content for these checks is made by
`app/tests/mkflash.py` with round nominal values; it contains no code of the manufacturer.

## Run the device on the PC

`app/tests/sim.c` is the device without hardware: the real code of `app/core` and `app/ui` behind a virtual serial
port, with a resistor as the load. The Python library and the MCP server work with it as with a real device.

1. Build it (in `app/`):

   ```sh
   make build/sim build/sim150p build/flash150p.bin
   ```

2. Start one model. The second argument is the load in ohms. The first line it prints is the path of its port.

   ```sh
   build/sim150p build/flash150p.bin 100
   ```

   ```text
   /dev/pts/4
   ```

   For the DPS-150:

   ```sh
   build/sim ../third_party/opendps150/dps-core/testdata/stock_settings_page.bin 100
   ```

3. In a second terminal, in `app/`, talk to that port:

   ```sh
   ../.venv/bin/python - /dev/pts/4 <<'EOF'
   import sys, time
   sys.path.insert(0, '../pc')
   from dps import DPS
   with DPS(sys.argv[1]) as p:
       print(p.ask('*IDN?'))
       print(p.set(5, 0.1))
       with p.powered(max_seconds=10):
           time.sleep(1)
           print(p.measure())
       print(p.reason())
   EOF
   ```

   ```text
   dps150c,DPS-150P,<serial>,0.8.0
   (5.0, 0.1)
   {'volts': 5.0, 'amps': 0.05, 'vin': 20.0, 'temp': 25.0}
   PC
   ```

   `<serial>` stands for the fixed serial number of the simulator.

4. Stop the simulator with Ctrl+C.

The library: [../pc/python.md](../pc/python.md). The MCP server: [../pc/mcp.md](../pc/mcp.md).

## Options of the Makefile

Put them on the command line or in a file `app/local.mk`.

| Variable | Default | Meaning |
|---|---|---|
| `PY` | `.venv/bin/python` in the top folder if it exists, otherwise `python3` | Python for the emulator and the PC checks |
| `CARGO` | `cargo` | Cargo for the reference build |
| `OPEN` | `../third_party/opendps150` | where opendps150 is |
| `FLASH150`, `P150_FLASH` | `build/flash150.bin`, `build/flash150p.bin`, made by `tests/mkflash.py` | flash content for the emulator and the DPS-150P checks |
| `PAGES` | the settings page that comes with opendps150 | settings pages of a DPS-150 for the comparison checks; you can add a copy of your own page |

`make clean` removes `app/build/`.

## Known limits

- The checks do not replace a test on the device: the emulator has no USB and no real power stage.

Next: [internals.md](internals.md) for how the code is laid out.
