# What are the known shortcomings of the factory firmware?

For owners who compare the factory firmware with this one. The table lists what the factory firmware does, how sure
that is, how you can see it yourself where that is possible, and what this firmware does instead. The limits of this
firmware are at the end of the page.

The rows are about the factory firmware **V1.6 of the DPS-150P**; rows 21 and 22 are about the board. How the
factory firmware works in general: [factory-firmware.md](factory-firmware.md).

**Evidence** is one of:

- `seen in the firmware`: follows from the program of the factory firmware or of its bootloader;
- `measured on the test unit`: observed on a device;
- `reported by others`: published by someone else; the source is named.

**Kind** is `defect` where the behaviour can mislead you or leave a fault unanswered, and `different choice` where it
is a design choice that this firmware makes differently.

## Readings

| No | Factory firmware | Model, version | Evidence | How to see it | Kind | This firmware |
|---|---|---|---|---|---|---|
| 1 | When the measured output voltage is within 0.05 V of the setpoint, the display shows the setpoint and not the measurement. The value sent to the PC is replaced too. | DPS-150P V1.6 | seen in the firmware | Set 5.00 V, turn the output on with no load and compare the display with a multimeter that resolves 1 mV. | defect | Always shows the measurement. |
| 2 | With the output on and a setpoint below 0.07 V the display shows the setpoint. With the output off and less than 0.07 V measured it shows 0. | DPS-150P V1.6 | seen in the firmware | | defect | Shows the measurement. |
| 3 | In CC mode, when the measured current is within 3 mA of the setpoint, the display shows the setpoint. With a setpoint of a few mA the µA and mA measurement is hidden completely. | DPS-150P V1.6 | seen in the firmware | Set 5 V and 2 mA, short the output through an ammeter and compare. | defect | Shows the measurement. |
| 4 | The calibration segment for the voltage reading is chosen by the setpoint, not by the measured voltage. In CC mode and with the output off the reading is computed with a segment that may not fit it. | DPS-150P V1.6 | seen in the firmware | | defect | **The same.** `cal_output_voltage` in `app/core/calib.c` chooses the segment by the setpoint. |
| 5 | When the range narrows, the averages of the µA and mA ranges still hold older samples. For the first 50 ms the reading and the next range choice include them. | DPS-150P V1.6 | seen in the firmware | | defect | Each range is averaged only over the time spent in it, and the first 10 ms after a change are discarded (`DMA1_CH1_Handler` in `app/hw/adc.c`). |

## Protections

| No | Factory firmware | Model, version | Evidence | How to see it | Kind | This firmware |
|---|---|---|---|---|---|---|
| 6 | The software protections (OVP, OCP, OPP, OTP, LVP) are checked once every 500 ms, and only while the main screen or the graph is shown. In the menu and on the About screen no check runs. | DPS-150P V1.6 | seen in the firmware | | defect | Checked every 5 ms in an interrupt, on every screen. OCP and OPP are silent for the first 0.8 s after turn-on. |
| 7 | The threshold of the hardware current protection is set at start only. After you change the OCP limit, the hardware keeps the old threshold until the next restart. With the default OCP limit of 5.1 A there is no hardware threshold. | DPS-150P V1.6 | seen in the firmware | | defect | The threshold follows the OCP limit at once. With an OCP limit of 5.1 A there is no hardware threshold either: the formula is the same. |
| 8 | There is no watchdog and no other supervision. A firmware that has stopped does not turn the output off. | DPS-150P V1.6 | seen in the firmware; measured on the test unit: the firmware stops when SWD and micro-USB are connected at the same time | | defect | The output turns off if no measurement arrives for 50 ms or if the main loop stands still for 2 s (`Fault`, `Measurement stopped`); a processor fault turns the power stage off. The same limit in part: these checks run on the same microcontroller; the hardware watchdog timer is not used. |
| 9 | A temperature of 100 °C or more is replaced by 0. At such a temperature OTP does not trip. A shorted sensor reads as 0 °C. | DPS-150P V1.6 | seen in the firmware | | defect | A sensor reading outside -40 to 150 °C is a fault: the output turns off with `Temperature sensor fault`. |
| 10 | Setpoints written from the PC are taken without a bounds check, for example 31 V or 6 A. | DPS-150P V1.6 | seen in the firmware | | defect | More than 30 V or 5.1 A is refused with error -222. |
| 11 | When the output is more than 1.5 V above the setpoint for 300 measurements, the firmware turns the output off and turns it on again by itself once the voltage has fallen. | DPS-150P V1.6 | seen in the firmware | | different choice | The output never turns on by itself. A voltage above the OVP limit turns it off until you turn it on again. |
| 12 | The label `REP` does not mean reverse polarity. It appears when, in CC mode, the current is above 1.1 times the setpoint. | DPS-150P V1.6 | seen in the firmware | | different choice (naming) | The same check on the DPS-150P, shown as `Current limit does not hold`. |
| 13 | **RUN** lowers the voltage setpoint to the input voltage minus 0.2 V without a message when the setpoint is higher. | DPS-150P V1.6 | seen in the firmware | Feed the device with 12 V, set 20 V and press **RUN**: the setpoint changes. | different choice | Keeps your setpoint and shows `Input … V limits the output`. |

## Current ranges

| No | Factory firmware | Model, version | Evidence | How to see it | Kind | This firmware |
|---|---|---|---|---|---|---|
| 14 | The output turns on in the range that happens to be active, normally µA: both range switches are open and the load current starts through the 100 Ω resistor. Only the comparators on the board widen the range; the program never does. | DPS-150P V1.6 | seen in the firmware | | different choice | Turns on in range A. It narrows the range no sooner than 0.5 s after turn-on and only after 50 ms of a small current. Besides the comparators the program widens the range at 0.6 mA, at 60 mA and at 0.1 A on the A channel. |
| 15 | The calibration of the µA and mA ranges (keys **<** and **>** held at power-on) takes the current as 1 V divided by the nominal value of the resistor on the output. It does not measure it. | DPS-150P V1.6 | seen in the firmware | | different choice | Calibration by your meter: you enter what an ammeter shows. See [../use/calibration.md](../use/calibration.md). |

## Settings, PC and updates

| No | Factory firmware | Model, version | Evidence | How to see it | Kind | This firmware |
|---|---|---|---|---|---|---|
| 16 | USB-PD: the firmware always requests the highest voltage (28 V). There is no choice in the menu. | DPS-150P V1.6 | seen in the firmware | Look for a setting of the input voltage in the menu. | different choice | `System` → `USB-PD input`: 9, 12, 20 or 28 V on the DPS-150P; 9, 12, 15 or 20 V on the DPS-150. |
| 17 | While the PC program is connected, the keys of the device do nothing. | DPS-150P V1.6 | seen in the firmware; reported by others (manufacturer's manual) | Connect the manufacturer's PC program and press a key. | different choice | The keys always work. **RUN** turns the output off at any time. |
| 18 | When the check after saving the settings fails, the save routine calls itself again, with no limit on the number of attempts. On a worn flash sector this can stop the firmware. | DPS-150P V1.6 | seen in the firmware | | defect | One attempt. A failed save is reported: `SYSTem:SAVE` answers with error -200. |
| 19 | Any line received on the UART pads (P3) in the first 200 ms after power-on starts the calibration mode for the test bench. | DPS-150P V1.6 | seen in the firmware | | different choice | Does not use the UART. |
| 20 | The bootloader does not check that an image is meant for this device or is complete. A file whose name starts with `A` and six hexadecimal digits is written to the address in the name. After every update the first bytes of the factory settings sector are set to 0, so the factory firmware starts with default settings. | DPS-150P bootloader (CRC-32 `0x2206E2CF`) | seen in the firmware | | defect | **The same bootloader installs this firmware**, so the same care is needed: [../install.md](../install.md). The settings of this firmware are in another sector and survive an update. |

## Properties of the board

These do not depend on the firmware.

| No | What | Model | Evidence | How to see it | This firmware |
|---|---|---|---|---|---|
| 21 | A shared ground with the PC lets a part of the load current flow past the shunts: the current limit and the reading are too low. 1.6 A was measured at a displayed 1.000 A. | DPS-150 | reported by others ([opendps150](https://github.com/nerdmaennchen/opendps150)) | | The same. It reminds you on the screen: `PC ground may bypass CC`. See [../safety.md](../safety.md). |
| 22 | Output ripple above the stated 10 mV: spikes of about 50 mV, and 45 to 70 mV. | DPS-150 and DPS-150P | reported by others ([mysku](https://mysku.club/blog/aliexpress/109287.html), [iXBT](https://www.ixbt.com/live/power/kompaktnyy-dc-preobrazovatel-obzor-fnirsi-dps-150p.html)) | Look at the output with an oscilloscope. | The same. |

Row 21 and the DPS-150P: its sense resistors are also in the negative lead, at the V- terminal, so the same
care applies. This firmware shows the same reminder there.

The manufacturer's [software page](https://www.fnirsi.com/pages/software) lists no firmware image for the DPS-150 and
the DPS-150P. For the consequences see [../recovery.md](../recovery.md).

## Limits of this firmware

- **DPS-150P: there is no way back to the factory firmware.** No factory image is published and the flash is
  read-protected.
- **DPS-150: the way back leads to FNIRSI V1.3 or to the image of the twin Joy-it JT-PSM01.**
- It speaks the factory PC protocol with some differences: [../pc/fnirsi-protocol.md](../pc/fnirsi-protocol.md). The
  manufacturer's PC program was not tried.
- The readings are not replaced by the setpoint (row 1), so with the factory calibration you see the deviation of
  your device, which can be some tens of millivolts. Your own calibration removes it:
  [../use/calibration.md](../use/calibration.md).
- Row 4: the voltage reading uses the calibration segment of the setpoint.
- Row 8: there is no hardware watchdog timer.
- DPS-150P: while the output is off the range is always A. A current that an external source pushes through the
  terminals is then not shown in µA or mA.
- DPS-150P: a load whose current keeps crossing 40 mA or 0.4 mA makes the range change again and again; the
  readings of the 10 ms after each change are discarded. `System` → `Current range` → `A only` stops the changes.
- DPS-150P: the PC command that enters the bootloader is not there; use the **M** key. On the DPS-150 that command
  works only with the bootloader build whose CRC-32 is `0x21695B05`.
- DPS-150P: 15 V cannot be requested from a USB-PD source.

What works on which model: [../status.md](../status.md).
