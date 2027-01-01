# Can I use a program written for the factory firmware?

For users of PC programs that speak the binary protocol of the FNIRSI firmware, such as
[DPS-150 Control](https://github.com/xdevapp/dps-150). This firmware answers that protocol on the same USB port as
[SCPI](scpi.md). Nothing has to be switched: a frame starts with the byte `0xF1`, which no SCPI line contains.

The frames and registers are described in the
[protocol reference of DPS-150 Control](https://github.com/xdevapp/dps-150/blob/master/docs/PROTOCOL.md). Differences
from the factory firmware:

- The keys and the knob are **not** locked while a program is connected.
- Requests are answered without an open session too. Readings every 0.5 s are sent only into an open session.
- A value out of range is ignored; the next reply shows the value in force.
- The permissions **PC may turn output on / off** apply to this protocol as well.
- Brightness has 14 steps here and 10 in the protocol; volume is 0 to 10, one step is 10 %.
- Register `D8` (counter on) resets the charge and energy counters.
- Fault code 6 stands for every fault that the factory protocol does not know, for example a stopped measurement.
- The hardware version is always reported as `V1.0`; the firmware version is the version of this firmware.

## Registers of this firmware

Version 0.6.0 adds four registers for the functions that the factory firmware does not have. A program that does not
ask for them sees no difference. All numbers are little-endian.

| Register | Request | Data |
|---|---|---|
| `E8` | GET, 86 bytes | fuse, ms `u16`; soft start, ms `u16`; 6 × {OVP, 0.01 V `u16`; OCP, mA `u16`}; program, 44 bytes; run status, 14 bytes |
| `E8` | SET, 4 bytes | fuse, ms `u16`; soft start, ms `u16`. Only the values of the menu are taken |
| `E9` | SET, 5 bytes | memory cell 0 to 5 `u8`; OVP, 0.01 V `u16`; OCP, mA `u16`. 0 means that the cell carries no limit |
| `E9` | SET, 1 byte | load memory cell 0 to 5 with its limits |
| `EA` | SET, 44 bytes | store the program |
| `EB` | SET, 1 byte | 1 starts the stored program, 0 stops it. The answer is the run status |
| `EC` | SET, 4 bytes `UPD1` | from 0.7.0: start the updater. The answer is 1 byte: 0 the device leaves USB and comes back as the updater, 1 the output is on or a program or a charge runs, 2 the flash did not take the updater, 3 no updater (DPS-150P). The protocol of the updater: `app/core/update.h` |

Program: kind `u8` (0 steps, 1 on-off cycles); 3 spare bytes; runs of the step list `u16`; number of cycles `u16`; on
time and off time, 0.1 s `u16`; 8 × {voltage, 0.01 V `u16`; time, 0.1 s `u16`}. A time of 0 marks a step that is not
used, 0 runs or cycles mean until stopped.

Run status: running `u8`; output on in this step `u8`; step from 0 `u8`; number of steps `u8`; runs done `u16`; runs in
all `u16`; time left in the step, ms `u32`; why the output is off `u8`; result of the last start `u8`. The status is
also sent by itself, every 0.5 s while a program runs and when it changes, into a session that has read `E8`.

| Why the output is off | | Result of a start | |
|---|---|---|---|
| 0 | it is on, or was never on | 0 | started |
| 5 | fuse | 1 | the output is on or a charge runs |
| 6 | the program has finished | 2 | no calibration |
| 7 | the output did not switch on | 3 | no step has a voltage |
| 8 | key | 4 | the input voltage is too low |
| 9 | PC | 5 | the output did not switch on |
| 12 and more | protection | 6 | **PC may turn output on** is off |

Code: `app/core/fnirsi.c`. Checked on a PC against the simulated device, not yet on a real one.
