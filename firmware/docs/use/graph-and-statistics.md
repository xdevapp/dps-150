# How do I see the graph, the counters and the statistics?

For anyone who uses a DPS-150 or DPS-150P with this firmware (0.8.0). This page covers the graph of voltage and
current over the last 8 minutes, the counters of charge and energy, and the statistics screen with the battery life
estimate.

Screens are drawn by the firmware's own code on a PC.

## The graph

The device records the output voltage and current once a second, from power-up, on every screen. It keeps the last
8 minutes. The record is lost when power is removed.

### Open and read the graph

1. On the main screen hold **⇆** (**Graph**) until the bar under the label is full.
2. Read the screen:
   - top left: `ON` or `OFF`, the state of the output;
   - top middle: the newest voltage (yellow) and current (blue);
   - top right: the time span of the picture, `02:00`, `04:00` or `08:00` (minutes:seconds);
   - the yellow curve and the yellow numbers on the left are the voltage in volts;
   - the blue curve and the blue numbers on the right are the current;
   - new samples enter at the right edge; the vertical grid lines divide the span into four equal parts.
3. Press **>** for a longer span and **<** for a shorter one.
4. Press **Home** (**Back**) to return to the main screen. **RUN** works as usual while the graph is open.

<table>
<tr>
<td><img src="../../images/150-graph-2min.png" width="320"
alt="Graph over 2 minutes: ON, 12.00 V, 0.632 A, 02:00; a flat yellow voltage line at 12 on a 0 to 12 scale and a
blue current curve with peaks on a 0 to 2 scale; key labels Back, arrows, Cursor"></td>
<td><img src="../../images/150-graph-4min.png" width="320"
alt="Graph over 4 minutes: the yellow voltage steps from 5 V to 12 V in the middle, the blue current peaks grow with
it; 04:00 at the top right"></td>
</tr>
<tr>
<td>Span of 2 minutes.</td>
<td>Span of 4 minutes.</td>
</tr>
<tr>
<td><img src="../../images/150-graph-8min.png" width="320"
alt="Graph over 8 minutes: the yellow voltage is 12 V, drops to about 5 V and returns; dense blue current peaks;
08:00 at the top right"></td>
</tr>
<tr>
<td>Span of 8 minutes.</td>
</tr>
</table>

### Scales

Each curve has its own scale, chosen by the device: the smallest one that holds the largest value in the picture.
The numbers at the side are the top of the scale, the middle and 0.

| | Voltage, top of scale | Current, top of scale |
|---|---|---|
| DPS-150 | 2, 4, 8, 12, 20, 32 V | 0.02, 0.1, 0.4, 1, 2, 6 A |
| DPS-150P | 2, 4, 8, 12, 20, 32 V | 10 µA, 50 µA, 0.2 mA, 1 mA, 5 mA, 20 mA, 0.1 A, 0.5 A, 2 A, 6 A |

A value above the top of the largest scale is drawn at the top.

DPS-150P:

- The current scale is written in amperes with a letter: `50µ` is 50 µA, `20m` is 20 mA, `.5` is 0.5 A.
- The scale is never finer than the coarsest current range used in the picture: 0.2 mA or more if any sample was
  measured in the mA range, 20 mA or more if any was measured in the A range. This keeps noise of a coarse range from
  looking like a curve.
- With the output off the current is recorded as zero.
- The number at the top is shown in the unit of the range in which that sample was measured.

The ranges are explained in [current-ranges.md](current-ranges.md).

<table>
<tr>
<td><img src="../../images/150p-graph-ua.png" width="320"
alt="DPS-150P graph: 5.00 V and 35.0 µA at the top; the blue current curve pulses between about 25 and 35 µA on a
scale marked 25µ and 50µ"></td>
<td><img src="../../images/150p-graph-ma.png" width="320"
alt="DPS-150P graph: 5.00 V and 8.00 mA at the top; the blue current curve steps up to about 8 mA on a scale marked
10m and 20m"></td>
</tr>
<tr>
<td>DPS-150P, microamperes: the scale tops at 50 µA.</td>
<td>DPS-150P, milliamperes: the scale tops at 20 mA.</td>
</tr>
<tr>
<td><img src="../../images/150p-graph-a.png" width="320"
alt="DPS-150P graph with the cursor at 01:00: 5.00 V and 20.0 µA at the top; the blue curve is near zero and then
steps up to about 5 A on a scale marked 3 and 6"></td>
</tr>
<tr>
<td>DPS-150P, amperes: the scale tops at 6 A. The cursor stands one minute back, where the current was 20.0 µA.</td>
</tr>
</table>

### The cursor

1. On the graph press **⇆** (**Cursor**). A dashed vertical line with a time label appears, at first at the right
   edge.
2. Turn the knob to move the line back in time and forward again. One click is 1 s, 2 s or 4 s for the span of 2, 4
   or 8 minutes. The line stops at the left edge of the picture.
3. Read the numbers at the top: they are now the voltage and the current at the line. The label on the line says how
   far back it stands, `mm:ss`. Dashes mean that nothing is recorded that far back.
4. Press **⇆** again to remove the cursor. The numbers at the top show the newest sample again.

Opening the graph always starts without the cursor.

<table>
<tr>
<td><img src="../../images/150-graph-cursor.png" width="320"
alt="Graph over 8 minutes with a dashed cursor line labelled 02:00; the numbers at the top read 12.00 V and 0.462
A"></td>
</tr>
<tr>
<td>The cursor stands 2 minutes back: 12.00 V and 0.462 A at that moment.</td>
</tr>
</table>

## The counters Q and E and the time

They are on the main screen.

| Label | What it counts | Shown as |
|---|---|---|
| **Q** | charge delivered: current added up over time | 4 digits, from 0.001 mAh; mAh and then Ah |
| **E** | energy delivered: power added up over time | 4 digits, from 0.001 mWh; mWh and then Wh |
| **Time** | how long the output has been on | `hh:mm:ss` |

- They count only while the output is on. Turning the output off and on again goes on from the last value.
- They are the same on both models.
- They are not stored: after power-up they start from zero.
- While the key labels or a note are in the bottom row, **Q** and **E** are hidden. They come back when the labels or
  the note go away.

<table>
<tr>
<td><img src="../../images/150-counters.png" width="320"
alt="Main screen with the output on: 12.00 V, 0.632 A, 7.58 W, Time 00:12:11, Q 119.1 mAh, E 1.388 Wh"></td>
</tr>
<tr>
<td><b>Q</b> and <b>E</b> in the bottom row, <b>Time</b> above them on the right.</td>
</tr>
</table>

### Set the counters to zero

> **Zero has no question and no way back.** It clears **Q**, **E**, **Time** and the minimum and maximum of the
> statistics together.

1. On the main screen hold **Home** until the label changes to **Zero** and the bar is full.
2. **Q** and **E** read `0.000`, **Time** reads `00:00:00`.

The same works on the statistics screen: hold **Home** (**Zero**) there. From a PC: `MEAS:STAT:RES`.

**Zero** does not touch the graph and does not change the count of **Output off at** ([auto-off.md](auto-off.md)).

## The statistics

1. On the main screen hold **M** until the label changes to **Stats** and the bar is full.
2. Read the six rows:

| Row | Meaning |
|---|---|
| **Minimum** | the smallest current since the last **Zero** |
| **Average** | the average current: **Q** divided by **Time** |
| **Maximum** | the largest current since the last **Zero** |
| **Time** | how long the output has been on: minutes with one decimal up to 100 min, then hours |
| **Battery** | a battery capacity that you choose |
| **Lasts** | how long a battery of that capacity would feed this load: capacity divided by **Average** |

3. Press **Home** (**Back**) to return.

How the numbers are made:

- **Minimum** and **Maximum** are taken from readings averaged over 0.1 s. A shorter peak is smoothed.
- The first 0.5 s after each switch-on are left out of **Minimum** and **Maximum**: the capacitors of the load are
  charging.
- Readings taken while a calibration runs are left out.
- Dashes mean that there is no value: the output has not been on since the last **Zero**.
- DPS-150: the currents are in amperes with 0.001 A steps.
- DPS-150P: the currents are in µA, mA or A, never finer than the range in which the value was measured. A small
  current measured before the range has narrowed is not taken as **Minimum**.

<table>
<tr>
<td><img src="../../images/150-stats.png" width="320"
alt="Statistics screen of the DPS-150: Minimum 0.632 A, Average 0.960 A, Maximum 0.960 A, Time 1.5 min, Battery 1500
mAh (chosen), Lasts 1.6 h; key labels Back and arrows"></td>
<td><img src="../../images/150p-stats.png" width="320"
alt="Statistics screen of the DPS-150P: Minimum 20.0 µA, Average 2.99 mA, Maximum 0.030 A, Time 1.6 min, Battery 220
mAh (chosen), Lasts 73.6 h"></td>
</tr>
<tr>
<td>DPS-150.</td>
<td>DPS-150P: each current in the unit of its range.</td>
</tr>
<tr>
<td><img src="../../images/150p-stats-empty.png" width="320"
alt="Statistics screen with dashes in Minimum, Average, Maximum and Lasts, Time 0.0 min, Battery 1000 mAh"></td>
</tr>
<tr>
<td>No values: the output has not been on.</td>
</tr>
</table>

### How long would a battery last?

Use this to estimate the battery life of a device that you feed from the output in place of its battery.

1. Set **V set** to the battery voltage and turn the output on.
2. Hold **Home** (**Zero**) on the main screen when the device under test is in its normal work.
3. Let it run through at least one full cycle of its work: sleep, wake, transmit.
4. Hold **M** (**Stats**).
5. Press **<** or **>**, or turn the knob, until **Battery** shows the capacity of the battery. The values are 40,
   100, 150, 220, 300, 500, 800, 1000, 1200, 1500, 2000, 2500, 3000, 3500, 5000, 10000, 20000 and 50000 mAh. The
   device starts with 1000 mAh.
6. Read **Lasts**. The unit changes with the size: `min` under 1 hour, `h` under 100 hours, `days` under 1000 days,
   `years` above that.

The chosen capacity is stored (it is written to flash when the output is off).

The estimate is simple: it takes the whole capacity and the average current so far. It leaves out the self-discharge
of the battery, the fall of its voltage and the cut-off voltage of the device.

The title line shows the resistance of the load, voltage divided by current, while the output is on and the current is
at least 5 units of its last digit (5 mA on the DPS-150).

From a PC: `MEAS:STAT?` gives minimum, average and maximum current, charge, energy and time; see
[../pc/scpi.md](../pc/scpi.md).

## Known limits

- The graph has one sample per second: it does not show anything faster. The time spans are fixed at 2, 4 and
  8 minutes.
- The graph, the counters and the statistics are lost when power is removed.
- **Time** on the main screen starts again from 00:00:00 after 100 hours. The counters go on.
- **Lasts** needs an **Average** above 0.05 µA; under that it shows dashes.

## Next

- [auto-off.md](auto-off.md): turn the output off at a charge or a time.
- DPS-150P: [current-ranges.md](current-ranges.md).
- To record on a PC: [../pc/python.md](../pc/python.md).
