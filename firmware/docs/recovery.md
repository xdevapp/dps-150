# How do I go back, and what if the device does not start?

For anyone who has a DPS-150 or DPS-150P with this firmware installed, or with an install that went wrong.

Two facts first:

- **DPS-150P: there is no way back to the factory firmware.** No factory image is published and the device does not
  let its flash be read out. You can always install this firmware again.
- **DPS-150: the way back is to FNIRSI V1.3 or to the Joy-it image.** See
  [Back to another firmware](#dps-150-back-to-another-firmware).

The factory bootloader stays in the device. It opens with a key whatever is installed: **Home** on the DPS-150, **M** on
the DPS-150P. That is the way out of every state in the table below.

## What you see and what to do

| What you see | What to do |
|---|---|
| The device does not start after an install: dark screen, no USB serial port | Open the bootloader with the key and copy the file again: [install.md](install.md). |
| The copy was interrupted | The same. |
| `DPS-150.bin` was copied to a DPS-150P | Do not change any setting and do not press **RUN**. Unplug the device, open the bootloader with **M** and install `DPS-150P.bin`. Then open **About**. `Calibration` `Factory` means the factory calibration is still there. `None` means it is gone; see the next row. |
| **RUN** answers `No calibration: output disabled`; **About** shows `Calibration` `None` | The firmware finds no valid factory calibration in the flash. It keeps the output off, because without calibration the voltage and current would be wrong. This firmware cannot bring the calibration back. |
| **RUN** answers with another text | See [use/main-screen.md](use/main-screen.md). |
| The readings became wrong after your own calibration | Restore the factory calibration: see below. |
| The PC does not see the device | See [pc/README.md](pc/README.md). |
| The screen is dark, but the device answers the PC | The screen is asleep (**System → Screen off after**). Any key wakes it. |

## Restore the factory calibration

Your own calibration is kept in the flash sector of this firmware. The factory calibration table is never written, so
it is always there to return to.

1. Turn the output off.
2. Press **Home**, go to the **System** page with **<** or **>**, turn the knob to **Calibration** and press **⇆**
   (`Open`).
3. Turn the knob to **Restore factory** and press **⇆** (`OK`).
4. Hold **⇆** (`Restore`). The note `Factory calibration is back` appears, and **About** shows `Calibration`
   `Factory`.

From the PC the command is `CAL:RES`. The whole procedure: [use/calibration.md](use/calibration.md).

## Keep a copy of the factory calibration

This firmware never writes to the factory sectors. A copy on your PC is still worth having before you experiment
with other firmware or with a debug probe. The command `SYST:DEB:READ? <address>` returns 64 bytes of flash as hex
text, and it only reads.

| Model | What is there | Addresses |
|---|---|---|
| DPS-150 | factory settings and calibration | the last sector, `0x0803F800`–`0x0803FFFF`; the page itself is 400 bytes at `0x0803FC00` |
| DPS-150P | factory calibration; factory settings | `0x0803F000`–`0x0803F7FF`; `0x0803F800`–`0x0803FFFF` |

Run this from the root of the repository, with one device connected (Python setup: [pc/README.md](pc/README.md)):

```python
import sys
sys.path.insert(0, 'pc')
from dps import DPS

with DPS() as p:                      # or DPS('/dev/ttyACM0')
    start = 0x0803F000 if p.model == 'DPS-150P' else 0x0803F800
    data = b''
    for addr in range(start, 0x08040000, 64):
        data += bytes.fromhex(p.ask(f'SYST:DEB:READ? {addr}'))
    name = f'factory-{p.model}.bin'
    open(name, 'wb').write(data)
    print(name, len(data), 'bytes')
```

It prints `factory-DPS-150.bin 2048 bytes` or `factory-DPS-150P.bin 4096 bytes`.

The file belongs to one unit only. Keep it for yourself and do not publish it. This firmware has no command that
writes such a copy back into the flash.

## DPS-150: back to another firmware

FNIRSI publishes the DPS-150 firmware V1.3 on its
[downloads page](https://www.fnirsi.com/pages/manuals-firmwares) (choose DPS-150, unpack the archive, copy the `.bin` file).
It was compared with the Joy-it image on a PC, not installed over this firmware yet.

The DPS-150 also has a twin, the Joy-it JT-PSM01. Joy-it publishes the firmware of the JT-PSM01, version V1.0.1, on its
[product page](https://joy-it.net/products/JT-PSM01). This project does not include that file.

1. Download the firmware file from the FNIRSI or the Joy-it page.
2. Open the bootloader with **Home** and copy the file onto the disk `DPS-150`, as in [install.md](install.md).

The Joy-it file gives you Joy-it's firmware, with English and German menus.

After the return:

- the firmware finds the factory calibration table untouched and uses it;
- it does not see your own calibration made with this firmware.

## DPS-150P: back to another firmware

Not there. Do not install any DPS-150 image (factory, Joy-it, opendps150, `DPS-150.bin`) on a DPS-150P: the
microcontroller package, the current measurement and the USB-PD codes differ, and the settings sector of those images
is where the DPS-150P keeps its factory calibration.

Next: [safety.md](safety.md).
