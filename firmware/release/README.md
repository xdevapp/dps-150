# Which prebuilt file is for which model?

For anyone who installs the firmware without building it. The files are attached to a GitHub release; they are not in
the source tree.

| Your device | File |
|---|---|
| **DPS-150** | **[Download DPS-150.bin](https://github.com/xdevapp/dps-150/releases/download/firmware-v0.8.1/DPS-150.bin)**, version 0.8.1 |
| **DPS-150P** | none here: version 0.8.1 has not been run on a DPS-150P. Its sources build with `make fw150p` ([build.md](../docs/develop/build.md)). The base project publishes [its own 0.4.2 image](https://github.com/mykobzar/dps-150p-open/tree/main/release) |

| File | Version | Size | sha256 |
|---|---|---|---|
| `DPS-150.bin` | 0.8.1 | 161 236 bytes | `bcf53a4f13c17ff461615cabc4613feb314562a1b15b8d1a6586131b11b6761b` |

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
