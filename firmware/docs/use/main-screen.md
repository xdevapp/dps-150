# What does the main screen show and what do the keys do?

For anyone who uses a DPS-150 or DPS-150P with this firmware (0.5.0). This page explains every part of the main
screen, every key, how to change the setpoints, how **RUN** works, the memory cells **M1**–**M6** and the key lock.

Screens are drawn by the firmware's own code on a PC.

## The screen

<table>
<tr>
<td><img src="../../images/150-main-off.png" width="320"
alt="Main screen just after power-up: dashes in place of the readings, OFF, V set 5.00 V, I set 1.000 A, OVP 30.00
V, OCP 5.100 A"></td>
<td><img src="../../images/150-main-cv.png" width="320"
alt="Main screen with the output on in constant voltage: 12.00 V, 0.960 A, 11.52 W, ON, CV, a green field,
1.067 mAh, 12.80 mWh"></td>
</tr>
<tr>
<td>Just after power-up. Dashes stand in place of the readings until the first measurement, about 0.1 s.</td>
<td>Output on, constant voltage (<code>CV</code>).</td>
</tr>
<tr>
<td><img src="../../images/150-main-cc.png" width="320"
alt="Main screen with the output on in constant current: 8.00 V, 2.000 A, 16.00 W, ON, CC"></td>
</tr>
<tr>
<td>Output on, constant current (<code>CC</code>): the load takes all of <b>I set</b>, so the voltage is below <b>V
set</b>.</td>
</tr>
</table>

The colour of the large field is the state of the output: grey is off, green is on, blue is charging, orange is a finished
charge, red is a fault. The title line of the other screens has the same colour.

| Place | What it shows |
|---|---|
| Field, right | Voltage (0.01 V steps) and current measured at the output. DPS-150: amperes, 0.001 A steps. DPS-150P: µA, mA or A, see [current-ranges.md](current-ranges.md). |
| `ON` / `OFF` | State of the output. With the output off the readings are dim. |
| `CV` / `CC` / `Vin low` | `CV`: the device holds the voltage. `CC`: the device limits the current to **I set**. `Vin low`: the input voltage limits the output, see [below](#when-the-input-limits-the-output). |
| **OVP**, **OCP** | The overvoltage and overcurrent limits. You change them in the menu: [protections.md](protections.md). |
| Field, bottom left | How long the output has been on, `hh:mm:ss`. |
| **V set**, **I set** | The setpoints: the voltage to hold and the current limit. |
| Bottom row | Power, charge and energy delivered: [graph-and-statistics.md](graph-and-statistics.md). |

The readings are averaged: the digits change 2.5 times a second, and a real jump shows at once. Last digits that
noise makes unsure are drawn grey.

The bottom row shows power, charge and energy. For 3 s after a key press it shows the key labels instead. A note from the
device also appears in this row; the notes are listed [at the end of this page](#notes-in-the-bottom-row).

## The keys

The device has six keys and a knob. This documentation uses the names that the device itself shows on the
**Board check** screen: **Home** (a house sign), **M**, **<**, **>**, **⇆** (two opposite arrows) and **RUN**. The
rotary control is the **knob**.

<img src="../../images/keys.svg" width="700"
alt="Drawing: the keys Home, M, left, right, swap and RUN and the knob, what each does and its microcontroller pin">

Drawing: the names of the keys and of the knob. It shows the names, not the places of the keys on the front panel.

The bottom row of the screen has one label for each of the five keys, in the order **Home**, **M**, **<**, **>**,
**⇆**. A label says what a short press of that key does now. An empty place means that the key does nothing on this
screen. **RUN** has no label: it always does the same, see [Turn the output on and off](#turn-the-output-on-and-off).

A small mark under a label means that the key has a second action when you hold it:

1. Press the key and keep it down. After 0.3 s the label changes to the name of the second action and a bar starts to
   grow under it.
2. Keep the key down until the bar is full, 0.8 s from the press. The second action happens.
3. To give up, release the key before the bar is full. Then the short action happens instead.

<table>
<tr>
<td><img src="../../images/150-hints.png" width="320"
alt="Main screen with the output off and the key labels in the bottom row: Menu, M1 and Set, each with a small mark
under it"></td>
<td><img src="../../images/150-hold.png" width="320"
alt="Memory cells screen while M is held: the label over the M key reads Save and a bar grows under it"></td>
</tr>
<tr>
<td>Key labels on the main screen. The marks under <b>Menu</b>, <b>M1</b> and <b>Set</b> say that these keys have a
hold action.</td>
<td>The <b>M</b> key is held on the cells screen: the label reads <b>Save</b> and the bar grows.</td>
</tr>
</table>

On the main screen the labels are hidden until you press a key. To see them without changing anything, press **<**: this
key does nothing on the main screen.

### What each key does on each screen

"hold" means the second action.

| Screen | Home | M | < and > | ⇆ | knob |
|---|---|---|---|---|---|
| Main | **Menu**: open the menu. Hold: **Zero** the counters and statistics | **M1**…**M6**: open the memory cells. Hold: **Stats** | **<** is **Prog**: [program.md](program.md); **>** is **Charge**: [charging.md](charging.md) | **Set**: edit the setpoints. Hold: **Graph** | the first click opens the voltage for editing |
| Charge a battery | **Back** | nothing | change the marked row | Hold: **Start** | choose a row |
| Main, charging or its result | **Menu** | Hold: **Stats** | nothing | **OK** closes the result. Hold: **Graph** | nothing |
| Main, a fault is shown | **Menu** | nothing | nothing | **Reset**: clear the fault | nothing |
| Editing a setpoint or a cell | **Done**: keep | **Cancel**: put the old values back | move to another digit | **Next**: voltage ↔ current | change the marked digit |
| Editing a limit | **Done** | **Cancel** | move to another digit | nothing | change the marked digit |
| Memory cells | **Back** | Hold: **Save** | previous, next cell | **Load**. Hold: **Edit** | choose a cell |
| `Load M…?` question | **Cancel** | nothing | nothing | Hold: **Load** | nothing |
| Graph | **Back** | nothing | shorter, longer time span | **Cursor** on and off | move the cursor |
| Statistics | **Back**. Hold: **Zero** | nothing | smaller, larger battery | nothing | battery capacity |
| Menu pages | **Back** | nothing | previous, next page | **Edit**, **Open**, **Switch** or **Check** | choose a row |
| List of options | **Back**: leave unchanged | nothing | nothing | **OK** | choose an option |
| Board check | Hold: exit | shows itself | shows itself | shows itself | counts clicks |

The calibration screens have their own labels: [calibration.md](calibration.md). The menu pages are described in
[settings.md](settings.md), the graph and the statistics in [graph-and-statistics.md](graph-and-statistics.md).

Every key press gives a click. Its volume is **System → Key sound**.

## Change the setpoints

**V set** goes from 0.00 V to 30.00 V in steps of 0.01 V. **I set** goes from 0.000 A to 5.100 A in steps of 0.001 A.

> **With the output on, each click of the knob changes the output at once**, before you press **Done**. A rise of the
> voltage is immediate. Start from a low digit when a load is connected.

1. On the main screen press **⇆** (**Set**) or turn the knob by one click. One digit of **V set** is marked, at first
   the digit of whole volts. The bottom row reads **Done**, **Cancel**, **<**, **>**, **Next**. The first click of
   the knob only opens the editing: it does not change the value.
   If nothing happens: the keys are locked (the bottom row reads `Keys locked`) or a fault is on the screen.
2. Turn the knob to change the marked digit. The value stops at 0 and at the top of the range. A step past 9 carries
   into the next digit.
3. Press **<** or **>** to mark another digit. A leading zero appears when you mark the tens of volts.
4. Press **⇆** (**Next**) to go from **V set** to **I set** and back. The mark starts at whole amperes.
5. Press **Home** (**Done**) to keep the new values, or **M** (**Cancel**) to put back the values from before step 1.
   **Cancel** also acts on the output at once.

<table>
<tr>
<td><img src="../../images/150-edit.png" width="320"
alt="Main screen while V set is edited: the digit 5 of 5.00 V is marked; key labels Done, Cancel, left arrow, right
arrow, Next"></td>
<td><img src="../../images/150-edit-tens.png" width="320"
alt="Main screen while V set is edited with the mark on the tens of volts: V set reads 05.00 V with the leading zero
marked"></td>
</tr>
<tr>
<td>Editing <b>V set</b>: the digit of whole volts is marked.</td>
<td>The mark is on the tens of volts: a leading zero appears.</td>
</tr>
</table>

What else to know:

- A falling voltage setpoint goes down no faster than 50 V/s: from 30 V to 5 V takes 0.5 s. The reason is in
  [protections.md](protections.md#switch-on-switch-off-and-falling-voltage).
- The setpoints are stored 2 s after the last change, also with the output on. They come back after a power cycle.
- If a protection trips while you edit, the editing ends and the old values come back.
- From a PC: `VOLT` and `CURR`, see [../pc/scpi.md](../pc/scpi.md).

## Turn the output on and off

After power-up the output is always off.

- **On:** press **RUN** and release it. The output turns on when you release the key. `OFF` changes to `ON`.
- **Off:** press **RUN**. The output turns off at the moment of the press: on every screen, with the keys locked and
  with the screen asleep.

If **RUN** does not turn the output on, the bottom row says why for 2 s and the device plays two falling tones:

| Text | Meaning | What to do |
|---|---|---|
| `RUN key may not turn output on` | The switch **System → RUN key turns output on** is off. | Turn it on: [settings.md](settings.md#who-may-turn-the-output-on-and-off). |
| `No calibration: output disabled` | The device found no valid calibration or limits in its flash. | See [../recovery.md](../recovery.md). |
| `Output did not start` | A protection stopped the switch-on. On the DPS-150P this also appears while the fast current protection is still being reset. | Press **RUN** again. If a fault screen follows, see [protections.md](protections.md). |

Other cases:

- A fault is on the screen: the first press of **RUN** only clears the fault. The next press turns the output on.
- The screen is asleep and the output is off: the first key press only wakes the screen.
- On the calibration screens and on **Board check**, **RUN** only turns the output off.
- At switch-on the bottom row can show a note for 4 s: `Off: …` lists the auto off limits that are set
  ([auto-off.md](auto-off.md)); `PC ground may bypass CC` appears when a PC is connected
  ([../safety.md](../safety.md)).

<table>
<tr>
<td><img src="../../images/150-run-refused.png" width="320"
alt="Main screen with the output off and the note RUN key may not turn output on in the bottom row"></td>
<td><img src="../../images/150p-run-refused.png" width="320"
alt="DPS-150P main screen with the output off, 0.00 V and 0.000 A, and the note Output did not start in the bottom
row"></td>
</tr>
<tr>
<td><b>RUN</b> is refused: the switch in <b>System</b> is off.</td>
<td>DPS-150P: <code>Output did not start</code>.</td>
</tr>
</table>

From a PC: `OUTP ON`, `OUTP OFF`, see [../pc/scpi.md](../pc/scpi.md).

## When the input limits the output

The device only steps the voltage down. The output cannot go higher than about 0.1 V below the input.

When **V set** is closer than 0.1 V to the input voltage, or above it, for 1 s:

- the label `Vin low` takes the place of `CV` (also with the output off);
- the note `Input 20.0 V limits the output`, with the measured input voltage, shows once for 4 s on the main screen.

The label goes away 1 s after **V set** is 0.2 V or more below the input.

What to do: lower **V set**, or give the device a higher input voltage. For a USB-PD source choose the level in
**System → USB-PD input**: [settings.md](settings.md#usb-pd-input). The input voltage is on the **About** page.

<table>
<tr>
<td><img src="../../images/150-input-limits.png" width="320"
alt="Main screen with the output on: 19.90 V, 1.592 A, 31.68 W, V set 25.00 V, an orange Vin label and the note
Input 20.0 V limits the output"></td>
<td><img src="../../images/150-input-limits-chip.png" width="320"
alt="The same screen after the note has gone: 19.90 V, 1.592 A, the orange Vin label stays, the bottom row shows Q
7.506 mAh and E 106.7 mWh"></td>
</tr>
<tr>
<td><b>V set</b> is 25.00 V, the input gives 20.0 V: the output stops at 19.90 V. The note appears once.</td>
<td>The <code>Vin low</code> label stays while the setpoint is too close to the input.</td>
</tr>
</table>

## Memory cells M1–M6

Six cells hold a pair **V set** and **I set** each. At first they hold the values that the factory firmware kept in
its M1–M6.

### Look at the cells and load one

1. On the main screen press **M**. The label over the key names the cell that opens (**M1**…**M6**).
   The screen shows the list of cells on the left. On the right, the column `Now` holds the present setpoints and the
   column with the cell name holds the values of the cell. A bar at the left of a name marks a cell whose values
   are the same as the present setpoints. Under the table: `Nothing changes before Load.`
2. Choose a cell with **<** and **>** (after **M6** comes **M1**) or with the knob (it stops at **M1** and **M6**).
3. Press **⇆** (**Load**).
   - Output off: the setpoints take the values of the cell, the device plays two rising tones and returns to the
     main screen.
   - Output on: the device asks first, for example `Load M5?` and
     `The output is on: it goes from 12.00 V to 13.80 V at once.` Hold **⇆** (**Load**) to go on, or press **Home**
     (**Cancel**) to return to the cells.
4. To leave without loading press **Home** (**Back**).

> **Loading a cell with the output on changes the output voltage at once.** Read the two voltages in the question
> before you hold **⇆**.

<table>
<tr>
<td><img src="../../images/150-cells.png" width="320"
alt="Memory cells screen: the list M1 to M6 with M3 chosen; Now 12.34 V and 2.500 A, M3 5.00 V and 1.000 A; the text
Nothing changes before Load.; key labels Back, Save, arrows, Load"></td>
<td><img src="../../images/150-cell-ask.png" width="320"
alt="Question over the main screen: Load M5? The output is on: it goes from 12.00 V to 13.80 V at once. Key labels
Cancel and Load"></td>
</tr>
<tr>
<td>The cells. <code>Now</code> is what is set, the right column is what the cell holds.</td>
<td>Loading with the output on: the device asks first.</td>
</tr>
</table>

### Save the present setpoints into a cell

1. Set **V set** and **I set** on the main screen.
2. Press **M** and choose the cell.
3. Hold **M** (**Save**) until the bar is full. The message `M3: saved`, with the name of the cell, shows for 2 s and
   both columns hold the same values.

### Edit a cell without changing the setpoints

1. Press **M** and choose the cell.
2. Hold **⇆** (**Edit**). A digit of the cell's voltage is marked.
3. Change the values as in [Change the setpoints](#change-the-setpoints): knob, **<**, **>**, **⇆** (**Next**).
4. Press **Home** (**Done**) to keep or **M** (**Cancel**) to put the old values back. The output does not change.

<table>
<tr>
<td><img src="../../images/150-cell-saved.png" width="320"
alt="Memory cells screen with the message M3: saved; both columns read 12.34 V and 2.500 A"></td>
<td><img src="../../images/150-cell-edit.png" width="320"
alt="Memory cells screen while cell M4 is edited: the digit 7 of 7.00 V is marked; key labels Done, Cancel, arrows,
Next"></td>
</tr>
<tr>
<td>After <b>Save</b>: <code>M3: saved</code>.</td>
<td>Editing cell <b>M4</b>.</td>
</tr>
</table>

The cells are written to flash when the output is off. If you save or edit a cell with the output on, turn the
output off before you remove power, otherwise the change is lost.

A cell can also carry its own **OVP** and **OCP**: hold **⇆** (**Edit**) and press **⇆** (**Next**) until the limit is
marked. Dashes, or zero while editing, mean that **Load** leaves the limit as it is; **Save** does not change the
limits of the cell. When a cell is loaded with the output on, its limits come into force once the voltage and the
current have fallen below them, after 2 s at the latest.

From a PC the cells are read and written with the memory commands in [../pc/scpi.md](../pc/scpi.md).

## Lock the keys

The lock keeps the knob and the keys from changing anything by accident.

1. With the output off, hold **RUN** until the bottom row reads `Keys locked` and `hold RUN`, 0.8 s.
2. While the lock is on, only **RUN** works: a short press turns the output on and off as usual. The other keys and
   the knob do nothing.
3. To unlock, hold **RUN** again for 0.8 s.

<table>
<tr>
<td><img src="../../images/150-locked.png" width="320"
alt="Main screen with a lock sign and the words Keys locked on the left of the bottom row and hold RUN on the
right"></td>
</tr>
<tr>
<td>The keys are locked.</td>
</tr>
</table>

What else to know:

- If you hold **RUN** while the output is on, the output turns off at the press and the keys lock 0.8 s later. To
  have the output on and the keys locked, lock first and then press **RUN**.
- If you hold **RUN** while you edit a setpoint, the new value is kept and the keys lock.
- A protection still turns the output off and shows the fault. With the keys locked, clear the fault with **RUN**.
- The lock is not stored: after power-up the keys are free.
- The lock does not stop a PC. To stop a PC from turning the output on, use the switches in
  [settings.md](settings.md#who-may-turn-the-output-on-and-off).

## Notes in the bottom row

A note hides the key labels; the keys still work.

| Note | When | How long | More |
|---|---|---|---|
| `RUN key may not turn output on`, `No calibration: output disabled`, `Output did not start` | **RUN** is refused | 2 s | [above](#turn-the-output-on-and-off) |
| `Off: …` | the output turns on and an auto off limit is set | 4 s | [auto-off.md](auto-off.md) |
| `Auto off: …` | the output turned itself off | until a key press | [auto-off.md](auto-off.md) |
| `PC link lost: output off` | the link watchdog fired: the PC stopped talking | until a key press | [auto-off.md](auto-off.md#the-link-watchdog) |
| `Input … V limits the output` | **V set** is too close to the input | 4 s | [above](#when-the-input-limits-the-output) |
| `PC ground may bypass CC` | the output turns on and a PC is connected | 4 s | [../safety.md](../safety.md) |
| `PC ground: current may read low` | DPS-150P: small current and a PC is connected | 4 s | [current-ranges.md](current-ranges.md#a-pc-on-the-usb-port) |
| `Turn the output off first` | you open **USB-PD input** or **Calibration** with the output on | 2 s | [settings.md](settings.md) |
| `Turn output on without load`, `Zeroing: keep the load off`, `Current zero is set`, `Zero failed: load connected?` | DPS-150P: current zero | 2 s to 6 s | [current-ranges.md](current-ranges.md#current-zero) |
| `Calibration saved`, `Calibration was not saved`, `Cannot start: check input, limits`, `Factory calibration is back`, `Factory calibration not found` | calibration | 2 s | [calibration.md](calibration.md) |

## Known limits

- The main screen has no way to type a value: a setpoint is changed digit by digit with the knob.
- A setpoint cannot be changed while a fault is shown: clear the fault first.
- With the screen asleep, the first key press only wakes the screen; **RUN** with the output on is the exception and
  turns the output off at once.

## Next

- [protections.md](protections.md): the limits and the fault screen.
- [graph-and-statistics.md](graph-and-statistics.md): the graph, **Q**, **E** and the statistics.
- [settings.md](settings.md): the menu.
