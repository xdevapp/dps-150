# What can damage the device, the load or the source?

Read this page before you install this firmware and before you turn the output on for the first time. It lists every
known way to lose the factory firmware, the factory calibration, a load or a power source, and what to do about each.

This firmware is not made or supported by FNIRSI. You install and use it at your own risk.

Screens are drawn by the firmware's own code on a PC.

## Installing

1. **DPS-150P: there is no way back.** No factory firmware image for the DPS-150P is published, and the device does
   not let its flash be read out. After you install this firmware you cannot return to the factory firmware.
2. **DPS-150: the way back is to FNIRSI V1.3 or to the Joy-it image**, not to the exact version your device came with.
   See [recovery.md](recovery.md).
3. **Use the file for your model.** `DPS-150.bin` is only for the DPS-150, `DPS-150P.bin` is only for the DPS-150P.
   The DPS-150 image on a DPS-150P writes its settings into the flash sector `0x0803F000` that holds the DPS-150P's
   factory calibration. There is no way back from that.
4. **Do not rename the file to `A` followed by six hexadecimal digits** (for example `A03F000.BIN`). The DPS-150P
   bootloader reads such a name as the address to write to and can overwrite the calibration. Keep the names
   `DPS-150.bin` and `DPS-150P.bin`.

5. **Copy from Windows or Linux, not from macOS**: [install.md](install.md#not-from-macos).
6. **Do not unplug the cable and do not cut the power while the file is copied.** On both models the bootloader
   rewrites the last flash sector during an install. On the DPS-150 that sector holds the factory calibration.
7. **DPS-150P: do not connect the power input or a load until the install has finished.**

The steps are in [install.md](install.md).

## The output

What the firmware does by itself:

- After power-up the output is always off.
- **RUN** turns the output off at the moment you press it: on any screen, and also when the keys are locked.
- The protections (overvoltage, overcurrent, overpower, overheat, input undervoltage) are checked every 5 ms on any
  screen. Overcurrent and overpower are silent for the first 800 ms after switch-on, while the capacitors of the load
  charge. During that time the current limit `I set` still holds the current.
- The output goes off if no measurement arrives for 50 ms or the main loop stands still for 2 s.

Details: [use/protections.md](use/protections.md).

What the firmware cannot do for you:

### A PC on the micro-USB port can let current flow past the shunt

<img src="../images/pc-ground-path.svg" width="760" alt="Drawing: the load current returns to the device through the shunt; a second path, from the load minus through the PC ground and the micro-USB cable, goes past the shunt">

*Drawing, not to scale. Black: the return current through the shunt. Red: the return current past the shunt.*

The current shunts are in the negative lead of the output. The micro-USB port shares its ground with that circuit. If
the minus of your load is also connected to the ground of the PC (through a scope, a debug probe, a second USB cable,
a grounded case), a part of the load current returns through the PC ground and not through the shunts. Then:

- the display shows less current than really flows;
- the current limit (CC) and the overcurrent protection act on the lower, displayed value.

The opendps150 project reports 1.6 A flowing while the display shows 1.000 A. This is a property of the hardware: the
factory firmware has it too. On the DPS-150P it spoils the µA and mA ranges completely.

**Use a USB isolator between the PC and the device**, or a source and a load that share no ground with the PC.

The firmware reminds you when a PC is connected and the output turns on:

| | |
|---|---|
| <img src="../images/150-pc-ground.png" width="320" alt="Main screen, output on at 12.00 V and 0.632 A, with the note PC ground may bypass CC"> | <img src="../images/150p-pc-ground.png" width="320" alt="DPS-150P main screen showing 1.00 mA with the note PC ground: current may read low"> |
| Both models: `PC ground may bypass CC` | DPS-150P, while the display is in µA or mA: `PC ground: current may read low` |

### A battery on the output can feed current back

A battery or a charged capacitor bank on the output can push current back into the device and into the power source.
Put a diode in series with the output when you charge a battery, as the manufacturer's manual advises. The diode drops
some voltage: set the output higher by that drop.

### A fast drop of the voltage returns energy to the input

When the voltage setpoint falls without a load, the energy of the output capacitors goes back to the input. A USB-PD
source can shut down because of it. This firmware lowers the setpoint no faster than 50 V/s. A large capacitor on the
output makes the returned energy larger: lower the voltage in steps.

### The input

- Do not feed the device from two inputs at once (USB-C and the DC jack).
- Treat 30 V as the highest input voltage.
- The output cannot go higher than about 0.1 V below the input. When the setpoint is closer than that, the main screen
  shows `Vin` in place of `CV` and the note `Input … V limits the output`.
- DPS-150P: the firmware asks the USB-PD source for 28 V until you choose another level. With a 28 V source the
  input capacitors, rated for 35 V, have 7 V of margin. If you do not need more than about 19 V at the output,
  choose 20 V in **System → USB-PD input**.

### DPS-150P: the µA range is a 100 Ω resistor

In the µA range the load current flows through a 100 Ω shunt, in the mA range through 1 Ω. This firmware always turns
the output on in the A range and narrows the range only after the current has stayed low. It widens the range again
as soon as the current rises. With a load that pulses between microamperes and amperes the range has to widen at
every rise: for such a load choose **System → Current range → A only**. See
[use/current-ranges.md](use/current-ranges.md).

## Control from a PC

- Any program that can open the serial port of the device can set the voltage and turn the output on. Switch that off
  on the device if you do not want it: **System → PC may turn output on**. This stops mistakes only: a program can turn
  the switch on again with a command. The sure way is to unplug the micro-USB cable.
- The MCP server in `pc/dps_mcp.py` guards against mistakes, not against bypass: a program with access to the port
  controls the device without the server. See [pc/mcp.md](pc/mcp.md).
- A script that turns the output on and then stops leaves the output on, unless it asks the device to watch the link
  (`OUTP:WATC`, or `powered()` in the Python library). See [pc/python.md](pc/python.md).
- Programs for the factory protocol can set the voltage and turn the output on too:
  [pc/fnirsi-protocol.md](pc/fnirsi-protocol.md).

Next: [getting-started.md](getting-started.md).
