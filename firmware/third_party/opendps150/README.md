# opendps150 (part)

This folder holds a part of [opendps150](https://github.com/nerdmaennchen/opendps150), an open firmware for the
FNIRSI DPS-150 written in Rust.

| | |
|---|---|
| Version | v0.2.1, commit `ef1620725b6e4632032ceff65cbadb7971cefb1b` |
| Licence | MIT OR Apache-2.0: [LICENSE-MIT](LICENSE-MIT), [LICENSE-APACHE](LICENSE-APACHE) |
| Changes | none: the files are as published |

## What is here

| Path | What | Used for |
|---|---|---|
| `dps-core/` | the hardware-independent logic of opendps150 | `make test` in `app/` builds it (through `app/tests/ref/`) and compares the C code of `app/core/` with it |
| `dps-core/testdata/stock_settings_page.bin` | a DPS-150 settings page, 400 bytes, published by opendps150 as test data | input of the checks and of the simulated DPS-150 |
| `tools/check_image.py` | checks the size, stack pointer and reset vector of an image | runs after every firmware build |

The rest of opendps150 (its firmware, user interface, PC tools and documentation) is not included. Get it from the
project's repository.

The firmware in `app/` is a port of this project to C. See [THIRD_PARTY.md](../../THIRD_PARTY.md).
