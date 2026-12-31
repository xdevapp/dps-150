# Where is what?

The list of all pages of the documentation, for anyone. Pick a row in the first table, or read the pages in the order
of the second one.

## You want to …

| You want to | Start at |
|---|---|
| know what the firmware does on your model | [status.md](status.md) |
| know what can go wrong before you touch anything | [safety.md](safety.md) |
| download the file and install it | [getting-started.md](getting-started.md) |
| update to a newer version, or see every detail of the install | [install.md](install.md) |
| repair an install that went wrong, or go back | [recovery.md](recovery.md) |
| learn the keys and the screens | [use/main-screen.md](use/main-screen.md) |
| measure microamperes with the DPS-150P | [use/current-ranges.md](use/current-ranges.md) |
| calibrate with your own multimeter | [use/calibration.md](use/calibration.md) |
| control the device from a PC | [pc/README.md](pc/README.md) |
| let an AI assistant use the device | [pc/mcp.md](pc/mcp.md) |
| repair or modify the hardware | [hardware/dps150.md](hardware/dps150.md), [hardware/dps150p.md](hardware/dps150p.md) |
| build or change the firmware | [develop/build.md](develop/build.md) |
| take a prebuilt file | [../release/README.md](../release/README.md) |

## All pages

### Start

| Page | Question it answers |
|---|---|
| [../README.md](../README.md) | What is this, and what does it give on each device? |
| [status.md](status.md) | What does the firmware do on each model, and what was measured? |
| [safety.md](safety.md) | What can damage the device, the load or the source? |
| [getting-started.md](getting-started.md) | How do I put the firmware on the device? |
| [install.md](install.md) | How do I install or update the firmware on each model? |
| [recovery.md](recovery.md) | How do I go back, and what if the device does not start? |

### Use the device

| Page | What it covers |
|---|---|
| [use/main-screen.md](use/main-screen.md) | the screen, the keys, setpoints, **RUN**, the key lock, memory cells M1–M6 |
| [use/charging.md](use/charging.md) | charging a battery |
| [use/program.md](use/program.md) | a list of voltages by the clock, on-off cycles |
| [use/protections.md](use/protections.md) | the limits, the fault screen, what turns the output off |
| [use/graph-and-statistics.md](use/graph-and-statistics.md) | the graph, the counters, the statistics, the battery life estimate |
| [use/auto-off.md](use/auto-off.md) | output off after a time, at a charge, below a current |
| [use/settings.md](use/settings.md) | every row of the **System** page, **About**, the board check |
| [use/current-ranges.md](use/current-ranges.md) | DPS-150P: the ranges µA, mA and A, the current zero |
| [use/calibration.md](use/calibration.md) | your own calibration and the return to the factory one |

### Use a PC

| Page | What it covers |
|---|---|
| [pc/README.md](pc/README.md) | connect, find the port, the first command |
| [pc/scpi.md](pc/scpi.md) | every command, its reply and its errors |
| [pc/python.md](pc/python.md) | the Python library `pc/dps.py` |
| [pc/mcp.md](pc/mcp.md) | the MCP server: install, limits, tools, what it does not do |

### Hardware and the factory firmware

| Page | What it covers |
|---|---|
| [hardware/dps150.md](hardware/dps150.md) | DPS-150: the board, the chips, the microcontroller pins, the flash, debugging |
| [hardware/dps150p.md](hardware/dps150p.md) | DPS-150P: the board, the current ranges, the hardware protection, USB-PD, the flash |
| [hardware/factory-firmware.md](hardware/factory-firmware.md) | how the factory firmware and the bootloader behave; the protocol and the formats |
| [hardware/factory-firmware-issues.md](hardware/factory-firmware-issues.md) | known defects and choices of the factory firmware, with evidence |

### Develop

| Page | What it covers |
|---|---|
| [develop/build.md](develop/build.md) | build, run the checks, run the device on a PC |
| [develop/internals.md](develop/internals.md) | how the code is laid out, the settings format, how to add a function for both models |

### Files and licences

| Page | What it covers |
|---|---|
| [../release/README.md](../release/README.md) | the download links, which prebuilt file is for which model, how to check it |
| [../CHANGELOG.md](../CHANGELOG.md) | what each published version contains |
| [../THIRD_PARTY.md](../THIRD_PARTY.md) | third-party parts and their licences |
| [../LICENSE](../LICENSE) | the licence of this project |

## Words used on these pages

| Word | Meaning |
|---|---|
| the device | a DPS-150 or a DPS-150P |
| factory firmware | the firmware FNIRSI ships in the device |
| factory bootloader | the part of the factory flash content that shows the USB disk for updates; this firmware keeps it |
| this firmware | the firmware in this repository |
| factory calibration | the calibration table written at the factory; this firmware reads it and never writes it |
| your own calibration | a calibration you make with this firmware; it is kept in the firmware's own flash sector |
| current range | µA, mA or A on the DPS-150P |
| input | USB-C PD or the DC jack |
| **Home**, **M**, **<**, **>**, **⇆**, **RUN** | the keys, named as the labels on the screen name them |
| knob | the rotary encoder |
