# Which prebuilt file is for which model?

For anyone who installs the firmware without building it. The files are attached to a GitHub release; they are not in
the source tree.

| Your device | File |
|---|---|
| **DPS-150** | **[Download DPS-150.bin](https://github.com/xdevapp/dps-150/releases/download/firmware-v0.5.0/DPS-150.bin)**, version 0.5.0 |
| **DPS-150P** | none here: version 0.5.0 has not been run on a DPS-150P. Its sources build with `make fw150p` ([build.md](../docs/develop/build.md)). The base project publishes [its own 0.4.2 image](https://github.com/mykobzar/dps-150p-open/tree/main/release) |

| File | Version | Size | sha256 |
|---|---|---|---|
| `DPS-150.bin` | 0.5.0 | 145 424 bytes | `c2a41d3a2221ef0f2579fd537d6e623526b9954f9b628ba7725515fad7114162` |

> **Before you install**
>
> - **`DPS-150.bin` is only for the DPS-150.** On a DPS-150P it writes its settings into the flash sector that holds
>   the factory calibration of that model.
> - **Copy it from Windows or Linux, not from macOS.** See [install.md](../docs/install.md#not-from-macos).
> - **Do not unplug the cable and do not cut the power while the file is copied.** The factory calibration can be lost.
> - Keep the name `DPS-150.bin`. All risks: [safety.md](../docs/safety.md).

Check the file on Linux with `sha256sum DPS-150.bin`, on Windows with `certutil -hashfile DPS-150.bin SHA256`.

Every step: [getting-started.md](../docs/getting-started.md). What the version contains: [CHANGELOG.md](../CHANGELOG.md).

Nothing here is a FNIRSI file.
