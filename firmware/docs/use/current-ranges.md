# DPS-150P: how do the µA, mA and A current ranges work?

For anyone who uses a DPS-150P with this firmware (0.8.1). The DPS-150P measures current in three ranges and changes
between them by itself. This page explains when it changes, how to keep it in the A range, and how to set the current
zero.

The DPS-150 has one current range, amperes with 0.001 A steps: nothing on this page applies to it.

Screens are drawn by the firmware's own code on a PC.

## The three ranges

| Range | Measures up to about | Step on the screen | Shunt in the path of the load current |
|---|---|---|---|
| µA | 654 µA | 0.1 µA | 100 Ω |
| mA | 64.7 mA | 0.01 mA | 1 Ω |
| A | 5.1 A (the top of **I set**) | 0.001 A | the main shunt |

The hardware is described in [../hardware/dps150p.md](../hardware/dps150p.md).

The current on the main screen is shown in the unit of the range in which it was measured. The power below it changes
between mW and W to keep four digits.

<table>
<tr>
<td><img src="../../images/150p-main-ua.png" width="320"
alt="DPS-150P main screen, output on: 5.00 V, 123.4 µA, 0.617 mW"></td>
<td><img src="../../images/150p-main-ma.png" width="320"
alt="DPS-150P main screen, output on: 5.00 V, 12.34 mA, 61.70 mW"></td>
</tr>
<tr>
<td>µA range.</td>
<td>mA range.</td>
</tr>
<tr>
<td><img src="../../images/150p-main-a.png" width="320"
alt="DPS-150P main screen, output on: 5.00 V, 0.500 A, 2.50 W"></td>
</tr>
<tr>
<td>A range.</td>
</tr>
</table>

A change to a coarser unit shows at once. A change to a finer unit shows after 0.5 s, so that a pulsing load does not
make the number jump between units.

The graph, the statistics and the counters follow the ranges too:
[graph-and-statistics.md](graph-and-statistics.md).

## When the device changes the range

**The output always turns on in the A range.** A large current must never flow through the 100 Ω or the 1 Ω shunt,
and at switch-on the device does not know the load.

To a finer range (narrowing), one step at a time:

| From | To | When |
|---|---|---|
| A | mA | the current is under 40 mA |
| mA | µA | the current is under 0.4 mA |

- The current has to be under the value in 10 measurements in a row. One measurement takes 5 ms: 50 ms in all.
- Nothing narrows during the first 0.5 s after the output turns on: the load is still starting.
- So after switch-on a small current reaches the µA range in about 0.6 s. Until then it is shown in amperes or
  milliamperes.

To a coarser range (widening), at once and straight to the A range:

| From | When |
|---|---|
| µA | the current reaches 0.6 mA |
| mA | the current reaches 60 mA |
| µA or mA | the A measuring channel, which works in every range, reads above 0.1 A |

- Two hardware comparators also widen the range, without waiting for the next measurement: one takes the µA range to
  the mA range, the other takes any range to the A range.
- When the output turns off, the range returns to A.

The gap between 0.4 and 0.6 mA, and between 40 and 60 mA, keeps the range from flipping back and forth at the
border.

## Keep the device in the A range

Choose `A only` when the load pulses between a very small and a large current, for example a radio module that
sleeps at microamperes and transmits at hundreds of milliamperes. In `Auto` every rise would start in a fine range
and has to widen first. With `A only` the 100 Ω and 1 Ω shunts are never in the path.

1. Press **Home** (**Menu**) and go to the page **System** with **<** or **>**.
2. Turn the knob to **Current range** and press **⇆** (**Open**).
3. Turn the knob to `A only` or `Auto`. The choice acts at once, also with the output on.
4. Press **⇆** (**OK**) to keep it, or **Home** (**Back**) to return to the old one.

<table>
<tr>
<td><img src="../../images/150p-range.png" width="320"
alt="List of values titled Current range, position 2/2: Auto with a bar that marks the stored value, A only
(chosen); key labels Back and OK"></td>
</tr>
<tr>
<td><b>Current range</b>: <code>Auto</code> or <code>A only</code>.</td>
</tr>
</table>

With `A only` the screen always shows amperes with 0.001 A steps: a current under 0.5 mA reads `0.000 A`.

From a PC, on the simulated DPS-150P (`>` marks what the PC sends):

```text
> SENS:CURR:RANG?
AUTO
> SENS:CURR:RANG A
> SENS:CURR:RANG?
A
> MEAS:CURR:RANG?
A
```

`MEAS:CURR:RANG?` answers `UA`, `MA` or `A`: the range of the present measurement. See
[../pc/scpi.md](../pc/scpi.md).

## Current zero

With nothing connected, the µA and mA ranges can still show a small current: an offset of the measuring circuit.
**Current zero** measures this offset once and subtracts it from then on.

**Needs:** the output terminals with nothing connected: no load, no wires to a load, no voltmeter. A 10 MΩ voltmeter
at 5 V draws 0.5 µA, and the device would take that for an offset.

1. Disconnect everything from the output terminals.
2. Set **V set** to the voltage you work with and press **RUN**. Wait until the current is shown in µA, about 1 s.
3. Press **Home** (**Menu**), go to the page **System**, turn the knob to **Current zero** and press **⇆**
   (**Open**).
4. Turn the knob to `Measured` and press **⇆** (**OK**).
   The main screen opens with the note `Zeroing: keep the load off`. The device measures first in the µA range, then
   in the mA range. This takes up to 5 s.
   If the note reads `Turn output on without load` instead, the output was off: go back to step 2.
5. Wait for the note `Current zero is set`. The current now reads close to `0.0 µA`. The row **Current zero** shows
   `Measured`.
6. Turn the output off. The zero is written to flash when the output is off.

<table>
<tr>
<td><img src="../../images/150p-zero-off.png" width="320"
alt="System page of the DPS-150P with the row Current zero Factory chosen and the note Turn output on without load
in the bottom row"></td>
<td><img src="../../images/150p-zeroing.png" width="320"
alt="DPS-150P main screen, output on, 3.00 V and 3.0 µA, with the note Zeroing: keep the load off"></td>
</tr>
<tr>
<td>The output was off: <code>Turn output on without load</code>.</td>
<td>The measurement runs.</td>
</tr>
<tr>
<td><img src="../../images/150p-zero-fail.png" width="320"
alt="DPS-150P main screen, output on, 3.00 V and 50.0 µA, with the note Zero failed: load connected?"></td>
</tr>
<tr>
<td>The offset is too large to be an offset: something draws current.</td>
</tr>
</table>

If the note reads `Zero failed: load connected?`, nothing changes. The causes:

| Cause | What to do |
|---|---|
| the current is above 20 µA in the µA range, or above 0.5 mA in the mA range: that is a load, not an offset | disconnect everything from the terminals and repeat |
| the device did not reach the fine range within 5 s | the same |
| the output turned off during the measurement | turn it on and repeat |

To go back: open **Current zero**, choose `Factory` and press **OK**. The stored zero is erased at once; the output
does not have to be on.

What else to know:

- The zero acts on the µA and mA ranges only. The A range is not changed.
- A load weaker than 20 µA cannot be told from an offset. If it is connected during the measurement, its current is
  subtracted from every later reading.
- A new calibration of your own for the mA or the µA range erases the zero of that range, and **Restore factory**
  erases both: [calibration.md](calibration.md).
- The zero works also with **Current range** set to `A only`: the device uses the fine ranges for the measurement
  only.

## A PC on the USB port

> **The ground of a PC on the micro-USB port can give the load current a path past the shunts.** Then the device
> shows less current than really flows, and the current limit acts late. In the µA and mA ranges the shunts are
> 100 Ω and 1 Ω, so even a small part of the current that takes the other path spoils the reading. Use a USB isolator
> or unplug the PC when you measure small currents. See [../safety.md](../safety.md).

The device reminds you:

- `PC ground: current may read low`: once after each switch-on, when the current is shown in µA or mA on the main
  screen and a PC is connected;
- `PC ground may bypass CC`: at each switch-on while a PC is connected (both models).

Each note stays for 4 s. The device cannot see an isolator: the notes appear whenever a PC has set up the USB
connection.

<table>
<tr>
<td><img src="../../images/150p-pc-ground.png" width="320"
alt="DPS-150P main screen, output on, 3.00 V and 1.00 mA, with the note PC ground: current may read low in the
bottom row"></td>
</tr>
<tr>
<td>The note for small currents.</td>
</tr>
</table>

## The fast current protection and the ranges

The DPS-150P has a hardware current protection whose threshold follows the **Overcurrent** limit, and a check that
the current limit holds. Both are described in
[protections.md](protections.md#dps-150p-two-more-current-protections). They work in every range.

## Known limits

- A sudden rise from microamperes to amperes begins in the fine range. The comparators widen the range, but for a
  moment the current flows through the fine shunt. For such loads use `A only`.
- After a fall, the current is measured in the coarser range for at least 50 ms. The statistics do not take such a
  reading as **Minimum**.
- `Auto` needs valid calibration of the mA and µA ranges. Without it the device stays in the A range.
- An offset that pulls the measuring input under its zero cannot be seen and cannot be removed by **Current zero**.

## Next

- [calibration.md](calibration.md): your own calibration of the mA and µA ranges.
- [graph-and-statistics.md](graph-and-statistics.md): the graph and the statistics in µA, mA and A.
- [../hardware/dps150p.md](../hardware/dps150p.md): the circuit.
