# How do I make the output turn off by itself?

For anyone who uses a DPS-150 or DPS-150P with this firmware (0.8.0). The output can turn itself off after a time,
after a charge has been delivered, or when the current falls under a value. A PC can also ask the device to turn the
output off if the PC goes silent: the link watchdog.

Screens are drawn by the firmware's own code on a PC.

## The three conditions

They are three rows of the **System** page of the menu. Each is `Never` until you choose a value.

| Row | Turns the output off | Values |
|---|---|---|
| **Output off after** | when the output has been on for this time | `Never`, 1, 2, 5, 10, 15, 30, 45 min, 1, 1.5, 2, 3, 4, 6, 8, 12, 24 h |
| **Output off at** | when this charge has been delivered | `Never`, 40, 100, 150, 220, 300, 500, 800, 1000, 1200, 1500, 2000, 2500, 3000, 3500, 5000 mAh, 10, 20, 50 Ah |
| **Output off below** | when the current has fallen under this value | DPS-150: `Never`, 5, 10, 20, 50, 100, 200, 500 mA, 1 A. DPS-150P: `Never`, 1, 2, 5, 10, 20, 50, 100, 200, 500 mA, 1 A |

You can set one, two or all three. The first condition that is met turns the output off.

## Set a condition

1. Press **Home** (**Menu**) on the main screen, then **<** or **>** until the tab **System** is lit.
2. Turn the knob to the row **Output off after**, **Output off at** or **Output off below**. The list is longer than
   the screen and scrolls.
3. Press **⇆** (**Open**). A list of values opens; a bar marks the stored value and the title shows the position, for
   example `10/17`.
4. Turn the knob to the value.
5. Press **⇆** (**OK**). The row now shows the value. **Home** (**Back**) leaves the old value.
6. Press **Home** (**Back**) to return to the main screen.

To switch a condition off, choose `Never` in the same way.

<table>
<tr>
<td><img src="../../images/150p-auto-menu.png" width="320"
alt="System page of the DPS-150P scrolled to the rows USB-PD input 28 V, Calibration Factory, Output off after
Never, Output off at Never (chosen), Output off below Never, Current range Auto"></td>
<td><img src="../../images/150p-auto-choice.png" width="320"
alt="List of values titled Output off after, position 10/17: 10 min, 15 min, 30 min, 45 min, 1 h, 1.5 h (chosen);
key labels Back and OK"></td>
</tr>
<tr>
<td>The three rows on the <b>System</b> page (here on the DPS-150P).</td>
<td>The values of <b>Output off after</b>.</td>
</tr>
</table>

What else to know:

- You can change a condition with the output on. If the new value differs from the old one, the count starts again
  from zero at that moment.
- The choice is stored and holds after a power cycle. It is written to flash when the output is off.

## The rules

- The count starts when the output turns on. Each switch-on starts from zero.
- **Output off after** counts the time since switch-on.
- **Output off at** counts the charge since switch-on. It is a separate count: **Zero** for the counter **Q** on the
  main screen does not change it, and the value of **Q** does not matter.
- **Output off below** needs two things in this order:
  1. the current is at or above the value for 1 s without a break;
  2. after that the current is under the value for 10 s without a break.

  A load that never reaches the value never triggers this condition. The 1 s keeps the charging of the capacitors in
  the load from counting as a load. A dip shorter than 10 s starts the 10 s again.
- The conditions are checked 10 times a second.
- A running calibration does not count and is never turned off by these conditions.
- A protection, **RUN** or a PC command can turn the output off sooner. The next switch-on starts the count again.

## What you see

When the output turns on and at least one condition is set, the bottom row lists the limits for 4 s, for example
`Off: 1.5 h, 5000 mAh, <500 mA`.

When a condition turns the output off, the device wakes the screen, plays four rising tones (volume:
**System → Alarm volume**) and shows the cause in the bottom row until you press a key or turn the knob:

| Condition | Note, example |
|---|---|
| time | `Auto off: 5 min passed` |
| charge | `Auto off: 40 mAh reached` |
| current | `Auto off: below 50 mA` |

<table>
<tr>
<td><img src="../../images/150-auto-all.png" width="320"
alt="Main screen with the output on at 5.00 V and 0.050 A and the note Off: 1.5 h, 5000 mAh, &lt;500 mA in the
bottom row"></td>
<td><img src="../../images/150-auto-time.png" width="320"
alt="Main screen with the output off and the note Auto off: 5 min passed"></td>
</tr>
<tr>
<td>At switch-on: the limits that are set.</td>
<td>Turned off by time.</td>
</tr>
</table>

<table>
<tr>
<td><img src="../../images/150-auto-charge.png" width="320"
alt="Main screen with the output off and the note Auto off: 40 mAh reached"></td>
<td><img src="../../images/150-auto-current.png" width="320"
alt="Main screen with the output off and the note Auto off: below 50 mA"></td>
</tr>
<tr>
<td>Turned off by charge.</td>
<td>Turned off by current.</td>
</tr>
</table>

A PC reads the cause with `OUTP:REAS?`: `TIME`, `CHARGE` or `CURRENT`.

## Examples

### A timer

To power something for 30 minutes: set **Output off after** to `30 min`, then press **RUN**. The bottom row reads
`Off: 30 min`. After 30 minutes the output turns off and the row reads `Auto off: 30 min passed`.

### Stop when a device has finished

A device that draws 300 mA while it works and 2 mA when it has finished: set **Output off below** to `50 mA`. The
output turns off 10 s after the current falls under 50 mA.

### Stop charging at a charge or at a low current

> **A battery on the output can feed current back into the device and into the power source.** Put a diode in series
> with the output, as the manufacturer's manual advises. The diode drops some voltage: set the output higher by that
> drop. See [../safety.md](../safety.md).

> **This device is not a battery charger.** It does not know the chemistry of the battery and does not watch its
> temperature. Use the limits of the battery maker for **V set** and **I set** and do not leave a charge unattended.

Set **V set** to the end-of-charge voltage and **I set** to the charge current. Then, for example:

- **Output off below** `50 mA`: the output turns off when the charge current has stayed under 50 mA for 10 s;
- **Output off at** `1000 mAh`: the output turns off when 1000 mAh have been delivered, whatever the current;
- **Output off after** `4 h`: a time limit as a backstop.

## From a PC

A PC can set the same three limits with any number, with the commands `OUTP:AUTO:TIME`, `OUTP:AUTO:CHAR` and
`OUTP:AUTO:CURR`: see [Auto off in ../pc/scpi.md](../pc/scpi.md#auto-off).

- A limit set from the PC is not stored. It holds until power is removed or until you confirm a value with **OK**
  in one of the three menu rows; then all three limits take the values of the menu again.
- The three rows of the **System** page show the limits in force, also those from the PC, for example `90 s`.

## The link watchdog

A program on a PC can ask the device to turn the output off if the PC goes silent (`OUTP:WATC`). When that happens,
the screen wakes, the device plays four rising tones and the bottom row reads `PC link lost: output off` until a key
press. The full description is in [Link watchdog in ../pc/scpi.md](../pc/scpi.md#link-watchdog).

<table>
<tr>
<td><img src="../../images/150-link-lost.png" width="320"
alt="Main screen with the output off and the note PC link lost: output off in the bottom row"></td>
</tr>
<tr>
<td>The PC went silent and the link watchdog turned the output off.</td>
</tr>
</table>

## The fuse

The row **Fuse: off at I limit** on the page **System** turns the output off when the load stays at the current limit
(`CC`) for the chosen time: 0.2, 0.5, 1 or 3 s. Without it the device keeps feeding the load at that current.

Use it for the first power-up of a board: set a current a little above what the board needs. If there is a short, the
output goes off and the note `Fuse: current limit reached` stays until a key press.

- A shorter touch of the limit is forgiven. Large capacitors charge at the limit: take a longer time, or soft start.
- The state is read every 0.1 s, so the switch-off comes up to 0.1 s later than the chosen time.
- It does not act during a battery charge or a calibration.

## Soft start

The row **Soft start** makes the voltage rise evenly from 0 V to the setpoint in 0.5, 1, 2 or 5 s after each turn-on,
with the key or from a PC. A setpoint changed later acts at once, as before. A battery charge and a calibration start
without it.

## Known limits

- The conditions cannot be set per memory cell: they are the same for all setpoints.
- **Output off below** looks at the average current over 0.1 s. A load that pulses above the value at least once
  every 10 s keeps the output on.
- The smallest current value in the menu is 5 mA on the DPS-150 and 1 mA on the DPS-150P.

## Next

- [protections.md](protections.md): limits that turn the output off at once.
- [graph-and-statistics.md](graph-and-statistics.md): the counters **Q** and **E**.
- [../pc/scpi.md](../pc/scpi.md): the commands.
