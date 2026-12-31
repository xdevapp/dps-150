# How do I put the firmware on the device?

For anyone who has a FNIRSI DPS-150 or DPS-150P. Download one file and copy it onto the device.

| Your device | Download |
|---|---|
| **DPS-150P** | no 0.5.0 file yet, see [Firmware files](../release/README.md) |
| **DPS-150** | **[Download DPS-150.bin](https://github.com/xdevapp/dps-150/releases/download/firmware-v0.5.0/DPS-150.bin)** |

An update is the same steps; your settings stay.

**Needs:** the device, a PC with Windows or Linux, a micro-USB cable that carries data.

> **Before you copy the file**
>
> - **Use Windows or Linux, not macOS** ([why](install.md#not-from-macos)).
> - **The way back:** DPS-150 to FNIRSI V1.3 or to the firmware of the twin device Joy-it JT-PSM01, DPS-150P none
>   ([recovery.md](recovery.md)).
> - **Take the file for your own model, and do not rename it.** `DPS-150P.bin` is only for the DPS-150P, `DPS-150.bin`
>   is only for the DPS-150.
> - **Do not unplug the cable and do not cut the power while the file is copied.**
> - **DPS-150P: do not connect the power input or a load until the install has finished.**
>
> Why, and the other risks: [safety.md](safety.md).

## 1. Download the file for your model

The model name is printed on the case: **DPS-150** or **DPS-150P**. Click the link for your model in the table above.
The browser saves one file, `DPS-150P.bin` or `DPS-150.bin`. Keep its name.

## 2. Unplug everything

Unplug every cable from the device: the power input, the micro-USB cable and the load.

## 3. Hold the key and plug in the micro-USB cable

Hold the key of your model, and with the key down plug the micro-USB cable from the PC into the device. Keep the key
down until the PC shows a new USB disk.

| Your device | Key to hold | USB disk that appears |
|---|---|---|
| **DPS-150P** | **M** | `DPS-150P` |
| **DPS-150** | **Home** (the key with a house) | `DPS-150` |

## 4. Copy the file onto the disk

Copy the downloaded file onto the new disk with your file manager. The file is named like the disk. If the names
differ, stop: it is the file for the other model.

## 5. Wait for the restart

Do not touch the cable. The disk disappears from the PC and the device restarts by itself into the new firmware. You
see the main screen. Done: unplug the micro-USB cable and use the device.

To see which version is installed, press **Home**, then **<**: the **About** page has the row `Firmware`.

## If it did not work

| What you see | What to do |
|---|---|
| No USB disk appears in step 3 | The key was not down when the cable went in, or the cable has no data wires. Unplug the cable and do step 3 again. DPS-150: you can also hold **Home**, connect the power input first and then the micro-USB cable. |
| The copy stopped, or the cable fell out | Start again from step 2. The key opens the disk whatever is installed. |
| The screen stays dark after the restart | Start again from step 2. |
| The wrong file was copied | Do not change any setting and do not press **RUN**. Go to [recovery.md](recovery.md). |
| **RUN** does not turn the output on | A note at the bottom of the screen says why. The list of notes: [use/main-screen.md](use/main-screen.md). |

Every detail of the install: [install.md](install.md). Every way out: [recovery.md](recovery.md).

## Where next

| You want to | Read |
|---|---|
| learn the keys, the memory cells and the key lock | [use/main-screen.md](use/main-screen.md) |
| set the protection limits | [use/protections.md](use/protections.md) |
| measure microamperes on the DPS-150P | [use/current-ranges.md](use/current-ranges.md) |
| control the device from a PC | [pc/README.md](pc/README.md) |
| see every page | [README.md](README.md) |
