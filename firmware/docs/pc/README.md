# How do I control the device from a PC?

This page is for someone who has a DPS-150 or DPS-150P that runs this firmware. It shows how to connect the device to a
PC, find its port and send the first command. The other pages of this folder go deeper:

| Page | For whom | What is there |
|---|---|---|
| [scpi.md](scpi.md) | you write your own program, in any language | every command, its reply and its errors |
| [python.md](python.md) | you write a Python script | the library `pc/dps.py`: functions and examples |
| [mcp.md](mcp.md) | you let an AI assistant use the device | the MCP server `pc/dps_mcp.py`: setup, limits, tools |

**Needs:** this firmware, 0.4.2 or newer, on the device ([../install.md](../install.md)), a micro-USB **data**
cable, and Python 3.11 or newer for the Python parts. The commands on these pages are for Linux.

## What the device is for the PC

- The micro-USB port is a USB serial port (class CDC). The device takes text commands, one per line, and answers with
  text. The command language is SCPI: [scpi.md](scpi.md).
- The USB ID is `2E3C:5740`, the same as with the factory firmware. This firmware is told apart by its USB strings:
  manufacturer `dps150c`, product `DPS-150 C firmware` or `DPS-150P C firmware`. The USB serial number is 24 hex
  digits and is the same one the command `*IDN?` returns.
- The vendor's PC program does not work with this firmware: it speaks another protocol. Other programs written for
  the factory protocol do not work either.
- Use the port from one program at a time. The Python library locks the port while it has it open.

## Connect and say hello

> **A PC on the micro-USB port can let load current flow past the shunt.** If the minus of your load is connected to
> the ground of the PC (through a scope, a debug probe, a second USB cable, a grounded case), the current limit and
> the displayed current are too low. Use a USB isolator between the PC and the device.
> See [../safety.md](../safety.md#a-pc-on-the-micro-usb-port-can-let-current-flow-past-the-shunt).

1. Power the device as usual and plug the micro-USB cable into the PC. A new serial port appears.

2. Find the name of the port.

   - Linux: `/dev/ttyACM0`. The number grows if other such ports exist: `ls /dev/ttyACM*`.
   - Windows names serial ports `COM3`, `COM4`, …; macOS names them `/dev/cu.usbmodem…`.
   - After step 4, this lists every serial port with its product string and USB ID. Pick the one whose description
     is `DPS-150 C firmware` or `DPS-150P C firmware`:

     ```sh
     .venv/bin/python -m serial.tools.list_ports -v
     ```

3. Linux: let your user open the port. The port belongs to a group, on most systems `dialout`:

   ```sh
   ls -l /dev/ttyACM0
   sudo usermod -aG dialout $USER
   ```

   The first command shows the group. The second adds you to it; log out and in again for it to take effect.

4. Install the Python packages. Run this in the root of the repository:

   ```sh
   python3 -m venv .venv
   .venv/bin/pip install -r pc/requirements.txt
   ```

   This installs `pyserial` (for the library) and `mcp` (for the MCP server). The commands below use `python` for
   `.venv/bin/python`.

5. Ask the device for its state:

   ```sh
   python pc/dps.py
   ```

   It prints one line for each connected device and changes nothing on it. The line below has the same form. Its
   values were read from the simulated device, opened with `DPS('/dev/pts/4')`
   ([python.md](python.md#try-it-without-a-device)); `python pc/dps.py` itself does not see the simulated device.
   On your PC the line starts with the port from step 2:

   ```text
   /dev/pts/4 DPS-150 513000000000000000000001 v0.4.2: set (3.56, 1.0), output NONE, {'volts': 0.0, 'amps': 0.0, 'vin': 20.0, 'temp': 25.0}
   ```

   | Part | Meaning |
   |---|---|
   | `/dev/pts/4` | the port |
   | `DPS-150 513000000000000000000001 v0.4.2` | model, serial number, firmware version |
   | `set (3.56, 1.0)` | voltage setpoint in V, current limit in A |
   | `output NONE` | `ON`, or why the output is off: the list is in [scpi.md](scpi.md#why-the-output-is-off) |
   | `volts`, `amps` | measured at the output |
   | `vin`, `temp` | input voltage in V, temperature in °C |

   If it does not work:

   | You see | Cause | What to do |
   |---|---|---|
   | `no devices found` | no port with the USB strings of this firmware | check the cable (some carry no data) and the power; install this firmware if the device still runs the factory one: [../install.md](../install.md) |
   | `cannot open port …` | another program holds the port, or your user may not open it | close the other program; on Linux do step 3 |

6. Send commands yourself. Save this as `hello.py`:

   ```python
   import sys
   import serial

   s = serial.Serial(sys.argv[1], timeout=1)       # /dev/ttyACM0, COM5 ...
   for line in ('*IDN?', 'MEAS:ALL?'):
       s.write(line.encode() + b'\n')
       print(s.readline().decode().strip())
   ```

   ```sh
   python hello.py /dev/ttyACM0
   ```

   Output, here from the simulated DPS-150:

   ```text
   dps150c,DPS-150,513000000000000000000001,0.4.2
   0.000,0.0000,20.00,25.0
   ```

   The first line is `dps150c,<model>,<serial number>,<firmware version>`. The second is output voltage (V), output
   current (A), input voltage (V) and temperature (°C). Any serial terminal program works the same way: set it to
   end each line with LF or CR.

## What the PC is allowed to do

Any program that can open the port can change the setpoints and turn the output on. Two rows of the **System** menu
on the device say what the PC may do with the output:

| Menu row | When it is off |
|---|---|
| **PC may turn output on** | `OUTP ON` is refused with error -203 |
| **PC may turn output off** | `OUTP OFF` and `*RST` are refused with error -203 |

The menu is described in [../use/settings.md](../use/settings.md).

A program that turns the output on and then stops leaves the output on. To make the device turn it off when the
program is gone, use the link watchdog: [scpi.md](scpi.md#link-watchdog), or `powered()` in
[python.md](python.md#turn-the-output-on-so-that-it-turns-off-by-itself).

## Known limits

- The factory binary protocol is not there. The vendor's PC program and other programs made for the factory firmware
  do not work with this firmware.
- One program at a time: while the Python library or the MCP server holds the port, a second one gets
  `cannot open port`.
- The command to open the factory bootloader from the PC, `SYST:BOOT`, works on the DPS-150 only:
  [../install.md](../install.md#update-from-the-pc-without-the-key).

Next: [scpi.md](scpi.md), [python.md](python.md), [mcp.md](mcp.md).
