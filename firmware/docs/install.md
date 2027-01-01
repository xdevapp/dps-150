# How do I install or update the firmware?

For anyone who has a DPS-150 or DPS-150P. The firmware is installed through the factory bootloader of the device: it
shows up on the PC as a USB disk, and you copy one file onto it. No programmer and no opening of the case.

An update is the same steps as the first install. Your settings, the memory cells M1–M6 and your own calibration
stay: the bootloader does not erase the flash sector where this firmware keeps them.

**Do not unplug the cable and do not cut the power while the file is copied.** On both models the bootloader rewrites
the last flash sector during an install. On the DPS-150 that sector holds the factory calibration.

| | DPS-150 | DPS-150P |
|---|---|---|
| File | **[Download DPS-150.bin](https://github.com/xdevapp/dps-150/releases/download/firmware-v0.5.0/DPS-150.bin)** | no 0.5.0 file yet, see [Firmware files](../release/README.md) |
| Key that opens the bootloader | **Home** | **M** |
| Name of the USB disk | `DPS-150` | `DPS-150P` |
| Bootloader from the PC, without the key | `SYST:BOOT` | not there |

Where the file comes from, its version and how to check it: [../release/README.md](../release/README.md).

The short way: [getting-started.md](getting-started.md).

## Not from macOS

Copy the file from Windows or Linux. FNIRSI does not support macOS for this step. macOS writes extra files such as
`._DPS-150.bin` to the disk, the bootloader writes any `.bin` file it is given, and owners of related FNIRSI devices
report failed copies from a Mac. Nobody has shown a safe way from macOS for the DPS-150. A Raspberry Pi or a similar
Linux board is enough.

## DPS-150P

**Needs:** a micro-USB data cable, a PC, the file
`DPS-150P.bin` ([Firmware files](../release/README.md)).

> **Before you copy the file**
>
> - **There is no way back.** No factory firmware image for the DPS-150P is published, and the device does not let
>   its flash be read out. After this step you cannot return to the factory firmware.
> - **Copy only `DPS-150P.bin`.** `DPS-150.bin` is for the DPS-150. The DPS-150 image on a DPS-150P writes its
>   settings into the flash sector `0x0803F000` that holds the DPS-150P's factory calibration. It also drives other
>   pins and asks the USB-PD source for other voltages.
> - **Keep the file name.** The bootloader reads a name made of `A` and six hexadecimal digits in capital letters (for
>   example `A03F000.BIN`) as the address to write to. Such a file can overwrite the calibration.
> - The bootloader does not check what it is given. It writes any file with the extension `.bin`.
> - **Do not unplug the cable and do not cut the power while the file is copied.** The bootloader rewrites the last
>   flash sector, which holds the factory settings, during the install.
> - **Do not connect the power input or a load until the install has finished.**

1. Unplug every cable from the device: the power input, the micro-USB cable and the load.
2. Hold **M** and plug the micro-USB cable from the PC into the device. Keep **M** down until the PC shows a new USB
   disk named `DPS-150P`.
   If the main screen of the installed firmware appears, the key was not down at the moment the power came: unplug
   the cable and repeat. While the disk is shown (the bootloader runs), a press of **RUN** leaves the bootloader and
   starts the installed firmware; nothing is written.
3. Copy `DPS-150P.bin` onto the disk with your file manager. From a terminal on Linux, in the folder of the
   repository:

   ```sh
   cp app/build/DPS-150P.bin "<where the DPS-150P disk is mounted>/" && sync
   ```

4. Wait. Do not unplug the cable. The bootloader writes the file, the disk disappears from the PC and the device
   restarts by itself into the new firmware. You see the main screen with the output `OFF`.
5. Check the version: press **Home**, then **<**. The **About** page shows `Model` `DPS-150P`, `Firmware` with the
   version, and `Calibration` `Factory` (`User` if you have made a calibration of your own).

<img src="../images/150p-about.png" width="320" alt="About page of the DPS-150P: Model DPS-150P, Firmware 0.5.0, a made-up serial number, Calibration Factory, Input 20.0 V, Temperature 25.0 °C">

*The About page after the install. The serial number in the picture is made up.*
*Screens are drawn by the firmware's own code on a PC.*

To update later, repeat the same steps. The DPS-150P has no command that opens the
bootloader from the PC: `SYST:BOOT` answers with error -200.

## DPS-150

**Needs:** a micro-USB data cable, a PC, the file
[`DPS-150.bin`](https://github.com/xdevapp/dps-150/releases/download/firmware-v0.5.0/DPS-150.bin).

> **Before you copy the file**
>
> - The way back is to FNIRSI V1.3 or to the Joy-it image for the twin device JT-PSM01. See [recovery.md](recovery.md).
> - **Copy only `DPS-150.bin`.** `DPS-150P.bin` is for the DPS-150P: it drives other pins and reads the calibration from
>   another place.
> - The bootloader does not check what it is given.
> - **Do not unplug the cable and do not cut the power while the file is copied.** The bootloader rewrites the last
>   flash sector during the install. On the DPS-150 that sector holds the factory settings and the factory
>   calibration.

1. Unplug every cable from the device: the power input, the micro-USB cable and the load.
2. Hold **Home** and plug the micro-USB cable from the PC into the device. Keep **Home** down until the PC shows a new
   USB disk named `DPS-150`. The device runs from the micro-USB cable alone.
   If no disk appears, unplug the cable, hold **Home**, connect the power input first and then the micro-USB cable.
3. Copy `DPS-150.bin` onto the disk with your file manager. From a terminal on Linux, in the folder
   with the file:

   ```sh
   cp DPS-150.bin "<where the DPS-150 disk is mounted>/" && sync
   ```

4. Wait. Do not unplug the cable. The disk disappears from the PC and the device restarts by itself into the new
   firmware. You see the main screen with the output `OFF`.
5. Check the version: press **Home**, then **<**. The **About** page shows `Model` `DPS-150`, `Firmware` with the
   version, and `Calibration` `Factory` (`User` if you have made a calibration of your own).

### Update from the Mac app

From version 0.7.0 on, the [Mac app](../../README.md) replaces the firmware through the same cable and serial port that it
uses for control: no key, no disk, no Linux. Version 0.7.0 itself has to be installed once through the disk, as above.

When a device with firmware 0.7.0 or later is connected, the app looks for a newer release on GitHub and offers to
install it. To install a file of your own:

1. Turn the output off and disconnect the load and the battery.
2. In the app: **Settings** > **Device** > **Update Firmware…**, then choose `DPS-150.bin`. The app refuses a file that is
   not a DPS-150 image of version 0.7.0 or later.
3. Wait for the bar on the screen of the device. It restarts by itself and the app connects again.

How it works: the firmware puts a copy of a small updater at `0x0803B000`, starts it from RAM and the updater writes the
new image, checking each 2 KB and then the whole. It writes only from `0x08007800` to `0x0803AFFF`, so the bootloader, your
settings and the factory sector are out of its reach. This way the factory bootloader does not run, and the last flash
sector is not rewritten.

If the cable falls out in the middle, connect it again: the updater starts by itself with a bar on a black screen, and
the same button finishes the update. There are two short moments, while the first 2 KB are being written at the beginning
and at the end, when a power loss leaves nothing to start. Then use **Home** and the disk, as above.

Tested in a processor emulator with the power cut at every step, and with the app against the simulated device. On one
real DPS-150 an update from the app went through; an interrupted one has not been tried there.

### Update from the PC, without the key

When this firmware is already installed, the command `SYST:BOOT` opens the bootloader. How to send a command:
[pc/README.md](pc/README.md).

1. Turn the output off and disconnect the load. With the output on the command answers with error -221.
2. Send `SYST:BOOT`. The serial port disappears and the disk `DPS-150` appears.
3. Copy `DPS-150.bin` onto the disk, as above. Do not unplug the cable and do not cut the power while the file is
   copied.

The firmware knows how to enter one build of the factory bootloader: the one whose CRC-32 is `0x21695B05`. On a device
with another bootloader build the command answers with error -200 and does nothing. Use the **Home** key then.

## What the bootloader does to the flash

- It erases the 2 KB sectors that it writes the file to. The sector where this firmware keeps its settings is not
  one of them and stays as it is.
- On both models it also rewrites the last flash sector, `0x0803F800`, during every install. This is why the power
  must not be interrupted while the file is copied.
  - DPS-150: that sector holds the factory settings and the factory calibration. The bootloader keeps its content.
  - DPS-150P: that sector holds the factory settings. The bootloader keeps its content and sets the first two bytes
    to zero. The factory calibration is in the sector before it, `0x0803F000`, which the bootloader does not touch.
- This firmware itself never writes to the sectors with the factory calibration and the factory settings. It keeps
  its settings in its own sector: `0x0803F000` on the DPS-150, `0x0803E800` on the DPS-150P (`SECTOR_ADDR` in
  `app/core/model.h`).

## If something goes wrong

| What you see | What to do |
|---|---|
| The copy stops in the middle, or the cable falls out | Start again from step 1. An install does not replace the bootloader, and the key opens it whatever is installed. DPS-150P: do not connect the power input or a load until the install has finished. |
| After the install the screen stays dark or the device does not answer | Start again from step 1. |
| No USB disk appears | The key was not down when the power came, or the cable has no data wires. |
| The wrong file was copied | Do not change any setting. Go to [recovery.md](recovery.md). |

Next: the screen and the keys, [use/main-screen.md](use/main-screen.md).
