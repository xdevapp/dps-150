# How does battery charging work inside?

For developers. The logic is in `app/core/charge.c` (what to set, when to stop) and `device_charge_start` in
`app/core/device.c` (drives the output). **There is no screen and no PC command for it yet.**

- A plan comes from a battery type, a rate, a capacity and, for NiMH, the number of cells.
- While a charge runs, the setpoint is that of the charge; OVP is 0.3 V above it and OCP 0.2 A above it. Nothing else can
  change them. The user's limits are not touched, so nothing has to be restored afterwards.
- The setpoint of the charge stays after the end: the battery may still be connected.
- Normal ends: the current stays below the threshold for 10 s in constant-voltage mode; NiMH: 150 % of the capacity is delivered.
- Emergency stops: voltage 0.15 V above the target, time limit, no current, input voltage below the target, any
  protection, the output turned off by key or PC.
- A charge does not start if the input is not at least 0.3 V above the target or if the battery is already above it.

Checked only on a PC with a simple battery model, not with a real battery.
