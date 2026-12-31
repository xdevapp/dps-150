# What is inside the DPS-150P?

For people who repair or modify a FNIRSI DPS-150P, or write their own firmware for it. This page says how the board
differs from the DPS-150, how the three current ranges and the hardware current protection work, and how the flash is
used. Read [dps150.md](dps150.md) first: everything that the two boards share is described there.

Pin functions without a named source are the ones this firmware uses; you can check them in `app/hw/power.c`,
`app/hw/adc.c`, `app/hw/board.c` and `app/core/model.h`.

## The two boards side by side

| | DPS-150 | DPS-150P |
|---|---|---|
| Printed on the board | `V0.1`, `V1.0` | `DPS-150P V0.7` |
| Microcontroller | AT32F415CCT7, LQFP48 | AT32F415 family, LQFP64, marking removed |
| USB-PD chip | CH224K: 9, 12, 15, 20 V | CH224A: 9, 12, 20, 28 V |
| Current sensing | one range | three ranges: µA, mA, A |
| Sense resistors | `R005`, `R010` | `R008` and a second shunt without a marking; 100 Ω and 1 Ω near the V- terminal |
| Hardware current protection | none | on the pins PF4, PC8, PC9 |
| Input voltage divider | 14.3 | 12.0 |
| Debug pads | P2 (SWD), P3 (UART) | the same row with the same names |
| Bootloader key | **Home** | **M** |

## Chips on the V0.7 board

These markings are reported by others: they were read from the board in the
[video](https://www.youtube.com/watch?v=H3nD1R0gRrA) and the
[article](https://curiousscientist.tech/blog/fnirsi-dps-150p-review) by Curious Scientist. The bottom side of the
board is shown in a [video by Porterlv](https://www.youtube.com/watch?v=BEscr3-zZPE).

| Marking | Part | Key data from the part's datasheet |
|---|---|---|
| `0702LS`, Infineon logo | BSC0702LS, N-channel MOSFET | 60 V, 2.7 mΩ |
| `5C410L` | onsemi NTMFS5C410NL, N-channel MOSFET | 40 V, 0.82 mΩ |
| `T062` (MSOP8) | TI TLV9062, dual op-amp | supply up to 5.5 V |
| `C175` (SOT23-6, near the microcontroller) | TI SN74LVC2G17, two Schmitt-trigger buffers | |
| WCH logo | CH224A, USB-PD sink controller | up to 28 V |
| `R008` | current shunt | 8 mΩ |
| `1000`, `1R00` (near the V- terminal) | sense resistors | 100 Ω and 1 Ω |
| 220 µF capacitors | electrolytic | rated 35 V |

## Microcontroller pins

The pins of the [DPS-150 table](dps150.md#microcontroller-pins) have the same functions here, except PB8. The
DPS-150P adds these:

| Pin | Direction | Function |
|---|---|---|
| PC4 | analog in (ADC channel 14) | output current, µA range |
| PC5 | analog in (ADC channel 15) | output current, mA range |
| PA3 | analog in | output current, A range; measured in every range |
| PC7 | out | 1 = the 100 Ω resistor is bypassed |
| PC6 | out | 1 = the 1 Ω resistor is bypassed |
| PC1 | in, pull-down, interrupt on the rising edge | comparator: the current is too high for the µA range |
| PC0 | in, pull-down, interrupt on the rising edge | comparator: the current is too high for the mA range |
| PF4 | TMR5 CH1, PWM 4 kHz, period 18 000 steps | reference of the hardware current protection |
| PC8 | in, pull-down | 1 = the hardware current protection has tripped |
| PC9 | out | a pulse of 1 clears the trip signal on PC8 |
| PB8 | out | a level (on the DPS-150 this pin carries a PWM signal): 1 while the output terminals carry 0.2 V or more |
| PA15, PF7 | out | CH224A CFG2 and CFG3 (table below) |

The ADC scans seven channels (PA0, PA2, PA3, PA4, PB1, PC4, PC5) 8 000 times per second. Every 5 ms the firmware
averages 40 scans and checks the protections.

## Current ranges

<img src="../../images/150p-current-ranges.svg" width="760" alt="Drawing: 100 ohm, 1 ohm and the R008 shunt in series in the negative lead; switch PC7 bypasses 100 ohm, switch PC6 bypasses 1 ohm; a table of the switch states for the µA, mA and A range">

*Drawing: the three sense resistors and the two switches. Schematic, not to scale.*

| Range | PC7 | PC6 | Measured on | Scale, rounded | Full scale of the ADC, rounded |
|---|---|---|---|---|---|
| µA | 0 | 0 | PC4 | 0.2 mA per volt | 650 µA |
| mA | 1 | 0 | PC5 | 20 mA per volt | 65 mA |
| A | 1 | 1 | PA3 | 2 A per volt | 6.5 A |

The exact scale of each range is part of the factory calibration of your device. The manufacturer's manual gives the
ranges as up to 500 µA, 500 µA to 50 mA, and 50 mA to 5 A.

**If both switches are open, the whole load current flows through the 100 Ω resistor.** At 5 V that is 0.25 W in the
resistor, at 30 V it is 9 W. So this firmware keeps both switches closed (range A) whenever the output is off, and
turns the output on in range A (`off_locked`, `hw_output_on` in `app/hw/power.c`).

How this firmware changes the range (`range_step` in `app/hw/power.c`, `range_next` in `app/core/range.c`):

| Direction | Condition |
|---|---|
| A to mA | below 40 mA for 10 measurements of 5 ms in a row, and not within 0.5 s after the output turns on |
| mA to µA | below 0.4 mA, the same way |
| µA to mA | rising edge on PC1 (comparator) |
| mA or µA to A | rising edge on PC0 (comparator); or 0.6 mA measured in the µA range; or 60 mA in the mA range; or more than 0.1 A on PA3 in any range |

After every change the firmware discards the current readings of the next two 5 ms periods. In range A the two
comparator interrupts are switched off. When the firmware narrows the range and a comparator input is already high,
it goes straight back to A. The thresholds of the two comparators are fixed on the board; no pin of the
microcontroller sets them.

For the user's view of the ranges see [../use/current-ranges.md](../use/current-ranges.md).

## Hardware current protection

The firmware handles PF4, PC8 and PC9 as a comparator with a latch: PF4 gives the reference, PC8 reports a trip and
stays 1 until a pulse on PC9.

- Reference: duty of PF4 = (OCP limit + 0.5 A) x 0.0054545 x 18 000 steps, that is 18 mV per ampere after the filter.
  The formula holds below 5.1 A. At 5.1 A the firmware sets 100 % instead: there is no hardware threshold then (`ocp_ref_steps` in
  `app/core/range.c`).
- This firmware writes the reference together with the limits, so a new OCP limit moves the hardware threshold at once
  (`hw_power_set` in `app/hw/power.c`).
- Trip: PC8 = 1. The firmware reads PC8 every millisecond and also has an interrupt on its falling edge for pulses
  shorter than that. It turns the output off, shows `Fast current protection tripped` and gives a 2 ms pulse on PC9.
- The output does not turn on while PC8 is still 1; the firmware pulses PC9 again instead.

The software protections work in addition to this one: [../use/protections.md](../use/protections.md).

## How the output is turned on and off

The order is that of the DPS-150 ([dps150.md](dps150.md#how-the-output-is-turned-on-and-off)) with these differences:

- PB8 is set to 1 at turn-on and then follows the measured output voltage every 5 ms: 1 from 0.2 V, otherwise 0.
- At turn-off ISET gets the fixed value 600 steps, PB8 goes to 0 and the range goes to A.
- 3 s after turn-off PB8 follows the voltage at the terminals again. With a battery on the terminals it is 1.

## USB-PD request (CH224A)

The same two pins as on the DPS-150 mean other voltages here:

| PA15 (CFG2) | PF7 (CFG3) | CH224A (DPS-150P) | CH224K (DPS-150) |
|---|---|---|---|
| 0 | 0 | 9 V | 9 V |
| 0 | 1 | 12 V | 12 V |
| 1 | 1 | 20 V | 15 V |
| 1 | 0 | 28 V | 20 V |

15 V cannot be requested with these two pins on the DPS-150P. A source that cannot give the requested voltage gives a
lower one.

The 220 µF capacitors of the board are rated 35 V: with a 28 V input the margin is 7 V.

## Flash

The drawing of both flash maps is in [dps150.md](dps150.md#flash).

| Addresses | Content |
|---|---|
| `0x08000000`-`0x080077FF` | factory bootloader |
| `0x08007800`-`0x0803E7FF` | application; the image file is written from `0x08007800` |
| `0x0803E800`-`0x0803EFFF` | settings of this firmware, the only sector it writes (`SECTOR_ADDR`) |
| `0x0803F000`-`0x0803F7FF` | **factory calibration** |
| `0x0803F800`-`0x0803FFFF` | factory settings |

**`DPS-150.bin` is only for the DPS-150 and `DPS-150P.bin` only for the DPS-150P.** If the DPS-150 image runs on a
DPS-150P, it writes its settings into the flash sector `0x0803F000` that holds the 150P's factory calibration. It
also sets the USB-PD pins to the code that
means 28 V on the DPS-150P, and it does not drive the range switches. How to keep your own copy of the calibration
sector: [../recovery.md](../recovery.md).

The flash has read protection: a debug probe cannot read the factory firmware. **Do not remove the read protection.**
Removing it erases the whole flash, the factory calibration included, and there is no way back: no factory image of
the DPS-150P is published.

## Bootloader

Hold **M** while you apply power: the device appears as a USB disk with the label `DPS-150P` on the micro-USB port.
It is another bootloader build than on the DPS-150.
This firmware therefore does not enter the bootloader on a command on the DPS-150P: `SYSTem:BOOTloader` answers with
error -200, and the **M** key is the way in.

**Do not give a firmware file a name that starts with `A` followed by six hexadecimal digits.** The DPS-150P
bootloader reads such a name as the address to write to. Details: [factory-firmware.md](factory-firmware.md),
[../install.md](../install.md).

## Debugging

The pads P2 (SWD) and P3 (UART) are in the same row as on the DPS-150, see the
[drawing](dps150.md#debug-pads). With read protection on, a probe can still read the peripheral registers and the
RAM.

**With the factory firmware V1.6, do not use SWD and the micro-USB port at the same time.** Measured on the test
unit: with both connected the factory firmware stops (HardFault); with only one of them it runs. The factory firmware
has no watchdog, so a stopped firmware does not turn the output off. This firmware turns the power stage off in its
fault handler (`Fault_Handler` in `app/hw/startup.c`).

## Reported by others

- Ripple: the manufacturer states 10 mV or less. The [article on mysku](https://mysku.club/blog/aliexpress/109287.html)
  shows spikes of about 50 mV, the
  [article on iXBT](https://www.ixbt.com/live/power/kompaktnyy-dc-preobrazovatel-obzor-fnirsi-dps-150p.html) 45 to
  70 mV. This is a property of the board; the firmware does not change it.
- The iXBT article reports that the author did not get more than 100 W out of the device from USB-C, also with a 28 V
  / 140 W source.
- A battery on the output needs a series diode, as the manufacturer's manual says. More: [../safety.md](../safety.md).

Next: [factory-firmware.md](factory-firmware.md), [factory-firmware-issues.md](factory-firmware-issues.md).
