# How do I calibrate the device against a multimeter, and how do I go back?

For anyone who has a DPS-150 or DPS-150P with this firmware (0.5.0) and a good multimeter. The device leads you
through a list of points on its screen: at each point you enter what the meter shows. No PC is involved. This page
also shows how to return to the factory calibration.

Screens are drawn by the firmware's own code on a PC.

## What calibration changes and what it does not

- Your own calibration is stored in the flash sector of this firmware. **The factory calibration is never written
  to.** You can return to it at any time: [Go back to the factory calibration](#go-back-to-the-factory-calibration).
- Nothing changes until you hold **Save** on the last screen. **Cancel**, **Discard**, a fault or a power cut leave
  the calibration as it was.
- **Voltage** and **Current** correct both what the device sets and what it shows. The mA and µA calibrations
  correct what it shows.

| Entry in the list | Model | What you connect | Points |
|---|---|---|---|
| **Voltage** | both | a voltmeter | up to 6, from 0.30 V up to 26.00 V |
| **Current** | both | an ammeter, 10 A socket | up to 8, from 0.1 A to 4.8 A |
| **Current, mA range** | DPS-150P | an ammeter, mA socket | 5 mA and 35 mA |
| **Current, µA range** | DPS-150P | a 10 kΩ resistor and a microammeter in series | about 50 µA and 350 µA |
| **Restore factory** | both | nothing | — |

## What you need

- **A multimeter that is clearly more accurate than the device.** You enter 1 mV steps for voltage and 0.1 mA steps
  for current; the meter must give digits you can trust at that level. Work out the error of your meter at the
  points before you start. Example: a 6000-count meter with ±(0.5 % + 3 digits) is uncertain by ±0.028 V at 5 V and
  by ±0.16 V at 26 V. A calibration with such a meter can make the device worse than the factory calibration.
- Test leads rated for 5 A for the current calibration.
- DPS-150P, µA range: a 10 kΩ resistor. Its exact value does not matter, the meter measures the current.
- A power source that is steady. For the voltage calibration its voltage sets how far up you can calibrate.

## Before you start

> **The device turns the output on by itself when you hold Start**, and raises the voltage step by step, up to
> 26.00 V in the voltage calibration. Connect only the meter. Disconnect every load first.

> **Unplug the PC from the micro-USB port for a current calibration.** The ground of a PC can give the current a path
> past the shunt, and the calibration would be wrong. See [../safety.md](../safety.md).

- The output must be off. With the output on, the row **Calibration** answers `Turn the output off first`.
- The switch **RUN key turns output on** does not matter here: a calibration turns the output on in any case.
- **RUN** during a calibration only turns the output off. That stops the calibration.
- Auto off does not act during a calibration.

## The steps, for every kind

1. Press **Home** (**Menu**), go to the page **System** with **<** or **>**, turn the knob to **Calibration** and
   press **⇆** (**Open**). The row shows which calibration is in use: `Factory`, `User` or `None`.
2. Turn the knob to the kind of calibration and press **⇆** (**OK**). A screen with instructions opens.
3. Connect the meter as the screen says. The details for each kind are [below](#voltage).
4. Hold **⇆** (**Start**) until the bar is full. The output turns on at the first point.
   The title shows the point and the number of points, for example `2/6`. The screen reads `Wait`, with dashes in
   place of the number. The row **Set** is what the device is told to give; **This unit shows** fills in later.
   If the bottom row reads `Cannot start: check input, limits`, see [the table below](#if-it-does-not-work).
5. Wait about 2 s. The device lets the output settle for 1 s and averages for 1 s. Then the screen reads
   `Meter shows` with a number: the value the device itself measures. **This unit shows** holds the same value.
   If the screen stays on `Wait`, read the line under the table: see [the table below](#if-it-does-not-work).
6. Read the multimeter. Turn the knob until the number on the screen is the number on the meter. **<** and **>**
   move the mark to another digit.
   The number stops at 5 % plus a small amount away from what the device shows (0.05 V, 0.02 A, 0.5 mA or 20 µA). A
   meter that reads further away than that points to a wrong connection or a wrong meter range: press **Home**
   (**Cancel**).
7. Press **⇆** (**Next**). The device goes to the next point. Repeat steps 5 to 7.
8. After the last point the output turns off and the result appears:
   - `Done. Largest error was 0.088 V. Calibrated up to 18.5 V.` (the numbers are an example). The error is the
     largest difference between the device and your meter that was found, before the correction.
     Hold **⇆** (**Save**) to store the calibration: the bottom row reads `Calibration saved`.
     Press **Home** (**Discard**) to drop it.
   - `Rejected: the values differ too much from the present calibration. Check the meter and try again.`
     Nothing is saved. Press **Home** (**Back**).

At every step **Home** (**Cancel** or **Back**) ends the calibration, turns the output off and changes nothing.

<table>
<tr>
<td><img src="../../images/150p-cal-menu.png" width="320"
alt="List titled Calibration on the DPS-150P, position 2/5: Voltage, Current (chosen), Current, mA range, Current,
µA range, Restore factory; key labels Back and OK"></td>
<td><img src="../../images/150p-cal-volt-wait.png" width="320"
alt="Voltage calibration, point 2/6: Wait, dashes in place of the number, Set 4.50 V, This unit shows dashes; key
label Cancel"></td>
</tr>
<tr>
<td>Step 2 on the DPS-150P. The DPS-150 has three entries: <b>Voltage</b>, <b>Current</b>, <b>Restore
factory</b>.</td>
<td>Step 4: <code>Wait</code>.</td>
</tr>
<tr>
<td><img src="../../images/150p-cal-volt-entry.png" width="320"
alt="Voltage calibration, point 2/6: Meter shows 4.525 V with one digit marked, Set 4.50 V, This unit shows 4.477 V;
key labels Cancel, arrows, Next"></td>
</tr>
<tr>
<td>Step 6: the meter reads 4.525 V, the device 4.477 V.</td>
</tr>
</table>

<table>
<tr>
<td><img src="../../images/150p-cal-volt-result.png" width="320"
alt="Voltage calibration result: Done. Largest error was 0.089 V. Calibrated up to 18.5 V. Key labels Discard and
Save"></td>
<td><img src="../../images/150p-cal-amp-rejected.png" width="320"
alt="Current calibration result: Rejected: the values differ too much from the present calibration. Check the meter
and try again. Key label Back"></td>
</tr>
<tr>
<td>Step 8: the result. Hold <b>Save</b>.</td>
<td>Step 8: rejected.</td>
</tr>
<tr>
<td><img src="../../images/150p-cal-volt-stopped.png" width="320"
alt="Voltage calibration: Stopped: the output or the input voltage changed. Nothing was saved. Key label Back"></td>
</tr>
<tr>
<td>The calibration was stopped.</td>
</tr>
</table>

## Voltage

The screen says: `Connect only a voltmeter to the output. The output goes up to 26 V. At each point enter what the
meter shows. Holds for the present input voltage.`

1. Connect the voltmeter to the output terminals, range for 30 V DC. Connect nothing else.
2. Follow [the steps](#the-steps-for-every-kind).

The points go upwards only, in three pairs:

| Pair | Points | Needs an input voltage of at least |
|---|---|---|
| 1 | 0.30 V and 4.50 V | 2.8 V; the upper point is lower when the input is under 6.0 V |
| 2 | 5.00 V and 13.50 V | 7.5 V; the upper point is lower when the input is under 15.0 V |
| 3 | 15.00 V and 26.00 V | 17.5 V; the upper point is lower when the input is under 27.5 V |

- The highest point is the input voltage minus 1.5 V, and not more than 95 % of the **Overvoltage** limit. With a
  20 V input the points are 0.30, 4.50, 5.00, 13.50, 15.00 and 18.50 V, and the result reads
  `Calibrated up to 18.5 V`.
- A pair is left out if it would span less than 1 V. The part of the range that is left out keeps the calibration it
  had.
- The current limit is 0.1 A during the voltage calibration.

**The voltage calibration holds for the present input level.** The device keeps a separate voltage calibration for
each USB-PD input level (DPS-150: 9, 12, 15, 20 V; DPS-150P: 9, 12, 20, 28 V), and uses it when the input is within
1.5 V of that level. To calibrate for another level, choose it in **System → USB-PD input**
([settings.md](settings.md#usb-pd-input)) and run the voltage calibration again. If the input is not near any of
these levels, the calibration is stored as the general one, which is used at every input level that has no
calibration of its own.

If the input level changes during the calibration or before you hold **Save**, the screen reads
`Stopped: the output or the input voltage changed. Nothing was saved.`

<table>
<tr>
<td><img src="../../images/150p-cal-how-0.png" width="320"
alt="Voltage calibration instructions: Connect only a voltmeter to the output. The output goes up to 26 V. At each
point enter what the meter shows. Holds for the present input voltage. Key labels Back and Start"></td>
<td><img src="../../images/150-cal-volt-wait.png" width="320"
alt="DPS-150 voltage calibration, point 2/6: Wait, Set 4.50 V"></td>
</tr>
<tr>
<td>The instructions for <b>Voltage</b>.</td>
<td>DPS-150: <code>Wait</code>.</td>
</tr>
<tr>
<td><img src="../../images/150-cal-volt-entry.png" width="320"
alt="DPS-150 voltage calibration, point 2/6: Meter shows 4.525 V with one digit marked, Set 4.50 V, This unit shows
4.477 V"></td>
</tr>
<tr>
<td>DPS-150: entering the meter reading.</td>
</tr>
</table>

<table>
<tr>
<td><img src="../../images/150-cal-volt-result.png" width="320"
alt="DPS-150 voltage calibration result: Done. Largest error was 0.088 V. Calibrated up to 18.5 V. Key labels
Discard and Save"></td>
<td><img src="../../images/150-cal-volt-stopped.png" width="320"
alt="DPS-150 voltage calibration: Stopped: the output or the input voltage changed. Nothing was saved."></td>
</tr>
<tr>
<td>DPS-150: the result.</td>
<td>DPS-150: stopped.</td>
</tr>
</table>

## Current

The screen says: `Connect only an ammeter to the output, 10 A socket. Currents up to 4.8 A. At each point enter what
the meter shows. Unplug the PC.`

> **The ammeter is connected straight across the output. This short circuit is intended.** The
> device works in constant current and holds each point until you press **Next**. Up to 4.8 A flows through the meter
> and the leads for as long as you take to enter the number. Check how long your meter may carry 5 A in its 10 A
> range.

1. Unplug the PC from the micro-USB port.
2. Put the leads into the 10 A socket of the meter, choose the DC current range, and connect the meter straight
   across the output terminals. Connect nothing else.
3. Follow [the steps](#the-steps-for-every-kind).

- The points are 0.1, 0.7, 1.2, 1.9, 2.1, 2.9, 3.1 and 4.8 A, at **V set** 3.00 V.
- Only points under 97 % of the **Overcurrent** limit are used. For all eight points the limit must be above
  4.95 A. With a lower limit the upper points are left out and the result reads, for example,
  `Calibrated up to 2.9 A`. At least two points are needed.
- The row **Set** shows the current of the point.

<table>
<tr>
<td><img src="../../images/150p-cal-how-1.png" width="320"
alt="Current calibration instructions: Connect only an ammeter to the output, 10 A socket. Currents up to 4.8 A. At
each point enter what the meter shows. Unplug the PC. Key labels Back and Start"></td>
<td><img src="../../images/150p-cal-amp-no-ammeter.png" width="320"
alt="Current calibration, point 1/8: Wait, Set 0.100 A, and the line No current: is the ammeter connected?"></td>
</tr>
<tr>
<td>The instructions for <b>Current</b>.</td>
<td>No current flows: the meter is not connected or is in the wrong socket.</td>
</tr>
<tr>
<td><img src="../../images/150p-cal-amp-result.png" width="320"
alt="Current calibration result: Done. Largest error was 0.0549 A. Calibrated up to 4.8 A. Key labels Discard and
Save"></td>
</tr>
<tr>
<td>The result.</td>
</tr>
</table>

<table>
<tr>
<td><img src="../../images/150-cal-amp-no-ammeter.png" width="320"
alt="DPS-150 current calibration, point 1/8: Wait, Set 0.100 A, and the line No current: is the ammeter
connected?"></td>
<td><img src="../../images/150-cal-amp-result.png" width="320"
alt="DPS-150 current calibration result: Done. Largest error was 0.0588 A. Calibrated up to 4.8 A."></td>
</tr>
<tr>
<td>DPS-150: no current flows.</td>
<td>DPS-150: the result.</td>
</tr>
<tr>
<td><img src="../../images/150-cal-amp-rejected.png" width="320"
alt="DPS-150 current calibration result: Rejected: the values differ too much from the present calibration. Check
the meter and try again."></td>
</tr>
<tr>
<td>DPS-150: rejected.</td>
</tr>
</table>

## DPS-150P: current, mA range

The screen says: `Connect only an ammeter to the output, mA socket. Currents 5 and 35 mA. At each point enter what
the meter shows. Unplug the PC.`

1. Unplug the PC from the micro-USB port.
2. Put the leads into the mA socket of the meter, choose a DC range that holds 35 mA, and connect the meter straight
   across the output terminals.
3. Follow [the steps](#the-steps-for-every-kind). There are two points: 5 mA and 35 mA, at **V set** 3.00 V. The
   device keeps the mA range for the whole calibration, whatever **Current range** says.
   At the first point the line `Output is overloaded: check the wiring` can show for about 1 s, until the device
   has gone from the A range to the mA range. Wait: it goes away by itself.

The result names only the error, for example `Done. Largest error was 0.474 mA.`

<table>
<tr>
<td><img src="../../images/150p-cal-how-2.png" width="320"
alt="Instructions titled Current, mA range: Connect only an ammeter to the output, mA socket. Currents 5 and 35 mA.
At each point enter what the meter shows. Unplug the PC."></td>
<td><img src="../../images/150p-cal-ma-wait.png" width="320"
alt="Current, mA range, point 2/2: Wait, Set 0.035 A"></td>
</tr>
<tr>
<td>The instructions.</td>
<td><code>Wait</code> at the second point.</td>
</tr>
<tr>
<td><img src="../../images/150p-cal-ma-entry.png" width="320"
alt="Current, mA range, point 2/2: Meter shows 35.004 mA with one digit marked, Set 0.035 A, This unit shows 34.530
mA"></td>
</tr>
<tr>
<td>Entering the meter reading in mA, with 0.001 mA steps.</td>
</tr>
</table>

## DPS-150P: current, µA range

The screen says: `Connect a 10 kΩ resistor and a microammeter in series. Currents up to 0.5 mA. At each point enter
what the meter shows. Unplug the PC.`

1. Unplug the PC from the micro-USB port.
2. Connect the 10 kΩ resistor and the meter in series across the output terminals. Put the meter in its µA DC range.
3. Follow [the steps](#the-steps-for-every-kind). There are two points. The device sets 0.50 V and then 3.50 V; with
   10 kΩ that gives about 50 µA and 350 µA. The row **Set** shows the voltage. You enter the current that the meter
   shows, with 0.01 µA steps.

Keep the current under 400 µA: use 10 kΩ, not less. Above that the device does not enter the µA range and the
point never becomes ready.

<table>
<tr>
<td><img src="../../images/150p-cal-how-3.png" width="320"
alt="Instructions titled Current, µA range: Connect a 10 kΩ resistor and a microammeter in series. Currents up to
0.5 mA. At each point enter what the meter shows. Unplug the PC."></td>
<td><img src="../../images/150p-cal-ua-wait.png" width="320"
alt="Current, µA range, point 2/2: Wait, Set 3.50 V"></td>
</tr>
<tr>
<td>The instructions.</td>
<td><code>Wait</code> at the second point.</td>
</tr>
<tr>
<td><img src="../../images/150p-cal-ua-entry.png" width="320"
alt="Current, µA range, point 2/2: Meter shows 350.03 µA with one digit marked, Set 3.50 V, This unit shows 353.34
µA"></td>
</tr>
<tr>
<td>Entering the meter reading in µA.</td>
</tr>
</table>

<table>
<tr>
<td><img src="../../images/150p-cal-ma-result.png" width="320"
alt="Result titled Current, mA range: Done. Largest error was 0.474 mA. Key labels Discard and Save"></td>
<td><img src="../../images/150p-cal-ua-result.png" width="320"
alt="Result titled Current, µA range: Done. Largest error was 3.31 µA. Key labels Discard and Save"></td>
</tr>
<tr>
<td>The result for the mA range.</td>
<td>The result for the µA range.</td>
</tr>
</table>

Saving a calibration of the mA or the µA range erases the stored current zero of that range. Measure the zero again
afterwards: [current-ranges.md](current-ranges.md#current-zero).

## If it does not work

| What you see | Cause | What to do |
|---|---|---|
| `Turn the output off first` | the output is on | press **RUN**, then open **Calibration** again |
| `Cannot start: check input, limits` | fewer than two points fit. Voltage: the input is under 2.8 V, or **Overvoltage** is under 1.37 V. Current: **Overcurrent** is 0.722 A or less. Or the device has no valid calibration to start from | raise the input voltage or the limit ([protections.md](protections.md)) |
| `Wait` and `Waiting for the output` | µA calibration: the device has not reached the µA range, the current is 0.4 mA or more | wait 1 s; if it stays, press **Cancel** and check the 10 kΩ resistor |
| `Wait` and `No current: is the ammeter connected?` | current or mA calibration: the device is not in constant current, so no current flows | check the leads, the socket and the fuse of the meter |
| `Wait` and `Output is overloaded: check the wiring` | voltage or µA calibration: the device is in constant current, so something draws more than 0.1 A (voltage) or 10 mA (µA). DPS-150P, mA calibration: the line also shows for about 1 s at the first point, before the device has reached the mA range; that is normal | disconnect everything but the meter; for µA check the 10 kΩ resistor. In the mA calibration wait: act only if the line stays |
| the number does not go far enough | the entry is limited to 5 % plus a small amount around the device's own value | check the meter range and the connection; do not force a value |
| `Rejected: …` | the slope of a fitted line differs by more than 7 % from the present calibration, or, in the mA and µA ranges, the line lies outside the values possible for the range | check the meter and its range and repeat |
| `Stopped: …` | the output turned off (**RUN**, a PC) or the input level changed | start again |
| a fault screen | a protection tripped; nothing is saved | [protections.md](protections.md#the-fault-screen) |
| `Calibration was not saved` | the write to flash failed | repeat the calibration |

## Go back to the factory calibration

**Restore factory** erases every calibration of your own: voltage for all input levels, current, and on the
DPS-150P the mA and µA ranges and the current zero. The other settings stay. The factory calibration is used again.

1. Turn the output off.
2. Press **Home** (**Menu**), go to the page **System**, turn the knob to **Calibration** and press **⇆**
   (**Open**).
3. Turn the knob to **Restore factory**, the last entry, and press **⇆** (**OK**). The screen reads
   `Your own calibration is erased. The factory table was never changed and is used again.`
4. Hold **⇆** (**Restore**) until the bar is full. The bottom row reads `Factory calibration is back` and the row
   **Calibration** shows `Factory`. **Home** (**Back**) leaves everything as it is.

If the bottom row reads `Factory calibration not found`, the device has no valid factory calibration in its flash:
see [../recovery.md](../recovery.md).

<table>
<tr>
<td><img src="../../images/150p-cal-how-4.png" width="320"
alt="Screen titled Restore factory: Your own calibration is erased. The factory table was never changed and is used
again. Key labels Back and Restore"></td>
</tr>
<tr>
<td><b>Restore factory</b>. Hold <b>Restore</b>.</td>
</tr>
</table>

There is no way to bring an erased calibration of your own back: you would have to calibrate again.

## Which calibration is in use?

- The row **Calibration** on the **System** page and on the **About** page: `Factory`, `User` or `None`.
  `User` means that at least one part is your own.
- From a PC, on the simulated DPS-150 (`>` marks what the PC sends):

```text
> CAL:SOUR?
STOCK
```

`STOCK` is the factory calibration, `USER` your own. `CAL:RES` does the same as **Restore factory**. The commands
that read and write the calibration numbers are in [../pc/scpi.md](../pc/scpi.md). While a calibration runs on the
screen, the commands that write calibration numbers are refused.

To keep a copy of the factory calibration outside the device, see [../recovery.md](../recovery.md).

## Known limits

- The voltage calibration reaches the input voltage minus 1.5 V at most. For the whole range up to 26 V the input
  must be 27.5 V or more.
- The mA and µA ranges are calibrated at two points each.
- The entry cannot move further than 5 % plus a small amount from the device's own value, and a slope change above
  7 % is rejected. A device that is further off cannot be corrected on the screen.
- A calibration cannot be saved in parts: **Save** stores all points of one run, **Discard** drops them.

## Next

- [current-ranges.md](current-ranges.md): the DPS-150P current zero.
- [settings.md](settings.md): the **USB-PD input** level.
- [../recovery.md](../recovery.md): if the calibration is lost.
