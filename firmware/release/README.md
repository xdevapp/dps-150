# Which prebuilt file is for which model?

For anyone who has a DPS-150 or DPS-150P and installs the firmware without building it. These are the two firmware
images of version 0.4.2, built from the sources in this repository with `make fw fw150p`.

> **Before you install**
>
> - **`DPS-150.bin` is only for the DPS-150, `DPS-150P.bin` is only for the DPS-150P.** The DPS-150 image on a DPS-150P
>   writes its settings into the flash sector `0x0803F000` that holds the DPS-150P's factory calibration.
> - **DPS-150P: there is no way back.** No factory firmware image for the DPS-150P is published. After the install you
>   cannot return to the factory firmware.
> - **DPS-150: the way back is only to the image of the twin device Joy-it JT-PSM01**, not to FNIRSI firmware.
> - **Do not rename a file to `A` followed by six hexadecimal digits.** The DPS-150P bootloader reads such a name as
>   the address to write to.
>
> Read [../docs/safety.md](../docs/safety.md) first.

## Download

| Your device | Download |
|---|---|
| **DPS-150P** | **[Download DPS-150P.bin](https://github.com/mykobzar/dps-150p-open/raw/main/release/DPS-150P.bin)** |
| **DPS-150** | **[Download DPS-150.bin](https://github.com/mykobzar/dps-150p-open/raw/main/release/DPS-150.bin)** |

What to do with the file:
[../docs/getting-started.md](../docs/getting-started.md).

Nothing here is a FNIRSI file.

## Check the files

In a copy of the repository (`git clone https://github.com/mykobzar/dps-150p-open`, or **Code → Download ZIP** on its
GitHub page):

```sh
cd release
sha256sum -c SHA256SUMS
```

Expected:

```text
DPS-150.bin: OK
DPS-150P.bin: OK
```

If a line does not end with `OK`, do not install that file.

## Files

| File | Model | Version | Size | sha256 |
|---|---|---|---|---|
| `DPS-150.bin` | DPS-150 | 0.4.2 | 120 832 bytes | `1cdbf255e65c39edc007252a497e6d41d313a32debf457e3c005a2b56d12abc3` |
| `DPS-150P.bin` | DPS-150P | 0.4.2 | 126 724 bytes | `d655c014a87b3d1a41a76ff63cbe8390be8eb44a078ebb0ddcd3b5ac864ee0f6` |

Each file is the full firmware for its model.

## Install

| Model | Open the factory bootloader | Then |
|---|---|---|
| DPS-150 | hold **Home** while you plug in the micro-USB cable; the disk `DPS-150` appears | copy `DPS-150.bin` onto the disk |
| DPS-150P | hold **M** while you plug in the micro-USB cable; the disk `DPS-150P` appears | copy `DPS-150P.bin` onto the disk |

Do not unplug the cable and do not cut the power while the file is copied. The device restarts by itself into the new
firmware. Every step, and what to do if no disk appears: [../docs/install.md](../docs/install.md).

## Notes

- After the install the **About** page shows `Firmware` `0.4.2`, and the PC command `*IDN?` answers
  `dps150c,<model>,<serial>,0.4.2`.
- The USB ID is `2E3C:5740`, the same as with the factory firmware. The manufacturer string `dps150c` tells this
  firmware apart. The Python library `pc/dps.py` also finds devices with the ID `1209:0001`, which opendps150 uses.
- The vendor's PC program does not work with this firmware: it speaks another protocol.
- What the version contains: [../CHANGELOG.md](../CHANGELOG.md).
