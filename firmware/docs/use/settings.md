# What is in the menu, and what does each setting do?

For anyone who uses a DPS-150 or DPS-150P with this firmware (0.8.1). This page goes through the menu: how to move
in it, every row of the **System** page, the **About** page and the **Board check** screen.

Screens are drawn by the firmware's own code on a PC.

## Move in the menu

The menu has three pages. Their names are the tabs at the top: **Power**, **System**, **About**.

1. On the main screen press **Home** (**Menu**). The menu opens on the page you used last.
2. Press **<** or **>** to change the page. After the last page comes the first.
3. Turn the knob to choose a row. The **System** page is longer than the screen: it scrolls, and a bar at the right
   edge shows where you are.
4. Press **⇆**. Its label says what happens:
   - **Edit** (page **Power**): change a limit digit by digit, see [protections.md](protections.md);
   - **Open** (page **System**): open the list of values of this row;
   - **Switch** (page **System**, the last three rows): turn the switch on or off at once;
   - **Check** (page **About**): open **Board check**.
5. Press **Home** (**Back**) to return to the main screen.

In a list of values:

1. Turn the knob to a value. A bar at the left marks the stored value; the title shows the position, for example
   `3/4`. Sound, brightness and theme are tried out at once while you turn.
2. Press **⇆** (**OK**) to take the value, or **Home** (**Back**) to leave the old one.

**RUN** works as usual everywhere in the menu.

| Page | What is there | Described in |
|---|---|---|
| **Power** | the five protection limits | [protections.md](protections.md) |
| **System** | sound, screen, input, calibration, auto off, switches | this page |
| **About** | model, firmware version, serial number, calibration, input voltage, temperature | [below](#the-about-page) |

## The System page

<table>
<tr>
<td><img src="../../images/150-system.png" width="320"
alt="System page of the DPS-150, top: Key sound 5 % (chosen), Melody volume 20 %, Alarm volume 30 %, Alarm sound
Triple, Screen off after 5 min, Brightness 71 %; key labels Back, arrows, Open"></td>
<td><img src="../../images/150-system-2.png" width="320"
alt="System page of the DPS-150 scrolled: Alarm volume 30 %, Alarm sound Triple, Screen off after 5 min, Brightness
71 %, Theme Dark, USB-PD input 20 V (chosen)"></td>
</tr>
<tr>
<td>DPS-150, the first rows.</td>
<td>DPS-150, scrolled down.</td>
</tr>
<tr>
<td><img src="../../images/150-system-3.png" width="320"
alt="System page of the DPS-150, end: Output off after Never, Output off at Never, Output off below Never, RUN key
turns output on On, PC may turn output on On, PC may turn output off Off (chosen); key label Switch"></td>
</tr>
<tr>
<td>DPS-150, the last rows with the three switches.</td>
</tr>
</table>

<table>
<tr>
<td><img src="../../images/150p-system.png" width="320"
alt="System page of the DPS-150P, top: Key sound 5 % (chosen), Melody volume 20 %, Alarm volume 30 %, Alarm sound
Triple, Screen off after 5 min, Brightness 71 %"></td>
<td><img src="../../images/150p-system-2.png" width="320"
alt="System page of the DPS-150P scrolled: Screen off after 5 min, Brightness 71 %, Theme Dark, USB-PD input 20 V
(chosen), Calibration Factory, Output off after Never"></td>
</tr>
<tr>
<td>DPS-150P, the first rows.</td>
<td>DPS-150P, scrolled down.</td>
</tr>
<tr>
<td><img src="../../images/150p-zero-off.png" width="320"
alt="System page of the DPS-150P, end: Output off after, Output off at, Output off below, all Never, Current range
Auto, Current zero Factory (chosen), RUN key turns output on On; the note Turn output on without load in the bottom
row"></td>
</tr>
<tr>
<td>DPS-150P: the rows <b>Current range</b> and <b>Current zero</b>, which the DPS-150 does not have.</td>
</tr>
</table>

All rows, in the order of the screen:

| Row | Values | At first | What it does |
|---|---|---|---|
| **Key sound** | `Off`, 2, 5, 10, 15, 20, 30, 50, 70, 100 % | 5 % | volume of the click at each key press |
| **Melody volume** | the same ten values | 20 % | volume of the start-up melody, the tones of **Load** and of a refusal, and sounds played from a PC |
| **Alarm volume** | the same ten values | 30 % | volume of the alarm at a fault and of the tones at auto off |
| **Alarm sound** | `Triple`, `Siren`, `Chime`, `Beeps`, `Long` | `Triple` | the sound played at a fault |
| **Screen off after** | `Never`, 1, 2, 5, 10, 15, 30, 60 min | 5 min | see [Screen sleep](#screen-sleep) |
| **Brightness** | 14 steps: 7, 14, 21, 29, 36, 43, 50, 57, 64, 71, 79, 86, 93, 100 % | 71 % | brightness of the backlight |
| **Theme** | `Dark`, `Light` | `Dark` | colours of the screen |
| **Language** | `English`, `Русский` | `English` | language of the screens, see [Language](#language) |
| **USB-PD input** | DPS-150: 9, 12, 15, 20 V. DPS-150P: 9, 12, 20, 28 V | DPS-150: 20 V. DPS-150P: 28 V | see [USB-PD input](#usb-pd-input) |
| **Calibration** | shows `Factory`, `User` or `None`; opens the list of calibrations | `Factory` | see [calibration.md](calibration.md) |
| **Output off after** | `Never`, 1 min to 24 h | `Never` | see [auto-off.md](auto-off.md) |
| **Output off at** | `Never`, 40 mAh to 50 Ah | `Never` | see [auto-off.md](auto-off.md) |
| **Output off below** | `Never`; DPS-150: 5 mA to 1 A; DPS-150P: 1 mA to 1 A | `Never` | see [auto-off.md](auto-off.md) |
| **Fuse: off at I limit** | `Off`, 0.2, 0.5, 1, 3 s | `Off` | see [auto-off.md](auto-off.md#the-fuse) |
| **Soft start** | `Off`, 0.5, 1, 2, 5 s | `Off` | see [auto-off.md](auto-off.md#soft-start) |
| **Current range** (DPS-150P only) | `Auto`, `A only` | `Auto` | see [current-ranges.md](current-ranges.md) |
| **Current zero** (DPS-150P only) | `Factory`, `Measured` | `Factory` | see [current-ranges.md](current-ranges.md#current-zero) |
| **RUN key turns output on** | `On`, `Off` | `On` | see [switches](#who-may-turn-the-output-on-and-off) |
| **PC may turn output on** | `On`, `Off` | `On` | see [switches](#who-may-turn-the-output-on-and-off) |
| **PC may turn output off** | `On`, `Off` | `On` | see [switches](#who-may-turn-the-output-on-and-off) |

### Sound

- While you turn the knob in the list of **Key sound**, **Melody volume**, **Alarm volume** or **Alarm sound**, the
  device plays the sound at that setting.
- `Off` in **Alarm volume** makes a fault and an auto off silent: only the screen tells you.
- `Off` in **Key sound** removes the click.

### Language

The texts change while you turn the knob; **Back** restores the old language. The choice is kept after a power cut.
Units, `CV`/`CC` and the names of the protections (`OVP`, `OCP` and so on) stay as they are, as do the commands for the PC.

<table>
<tr>
<td><img src="../../images/150-russian.png" width="320" alt="Main screen in Russian with the output on: ВКЛ, CV, Уст. V, Уст. I"></td>
<td><img src="../../images/150-russian-system.png" width="320" alt="System page in Russian with the row Язык Русский chosen"></td>
</tr>
</table>

### Brightness and theme

The screen changes while you turn the knob, so you see the result before **OK**. **Back** restores the old value.

<table>
<tr>
<td><img src="../../images/150-brightness.png" width="320"
alt="List of values titled Brightness, position 1/14: 7 % (chosen), 14 %, 21 %, 29 %, 36 %, 43 %; key labels Back
and OK"></td>
<td><img src="../../images/150-light.png" width="320"
alt="System page in the light theme with the row Theme Light chosen"></td>
</tr>
<tr>
<td>The list of <b>Brightness</b>.</td>
<td>The <b>System</b> page in the <code>Light</code> theme.</td>
</tr>
<tr>
<td><img src="../../images/150-main-light.png" width="320"
alt="Main screen in the light theme: output off, V set 6.00 V, I set 1.000 A, OVP 30.00 V, OCP 5.000 A, Q 0.000 mAh,
E 0.000 mWh"></td>
</tr>
<tr>
<td>The main screen in the <code>Light</code> theme.</td>
</tr>
</table>

### Screen sleep

**Screen off after** turns the screen and its backlight off when nobody touches the device.

- The time counts from the last key press or knob click, with the output on or off. While a fault is shown or a
  calibration runs, the screen stays on.
- With the screen asleep, the first key press or knob click only wakes the screen. It does nothing else.
- **RUN** is the exception when the output is on: it turns the output off at once and wakes the screen.
- A fault, an auto off and a lost PC link wake the screen.
- Turning the output on from a PC wakes the screen.
- When the screen goes to sleep, an open list of values closes without a change, and a setpoint or limit that is
  being edited keeps its new value.
- `Never` keeps the screen on.

### USB-PD input

This row is the voltage that the device asks from a USB-C Power Delivery source. A source that cannot give this
voltage gives a lower one. The voltage that really arrives is on the **About** page, row **Input**.

The output cannot be higher than about 0.1 V below the input:
[main-screen.md](main-screen.md#when-the-input-limits-the-output).

> **DPS-150P with a 28 V source:** read the note about the input in [../safety.md](../safety.md). The device asks
> for 28 V until you choose another level. If you do not need more than about 19 V at the output, choose 20 V.

1. Turn the output off. With the output on the device answers `Turn the output off first`.
2. In the menu, page **System**, choose **USB-PD input** and press **⇆** (**Open**).
3. Turn the knob to the voltage and press **⇆** (**OK**). The device asks the source for the new voltage at once.
4. Press **>** to go to the page **About** and read **Input**.
   If **Input** shows another voltage, the source does not offer the one you chose.

The choice is stored and asked for again at each power-up. A voltage calibration of your own belongs to one input
level: [calibration.md](calibration.md).

<table>
<tr>
<td><img src="../../images/150-pd-choice.png" width="320"
alt="List of values titled USB-PD input on the DPS-150, position 3/4: 9 V, 12 V, 15 V (chosen), 20 V with a bar that
marks the stored value"></td>
<td><img src="../../images/150p-pd-choice.png" width="320"
alt="List of values titled USB-PD input on the DPS-150P, position 4/4: 9 V, 12 V, 20 V with a bar that marks the
stored value, 28 V (chosen)"></td>
</tr>
<tr>
<td>DPS-150: 9, 12, 15, 20 V.</td>
<td>DPS-150P: 9, 12, 20, 28 V.</td>
</tr>
</table>

From a PC: `SYST:PD 12`, `SYST:PD?`. With the output on the command gives error -221; a voltage that this model does
not have gives -222.

### Who may turn the output on and off

Three switches at the end of the **System** page. Choose the row and press **⇆** (**Switch**): the switch changes at
once.

| Switch | When it is `Off` |
|---|---|
| **RUN key turns output on** | **RUN** does not turn the output on; the bottom row reads `RUN key may not turn output on`. **RUN** still turns the output off. |
| **PC may turn output on** | `OUTP ON` from a PC is refused with error -203, `Command protected`. |
| **PC may turn output off** | `OUTP OFF` and `*RST` from a PC are refused with error -203. |

What the switches do not change:

- The protections, auto off and the link watchdog always turn the output off.
- A calibration started on the screen turns the output on by itself, whatever the first switch says.
- A PC program can change the three switches with the `OUTP:PERM:…` commands. The switches guard against a mistake
  of a program, not against a program that sets out to get around them.

The commands are in [../pc/scpi.md](../pc/scpi.md).

## The About page

The page only shows values; the knob does nothing here.

| Row | Meaning |
|---|---|
| **Model** | `DPS-150` or `DPS-150P`: the model this firmware file is built for |
| **Firmware** | the version of this firmware, `0.8.1` |
| **Serial** | 24 hexadecimal digits: the identity number of the microcontroller. `*IDN?` gives the same number to a PC |
| **Calibration** | `Factory`: the factory calibration is in use. `User`: a calibration of your own is in use, in whole or in part. `None`: no valid calibration was found and the output is disabled |
| **Input** | the input voltage, in 0.1 V steps |
| **Temperature** | the temperature inside the device, in 0.1 °C steps; dashes if the sensor gives no valid value |

<table>
<tr>
<td><img src="../../images/150-about.png" width="320"
alt="About page of the DPS-150: Model DPS-150, Firmware 0.5.0, a made-up serial number, Calibration Factory, Input
20.0 V, Temperature 25.0 °C; key labels Back, arrows, Check"></td>
<td><img src="../../images/150p-about.png" width="320"
alt="About page of the DPS-150P: Model DPS-150P, Firmware 0.5.0, a made-up serial number, Calibration Factory, Input
20.0 V, Temperature 25.0 °C"></td>
</tr>
<tr>
<td>DPS-150. The serial number in the picture is made up.</td>
<td>DPS-150P. The serial number in the picture is made up.</td>
</tr>
</table>

If **Model** does not match the name on the case, the wrong file is installed: see [../install.md](../install.md)
before you do anything else.

## Board check

A screen to test the keys, the knob and the USB connection.

1. Open the **About** page and press **⇆** (**Check**).
2. Press each key. The box of the key lights while it is down and stays marked after you release it.
3. Turn the knob. **Encoder** counts the clicks, up in one direction and down in the other.
4. Read the other rows:
   - **Brightness**: the brightness step, 1 to 14;
   - **Set voltage**, **Set current**: the setpoints;
   - **Calibration**: `factory`, `user` or `none`;
   - `USB`: lit when a PC has set up the USB connection; `USB: open` when a program on the PC has the port open;
   - `PD`: the input voltage level that is asked from the source.
5. Hold **Home** to leave. The title reminds you: `hold Home: exit`.

On this screen the keys do nothing else. **RUN** does not turn the output on; it still turns the output off.

<table>
<tr>
<td><img src="../../images/150-board-check.png" width="320"
alt="Board check screen: boxes for the keys Home, M, left, right, swap and RUN with M lit; Encoder 2, Brightness 10,
Set voltage 6.00 V, Set current 1.000 A, Calibration factory; at the bottom OFF, USB, PD 15 V"></td>
</tr>
<tr>
<td><b>Board check</b> while <b>M</b> is held.</td>
</tr>
</table>

## Where the settings are kept

- This firmware keeps its settings in one flash sector of its own: at `0x0803F000` on the DPS-150 and at
  `0x0803E800` on the DPS-150P. It never writes to the sectors that hold the factory calibration.
- Stored: the setpoints, the six memory cells, the five limits, every row of the **System** page, the battery
  capacity of the statistics, your own calibration and, on the DPS-150P, the current zero.
- Not stored: the key lock, the counters, the graph, the statistics, and the auto off limits and the link
  watchdog set from a PC.
- The setpoints are stored 2 s after their last change, also with the output on.
- Everything else is written only while the output is off. **If you change a setting with the output on, it is
  written when the output turns off. If power is removed before that, the change is lost.**

The format is described in [../develop/internals.md](../develop/internals.md).

## Known limits

- There is no command that puts all settings back to their first values. Calibration alone can go back:
  [calibration.md](calibration.md#go-back-to-the-factory-calibration).
- The menu texts are in English only.
- The screen sleeps with the output on too: a dark screen does not mean that the output is off.

## Next

- [protections.md](protections.md): the **Power** page.
- [auto-off.md](auto-off.md): the three **Output off** rows.
- [calibration.md](calibration.md): the **Calibration** row.
- DPS-150P: [current-ranges.md](current-ranges.md).
