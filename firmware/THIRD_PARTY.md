# Third-party components

For everyone who uses or redistributes this repository: which parts come from others, under which licence, and what
you must get yourself.

The project's own code and documentation are under the MIT licence (see [LICENSE](LICENSE)). The components below are
the exceptions. Each keeps its own licence, and the licence text lies beside the files.

## Included

| Component | Version | Licence | Where | Changes | Source |
|---|---|---|---|---|---|
| **opendps150**: `dps-core` (hardware-independent logic in Rust, with its test data) and `tools/check_image.py` | v0.2.1, commit `ef1620725b6e4632032ceff65cbadb7971cefb1b` | MIT OR Apache-2.0; texts: `third_party/opendps150/LICENSE-MIT`, `LICENSE-APACHE` | `third_party/opendps150/` | none | https://github.com/nerdmaennchen/opendps150 |
| **TinyUSB** (USB device stack) | 0.21.0 | MIT; text: `app/third_party/tinyusb/LICENSE`. `dwc2_type.h` also has parts from STMicroelectronics under BSD 3-Clause; text: `app/third_party/tinyusb/LICENSE-ST-BSD-3-Clause` | `app/third_party/tinyusb/` | none; only the files that the firmware uses are included (device core, CDC class, DWC2 driver) | https://github.com/hathach/tinyusb |
| **Ubuntu Condensed derivative FNR-U**, a Modified Version of Ubuntu Condensed Regular (Copyright 2010, 2011 Canonical Ltd.) | 6 raster sets: text 15, 17, 20 px; digits 37, 46, 55 px | Ubuntu Font Licence 1.0; text: `fnui/fonts/Ubuntu-LICENCE.txt` | `fnui/fonts/fn_font_*.c`; the glyphs are also part of `release/DPS-150.bin` and `release/DPS-150P.bin` | outlines converted to grey bitmaps at fixed sizes; details in `fnui/fonts/LICENCE.md` | https://design.ubuntu.com/font |

The arrows and pictograms in `fnui/fonts/fn_arrows.c` and `fn_icons.c` are the project's own drawings.

`fnui/` is this project's own UI library. The scripts that generate its tables and fonts are not part of this
repository, so the paths that `fnui/fonts/LICENCE.md` and the comments in `fnui/` name (`src/`, `fng/`, `c/`,
`build_fonts.py`, `tools/`, `ui/`) do not exist here. In this repository the raster sets are the files
`fnui/fonts/fn_font_*.c`, and the full text of the font licence is `fnui/fonts/Ubuntu-LICENCE.txt`.

## Derived work

The firmware in `app/core/` and `app/hw/` is a port of **opendps150 v0.2.1** from Rust to C: the calibration,
measurement, protections, setpoints, settings record, command parser, the pin map, and the sequences for the power
stage, the ADC, the flash and the bootloader entry follow that project. opendps150 is licensed MIT OR Apache-2.0;
this port is distributed under the MIT licence, and the copyright notice of opendps150 is kept in
`third_party/opendps150/LICENSE-MIT`. The `make test` target compares the port with the original.

`third_party/opendps150/dps-core/testdata/stock_settings_page.bin` is a settings page (400 bytes) that the
opendps150 project publishes as test data. The checks read it.

## Not included (you get them yourself)

| Component | Used by | Licence | Note |
|---|---|---|---|
| FNIRSI factory firmware of the DPS-150 and DPS-150P | nothing here | FNIRSI | not redistributed; no part of it is in this repository |
| Joy-it JT-PSM01 firmware and protocol description | the way back for the DPS-150, see [docs/recovery.md](docs/recovery.md) | Joy-it | get it from https://joy-it.net/products/JT-PSM01 |
| Manuals and datasheets of the manufacturers | the hardware pages cite facts from them | their owners | |
| Arm GNU Toolchain, newlib | firmware build | their own | versions: [docs/develop/build.md](docs/develop/build.md) |
| Rust and Cargo | `make test` | their own | |
| Python packages `pyserial`, `mcp`, `anyio`, `unicorn` | PC side and checks | their own | `pyserial` and `mcp`: `pc/requirements.txt`; `unicorn` and `anyio`: only for the checks, see [docs/develop/build.md](docs/develop/build.md) |

The register addresses in `app/hw/at32.h` were taken from the crate
[at32f4xx-pac](https://crates.io/crates/at32f4xx-pac) 0.4.0; no code was copied from it.

Projects and publications used only as sources of facts (no code copied) are credited in the
[README](README.md) and named beside the facts in [docs/hardware/](docs/hardware/dps150.md).
