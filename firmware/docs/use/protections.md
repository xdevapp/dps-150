# What turns the output off to protect the load, and how do I set it?

For anyone who uses a DPS-150 or DPS-150P with this firmware (0.5.0). This page lists the five limits, shows how to
change them, explains the fault screen and tells what else can turn the output off.

Screens are drawn by the firmware's own code on a PC.

## The five limits

When a measured value crosses its limit, the output turns off and a fault screen appears. The limits are on the
**Power** page of the menu.

| Name on the **Power** page | Short name | Trips when | Range | Step | Factory default |
|---|---|---|---|---|---|
| **Overvoltage** | `OVP` | output voltage is over the limit | 0.00–30.00 V | 0.01 V | 30 V |
| **Overcurrent** | `OCP` | output current is over the limit | 0.000–5.100 A | 0.001 A | 5.1 A |
| **Overpower** | `OPP` | voltage times current is over the limit | 0.00–150.00 W | 0.01 W | 150 W |
| **Overheat** | `OTP` | the temperature inside the device is over the limit, or the sensor fails | 0–99 °C | 1 °C | 80 °C |
| **Input undervoltage** | `LVP` | the input voltage is under the limit | 0.00–30.00 V | 0.01 V | 4.8 V |

This firmware starts with the limits that the factory firmware left in the device. After you change a limit, it keeps
your value.

How the limits differ from the setpoints:

- **I set** limits the current: the device lowers the voltage and goes on working (`CC`). **Overcurrent** turns the
  output off. With **Overcurrent** above **I set**, the current stops at **I set** and the limit is never reached.
  Set **Overcurrent** under **I set** if you want the output to turn off instead of limiting.
- **V set** is the voltage the device holds. **Overvoltage** turns the output off if the voltage at the terminals is
  higher than the limit, for example when a load feeds voltage back.

> **A PC on the micro-USB port can let load current flow past the shunt.** Then the device measures less current than
> really flows: **I set**, **Overcurrent** and **Overpower** act too late or not at all. Use a USB isolator when the
> load shares its ground with the PC. Details: [../safety.md](../safety.md).

## Change a limit

1. Press **Home** (**Menu**) on the main screen. If the page **Power** is not open, press **<** or **>** until its
   tab is lit.
2. Turn the knob to choose the row.
3. Press **⇆** (**Edit**). One digit of the value is marked, at first the digit of whole units. The bottom row
   reads **Done**, **Cancel**, **<**, **>**.
   If there is no **Edit** label and the values are dashes, the device found no limits in its flash: see
   [../recovery.md](../recovery.md).
4. Turn the knob to change the digit; press **<** or **>** to mark another digit. The value stops at the ends of the
   range.
5. Press **Home** (**Done**). The new limit acts from this moment. **M** (**Cancel**) leaves the old limit.
6. Press **Home** (**Back**) to return to the main screen.

<table>
<tr>
<td><img src="../../images/150-power.png" width="320"
alt="Power page of the menu: Overvoltage 30.00 V (chosen), Overcurrent 5.100 A, Overpower 150.00 W, Overheat 80 °C,
Input undervoltage 5.00 V; key labels Back, arrows, Edit"></td>
<td><img src="../../images/150-limit-edit.png" width="320"
alt="Power page while Overcurrent is edited: the value reads 5.000 A with one digit marked; key labels Done, Cancel,
arrows"></td>
</tr>
<tr>
<td>The <b>Power</b> page.</td>
<td>Editing <b>Overcurrent</b>. The limit in force stays the old one until <b>Done</b>.</td>
</tr>
</table>

What else to know:

- While you edit, the old limit stays in force. Nothing changes before **Done**.
- You can change a limit with the output on. The limits are written to flash when the output is off: turn the output
  off before you remove power, otherwise the change is lost.
- A limit of 0 on **Overvoltage** or **Overheat** trips as soon as the output turns on. A limit of 0 on
  **Overcurrent** or **Overpower** trips 0.8 s later if any current flows.
- **Input undervoltage** above the present input voltage trips as soon as the output turns on. A limit of 0.00 V
  never trips.
- The main screen shows **OVP** and **OCP** all the time.
- When you set a voltage above the **OVP** limit (or closer than 0.1 V to it), the limit goes up with it: 1 V over the
  setpoint, 30 V at most, and the screen says so. The same check runs when the output is turned on. The limit never goes
  down by itself.
- From a PC: `PROT:OVP`, `PROT:OCP`, `PROT:OPP`, `PROT:OTP`, `PROT:LVP`, see [../pc/scpi.md](../pc/scpi.md).

## How the limits are checked

- The limits are checked every 5 ms while the output is on: on every screen, with the keys locked and with the screen
  asleep. With the output off nothing is checked.
- The check uses a fresh measurement, while the screen shows an average. A short peak can trip a limit without ever
  showing on the screen. The fault screen shows the values at the moment of the trip.
- If several limits are crossed at once, the fault names the first in this order: `OVP`, `OCP`, `OPP`, `OTP`, `LVP`.
- **Overcurrent** and **Overpower** are silent for the first 0.8 s after the output turns on, so that the charging
  of the capacitors in the load does not trip them. **Overvoltage**, **Overheat** and **Input undervoltage** act from
  the first moment. During these 0.8 s the current is still limited to **I set**.
- **Overheat** also trips when the temperature sensor gives no valid value (open or shorted, or outside −40 °C to
  150 °C). The fault then reads `Temperature sensor fault`.

## The fault screen

When a protection trips:

1. The output turns off.
2. The device plays the alarm sound (**System → Alarm sound**, **Alarm volume**) and wakes the screen.
3. Whatever you were doing ends: an open list of options closes without a change, an edited setpoint or limit goes
   back to its old value, a running calibration stops and saves nothing.
4. The main screen opens with a red box.

The screen shows:

- at the top right, in red, the short name of the limit (`OVP`, `OCP`, `OPP`, `OTP`, `LVP`) or `FAULT`;
- the rows **V set**, **I set** and, in red, the limit that tripped;
- in the box, the title, for example `OCP: output off`, and the cause, for example
  `5.012 A is over the 5.000 A limit`: the measured value first, then the limit;
- the key labels **Menu** and **Reset**.

<table>
<tr>
<td><img src="../../images/150-fault-ovp.png" width="320"
alt="Fault screen: red OVP label, red row OVP 30.00 V, box with OVP: output off and 30.12 V is over the 30.00 V
limit, key labels Menu and Reset"></td>
<td><img src="../../images/150-fault-ocp.png" width="320"
alt="Fault screen: red OCP label, red row OCP 5.000 A, box with OCP: output off and 5.012 A is over the 5.000 A
limit"></td>
</tr>
<tr>
<td>Overvoltage.</td>
<td>Overcurrent.</td>
</tr>
<tr>
<td><img src="../../images/150-fault-opp.png" width="320"
alt="Fault screen: red OPP label, red row OPP 150.00 W, box with OPP: output off and 150.40 W is over the 150.00 W
limit"></td>
</tr>
<tr>
<td>Overpower.</td>
</tr>
</table>

<table>
<tr>
<td><img src="../../images/150-fault-otp.png" width="320"
alt="Fault screen: red OTP label, red row OTP 80 °C, box with OTP: output off and 81.2 °C is over the 80 °C
limit"></td>
<td><img src="../../images/150-fault-sensor.png" width="320"
alt="Fault screen: red OTP label, red row OTP 80 °C, box with OTP: output off and Temperature sensor fault"></td>
</tr>
<tr>
<td>Overheat.</td>
<td>The temperature sensor gives no valid value.</td>
</tr>
<tr>
<td><img src="../../images/150-fault-lvp.png" width="320"
alt="Fault screen: red LVP label, red row LVP 5.00 V, box with LVP: output off and Input 4.80 V is under the 5.00 V
limit"></td>
</tr>
<tr>
<td>Input undervoltage.</td>
</tr>
</table>

### Clear a fault

1. Read the cause and remove it: disconnect the load, let the device cool, check the power source.
2. Press **⇆** (**Reset**). The box goes away and the main screen is back, with the output off.
   **RUN** does the same: the first press of **RUN** only clears the fault.
3. Press **RUN** to turn the output on again.

While the fault is shown, **Home** (**Menu**) still opens the menu, so you can change a limit; the knob and **M** do
nothing. Turning the output on from a PC also clears the fault.

| Fault text | Likely cause | What to do |
|---|---|---|
| `… V is over the … V limit` | **V set** is above **Overvoltage**, or the load pushes voltage into the output | lower **V set** or raise the limit; for a battery see [../safety.md](../safety.md) |
| `… A is over the … A limit` | the load takes more than **Overcurrent** and **I set** is above the limit | lower **I set** under the limit if you want limiting instead |
| `… W is over the … W limit` | voltage times current is above **Overpower** | lower **V set** or **I set** |
| `… °C is over the … °C limit` | the device is hot | let it cool; the temperature is on the **About** page |
| `Temperature sensor fault` | the sensor is open or shorted | the output turns off again at every switch-on until the sensor works; the **About** page shows dashes for **Temperature** |
| `Input … V is under the … V limit` | the power source sags under load or gives a lower voltage than you expect | use a stronger source, lower the load, or lower the limit |
| `Measurement stopped` | see [below](#fault-measurement-stopped) | |
| `Fast current protection tripped`, `Current limit does not hold` | DPS-150P, see [below](#dps-150p-two-more-current-protections) | |

## Fault: Measurement stopped

The firmware watches itself. The output turns off if, with the output on,

- no new measurement arrives for 50 ms, or
- the main program loop does not run for 2 s.

The screen shows `FAULT`, `Fault: output off` and `Measurement stopped`. Clear it like any fault. If it comes back,
remove power and connect it again.

<table>
<tr>
<td><img src="../../images/150-fault-hang.png" width="320"
alt="Fault screen: red FAULT label, rows V set, I set and OVP, box with Fault: output off and Measurement
stopped"></td>
</tr>
<tr>
<td>The firmware stopped measuring.</td>
</tr>
</table>

## DPS-150P: two more current protections

The DPS-150 does not have these two.

### Fast current protection

On the DPS-150P the hardware also turns the output off, without waiting for the 5 ms check, and keeps it off until the
firmware clears it.

- Its threshold follows **Overcurrent**: about 0.5 A above the limit.
- **With Overcurrent at 5.100 A the fast protection has no threshold.** 5.100 A is the factory default.
  Set **Overcurrent** to 5.099 A or lower to have the fast protection.
- It also acts during the first 0.8 s after switch-on, when the software **Overcurrent** is silent.
- The fault reads `OCP: output off` and `Fast current protection tripped`. No measured value is shown.
- After a trip the firmware clears it within a few milliseconds. If you press **RUN** before that, the bottom
  row reads `Output did not start`: press **RUN** again.

### Current limit does not hold

In `CC` the output also turns off if the current stays clearly above **I set**:

- above 1.1 × **I set**, or above 2 × **I set** when **I set** is under 0.5 A;
- for 50 ms in a row;
- only with **I set** above 0.08 A;
- not during the first 0.8 s after switch-on and not during 0.5 s after **I set** changes.

The fault reads `OCP: output off` and `Current limit does not hold`.

<table>
<tr>
<td><img src="../../images/150p-fault-fast-ocp.png" width="320"
alt="DPS-150P fault screen: red OCP label, red row OCP 2.000 A, box with OCP: output off and Fast current protection
tripped"></td>
<td><img src="../../images/150p-fault-cc-lost.png" width="320"
alt="DPS-150P fault screen: red OCP label, red row OCP 5.100 A, box with OCP: output off and Current limit does not
hold"></td>
</tr>
<tr>
<td>DPS-150P: the fast current protection, here with <b>Overcurrent</b> at 2.000 A.</td>
<td>DPS-150P: the current stayed above <b>I set</b>.</td>
</tr>
</table>

## Switch-on, switch-off and falling voltage

- After power-up the output is always off. Only **RUN** or a command from a PC turns it on.
- At switch-on the protections act from the first step. If one trips in the middle of the switch-on, the switch-on
  stops and the output stays off.
- The DPS-150P always turns the output on in the A current range: [current-ranges.md](current-ranges.md).
- Switch-off is the same for the key, a PC command, a protection and auto off: the regulator setpoints go to their
  off values and the power stage is disabled at once.
- A rise of **V set** with the output on goes to the regulator at once. A fall goes down no faster than 50 V/s.
  Without a load a faster fall returns the energy of the output capacitors to the input, and a USB-PD source can shut
  down because of it.
- The voltage at the terminals can fall slower than the setpoint when no load is connected.

## Why is the output off?

The device remembers the last cause. On the screen you see a fault box or a note in the bottom row; a PC reads the
cause with `OUTP:REAS?`.

| Cause | On the screen | `OUTP:REAS?` |
|---|---|---|
| it has not been on since power-up | nothing | `NONE` |
| **RUN** pressed | nothing | `KEY` |
| command from the PC | nothing | `PC` |
| auto off: time, charge, current | `Auto off: …`, see [auto-off.md](auto-off.md) | `TIME`, `CHARGE`, `CURRENT` |
| the load stayed at the current limit, see [the fuse](auto-off.md#the-fuse) | `Fuse: current limit reached` | `FUSE` |
| the PC went silent | `PC link lost: output off` | `LINK` |
| a calibration ended or stopped | the calibration screen | `CAL` |
| a limit tripped | fault box | `OVP`, `OCP`, `OPP`, `OTP`, `LVP` |
| measurement stopped | fault box, `FAULT` | `HANG` |
| DPS-150P: fast current protection | fault box, `OCP` | `FAST` |
| DPS-150P: current limit does not hold | fault box, `OCP` | `CC` |
| the output is on | `ON` | `ON` |

The full list of commands is in [../pc/scpi.md](../pc/scpi.md).

## Known limits

- The limits protect only while the output is on.
- **Overcurrent** and **Overpower** do not act during the first 0.8 s after switch-on.
- The software check runs every 5 ms: an event shorter than that can pass between two checks.
- The protections see the current through the shunt only. Current that returns through the ground of a connected PC
  goes past the shunt and the device does not see it: [../safety.md](../safety.md).
- The limits do not stop a battery on the output from feeding current back into the device:
  [../safety.md](../safety.md).

## Next

- [auto-off.md](auto-off.md): turn the output off after a time, a charge, or when the current falls.
- [settings.md](settings.md): the alarm sound and its volume.
- DPS-150P: [current-ranges.md](current-ranges.md).
