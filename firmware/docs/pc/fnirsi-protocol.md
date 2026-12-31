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

Code: `app/core/fnirsi.c`. Checked on a PC against the simulated device, not yet on a real one.
