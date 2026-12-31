# Which commands does the device understand over USB?

This page is for someone who writes a program for the DPS-150 or DPS-150P with this firmware 0.5.0, in any
language. It lists every command, its parameters and units, its reply, the errors it can give, and where the two
models differ. How to connect and find the port: [README.md](README.md). A ready Python library:
[python.md](python.md).

The replies in the examples come from the simulated device ([python.md](python.md#try-it-without-a-device)) with a
100 Ω load. `->` is a line sent to the device, `<-` is a line it answers.

> **A PC on the micro-USB port can let load current flow past the shunt.** If the minus of your load is connected to
> the ground of the PC, the current limit and the displayed current are too low. Use a USB isolator.
> See [../safety.md](../safety.md#a-pc-on-the-micro-usb-port-can-let-current-flow-past-the-shunt).

## How a conversation goes

- You send a line of text that ends with LF (`\n`) or CR. The device answers with a line that ends with LF.
- Several commands go in one line, separated by `;`. Their replies come back in one line, joined with `;`, in the
  same order.
- A command that asks nothing has no reply. If no command of a line has a reply, the device sends nothing at all,
  not even an empty line.
- A command that fails has no reply either. The failure is remembered: ask for it with `SYST:ERR?`.
- A line may be up to 320 characters long; a longer line is dropped whole.
- A reply holds up to 254 characters and the LF. A longer reply is cut to 255 characters and has no LF: the next
  reply continues the same line. Keep the replies of one line short.
- The device does not echo what you send.

```text
-> *IDN?
<- dps150c,DPS-150,513000000000000000000001,0.5.0
-> VOLT 5; VOLT?; CURR 0.5; CURR?
<- 5.000;0.500
-> VOLT 31
-> SYST:ERR?
<- -222,"Data out of range"
-> SYST:ERR?
<- 0,"No error"
```

### Command names

- Capital and small letters are the same: `volt?` is `VOLT?`.
- Each word has a short and a long form. In the tables below the capital letters are the short form: `VOLTage` means
  that `VOLT` and `VOLTAGE` work and `VOLTA` does not.
- A word in square brackets may be left out: `[SOURce]:VOLTage[:LEVel]` is `VOLT`, `SOUR:VOLT` or `SOUR:VOLT:LEV`.
- A `:` before the first word is allowed.
- A name that ends with `?` is a query. A parameter is separated from the name by a space.

```text
-> volt 3;VOLTAGE?;:SOUR:VOLT:LEV?;SOURce:VOLTage?;VOLTA?
<- 3.000;3.000;3.000
-> SYST:ERR?
<- -113,"Undefined header"
```

### Parameters

| Kind | What you can write |
|---|---|
| number | decimal, with an optional sign, fraction and exponent: `5`, `+7.5`, `1e1`. A unit may follow: `V`, `A`, `mV`, `mA` (written exactly so). `m` divides by 1000. The unit is not compared with the command: `VOLT 5A` sets 5 V |
| on/off | `ON`, `OFF`, `1`, `0` |
| list | values separated by `,` |

`nan`, `inf`, a unit in other letters (`5v`) and any other text in place of a number give error -104.

```text
-> VOLT 3300mV;CURR 250mA;VOLT?;CURR?
<- 3.300;0.250
```

### Numbers in replies

Numbers have a fixed count of digits after the point, given in the tables as "3 digits". A value the device does not
have is `NaN`: for example the temperature when the sensor gives no valid reading, or the statistics before the
output was on.

## Errors

The device keeps the code of the last failed command. `SYSTem:ERRor[:NEXT]?` returns it as `<code>,"<text>"` and
clears it. If several commands failed since the last query, only the last one is kept.

| Code | Text | When |
|---|---|---|
| 0 | `No error` | nothing failed since the last query |
| -104 | `Data type error` | a parameter is not a number, not `ON`/`OFF`, not a valid melody, not `AUTO`/`A` |
| -108 | `Parameter not allowed` | a parameter after a command that takes none, or too many values in a list |
| -109 | `Missing parameter` | a parameter or a list value is missing |
| -113 | `Undefined header` | the device has no such command, or no such form of it (`SYST:SCR` without `?`, `MEAS:VOLT 1`) |
| -114 | `Header suffix out of range` | memory cell number outside 1–6: `PRES7?` |
| -200 | `Execution error` | the device could not do it: see the command |
| -203 | `Command protected` | the **System** menu does not let the PC turn the output on or off |
| -221 | `Settings conflict` | not possible in the present state, mostly because the output is on: see the command |
| -222 | `Data out of range` | a number outside the range of the command |

```text
-> VOLT 5;NOPE;CURR 9;VOLT?
<- 5.000
-> SYST:ERR?
<- -222,"Data out of range"
```

In this line `VOLT 5` and `VOLT?` are done. `NOPE` fails with -113 and `CURR 9` with -222; the later error is the one
kept.

## Commands

"Both" in the column **Model** means DPS-150 and DPS-150P.

### Identity and reset

| Command | Reply | Model | Notes |
|---|---|---|---|
| `*IDN?` | `dps150c,<model>,<serial>,<version>` | both | model is `DPS-150` or `DPS-150P`; serial is 24 hex digits; version is `0.5.0` |
| `*RST` | none | both | turns the output off and changes nothing else. -203 if **PC may turn output off** is off |

Other `*` commands give -113.

### Setpoints

| Command | Parameter | Reply | Model | Notes |
|---|---|---|---|---|
| `[SOURce]:VOLTage[:LEVel] <V>` | 0 to 30 V | none | both | rounded to 1 mV. -222 outside the range |
| `[SOURce]:VOLTage[:LEVel]?` | | volts, 3 digits | both | the setpoint, not the measured value |
| `[SOURce]:CURRent[:LEVel] <A>` | 0 to 5.1 A | none | both | current limit, rounded to 1 mA. -222 outside the range |
| `[SOURce]:CURRent[:LEVel]?` | | amps, 3 digits | both | |

A new setpoint acts at once, also while the output is on. The device stores the setpoints in its flash by itself,
2 s after the last change, so they are there after the next power-on.

### Output

| Command | Parameter | Reply | Model | Notes |
|---|---|---|---|---|
| `OUTPut[:STATe] <on/off>` | `ON`, `OFF`, `1`, `0` | none | both | see below |
| `OUTPut[:STATe]?` | | `1` or `0` | both | |
| `OUTPut:MODE?` | | `OFF`, `CV` or `CC` | both | `CV`: the voltage is held; `CC`: the current limit acts |
| `OUTPut:REASon?` | | one word | both | `ON`, or why the output is off: [table below](#why-the-output-is-off) |

`OUTP ON` can fail with:

- -203: **PC may turn output on** is off in the **System** menu.
- -200: the device did not turn the output on. On the DPS-150P this happens while the hardware overcurrent
  protection is still latched after a trip; send the command once more.

`OUTP OFF` fails with -203 if **PC may turn output off** is off in the **System** menu.

`OUTP ON` after a protection trip turns the output on again and clears the trip. Read `OUTP:REAS?` first if you want
to know why it was off.

A program that sends `OUTP ON` and then stops leaves the output on. Use the [link watchdog](#link-watchdog) or a
time limit ([auto off](#auto-off)).

```text
-> VOLT 5;CURR 0.1;OUTP:WATC 10;OUTP ON
-> OUTP?;OUTP:MODE?;MEAS:ALL?
<- 1;CV;5.000,0.0500,20.00,25.0
-> OUTP OFF;OUTP:WATC 0;OUTP:REAS?
<- PC
```

### Why the output is off

`OUTPut:REASon?` returns one of these words.

| Word | Meaning | Model |
|---|---|---|
| `ON` | the output is on | both |
| `NONE` | the output has not been on since the device was powered | both |
| `KEY` | turned off with a key on the device | both |
| `PC` | turned off by `OUTP OFF` or `*RST` | both |
| `TIME` | auto off: the time limit passed | both |
| `CHARGE` | auto off: the charge limit was reached | both |
| `CURRENT` | auto off: the current stayed below the limit | both |
| `LINK` | the link watchdog: the PC went silent | both |
| `FUSE` | the fuse: the load stayed at the current limit, see [auto-off.md](../use/auto-off.md#the-fuse) | both |
| `PROGRAM` | the program has finished, or it is in a pause, see [program.md](../use/program.md) | both |
| `FAIL` | the output did not start in the middle of a program | both |
| `CAL` | the calibration on the screen ended or was stopped | both |
| `OVP` | output voltage above the OVP limit | both |
| `OCP` | output current above the OCP limit | both |
| `OPP` | output power above the OPP limit | both |
| `OTP` | temperature above the OTP limit, or the temperature sensor gives no reading | both |
| `LVP` | input voltage below the LVP limit | both |
| `HANG` | the measurements or the main loop of the firmware stopped | both |
| `FAST` | the hardware overcurrent protection tripped | DPS-150P |
| `CC` | the current was above the setpoint while the current limit acted | DPS-150P |

The protections and their screens: [../use/protections.md](../use/protections.md).

### Link watchdog

The watchdog turns the output off when the PC stops talking. Use it in every program that turns the output on.

| Command | Parameter | Reply | Model | Notes |
|---|---|---|---|---|
| `OUTPut:WATChdog <s>` | whole seconds, 0 to 3600; 0 = off | none | both | -222 for a fraction or a number outside the range |
| `OUTPut:WATChdog?` | | seconds, `0` when off | both | |

How it works:

1. `OUTP:WATC 10` starts it. From now on every command you send restarts the count, whatever the command is, even
   one that fails. Empty lines do not count.
2. If no command arrives for 10 s, the watchdog fires. It turns the output off, `OUTP:REAS?` gives `LINK`, and the
   screen shows `PC link lost: output off` until a key is pressed.
3. The watchdog fires once and is then off (`OUTP:WATC?` gives `0`). Set it again before the next `OUTP ON`.
4. If it fires while the output is off, nothing happens, but it is off afterwards all the same. So set it in the
   same line as `OUTP ON`, or just before.
5. It is not stored: after power-on it is off. `OUTP:WATC 0` turns it off.

The watchdog does not look at the USB cable. Pulling the cable, a crashed program and a frozen PC all look the same
to it: no commands. It does not turn off an output that is kept on with a query once in a while, for example
`OUTP?` every second.

```text
-> OUTP:WATC 2;OUTP ON;OUTP:WATC?
<- 2
-> OUTP?
<- 1
```

Then nothing is sent for 2.5 s:

```text
-> OUTP?;OUTP:REAS?;OUTP:WATC?
<- 0;LINK;0
```

<img src="../../images/150-link-lost.png" width="320" alt="Main screen with the output off and the note PC link lost: output off in the bottom line">

*After the watchdog has fired. Screens are drawn by the firmware's own code on a PC.*

### Auto off

The same limits as the three **Output off …** rows of the **System** menu, set from the PC. The first limit that is
reached turns the output off. How they work on the device: [../use/auto-off.md](../use/auto-off.md).

| Command | Parameter | Reply | Model | Notes |
|---|---|---|---|---|
| `OUTPut:AUTO:TIME <s>` | 0 to 604800 s (7 days); 0 = none | none | both | off after this time with the output on |
| `OUTPut:AUTO:TIME?` | | seconds, 1 digit | both | |
| `OUTPut:AUTO:CHARge <mAh>` | 0 to 1000000 mAh; 0 = none | none | both | off when this charge has flowed |
| `OUTPut:AUTO:CHARge?` | | mAh, 3 digits | both | |
| `OUTPut:AUTO:CURRent <A>` | 0 to 5.1 A; 0 = none | none | both | off when the current has been at or above this value for 1 s and then stays below it for 10 s |
| `OUTPut:AUTO:CURRent?` | | amps, 6 digits | both | |

- The count starts when the output turns on. Setting any of the three limits starts the count again.
- The values are not stored in flash. They hold until the device is powered off, or until someone chooses a value
  in one of the three menu rows: then all three limits are taken from the menu again.
- After the limit has turned the output off, the limit stays set: the next `OUTP ON` runs under it again.
- The suffix `m` works here too: `OUTP:AUTO:CURR 20mA`.

> **A battery on the output can feed current back into the device and the source.** Put a diode in series, as the
> vendor's manual says, before you charge a battery with these limits.
> See [../safety.md](../safety.md#a-battery-on-the-output-can-feed-current-back).

```text
-> OUTP:AUTO:TIME 2.5;OUTP:AUTO:TIME?;OUTP:AUTO:CHAR 1500;OUTP:AUTO:CHAR?;OUTP:AUTO:CURR 0.02;OUTP:AUTO:CURR?
<- 2.5;1500.000;0.020000
-> OUTP:AUTO:CHAR 0;OUTP:AUTO:CURR 0;OUTP ON
```

3 s later:

```text
-> OUTP?;OUTP:REAS?;OUTP:AUTO:TIME?
<- 0;TIME;2.5
```

### Who may switch the output

These are the same three switches as in the **System** menu.

| Command | Menu row | Reply to the query | Model |
|---|---|---|---|
| `OUTPut:PERMission:KEY <on/off>`, `OUTPut:PERMission:KEY?` | **RUN key turns output on** | `1` or `0` | both |
| `OUTPut:PERMission:USB:ON <on/off>`, `OUTPut:PERMission:USB:ON?` | **PC may turn output on** | `1` or `0` | both |
| `OUTPut:PERMission:USB:OFF <on/off>`, `OUTPut:PERMission:USB:OFF?` | **PC may turn output off** | `1` or `0` | both |

The PC can change its own permission: these commands are not a lock against a program. A change acts at once; when it
is stored: [What is kept after power-off](#what-is-kept-after-power-off).

```text
-> OUTP:PERM:USB:ON OFF;OUTP ON
-> SYST:ERR?
<- -203,"Command protected"
```

### Protection limits

| Command | Parameter | Reply to the query | Model | Notes |
|---|---|---|---|---|
| `PROTection:OVP <V>`, `PROTection:OVP?` | 0 to 30 V | volts, 3 digits | both | output overvoltage |
| `PROTection:OCP <A>`, `PROTection:OCP?` | 0 to 5.1 A | amps, 3 digits | both | output overcurrent |
| `PROTection:OPP <W>`, `PROTection:OPP?` | 0 to 150 W | watts, 3 digits | both | output overpower |
| `PROTection:OTP <°C>`, `PROTection:OTP?` | 0 to 99 °C | degrees, 3 digits | both | overtemperature |
| `PROTection:LVP <V>`, `PROTection:LVP?` | 0 to 30 V | volts, 3 digits | both | input undervoltage |

A number outside the range gives -222. A new limit acts at once; when it is stored:
[What is kept after power-off](#what-is-kept-after-power-off).
What each protection does: [../use/protections.md](../use/protections.md).

```text
-> PROT:OVP?;PROT:OCP?;PROT:OPP?;PROT:OTP?;PROT:LVP?
<- 30.000;5.100;150.000;80.000;5.000
-> PROT:OVP 12.5;PROT:OVP?
<- 12.500
```

### Measurements

The device measures 10 times a second. Every query returns the latest measurement.

| Command | Reply | DPS-150 | DPS-150P |
|---|---|---|---|
| `MEASure[:SCALar]:VOLTage[:DC]?` | output volts | 3 digits | 3 digits |
| `MEASure[:SCALar]:CURRent[:DC]?` | output amps | 4 digits | 7 digits |
| `MEASure[:SCALar]:POWer[:DC]?` | output watts (volts × amps) | 3 digits | 6 digits |
| `MEASure:VOLTage:INPut?` | input volts | 2 digits | 2 digits |
| `MEASure:TEMPerature?` | degrees Celsius, or `NaN` | 1 digit | 1 digit |
| `MEASure:ALL?` | `<output V>,<output A>,<input V>,<°C>` | as above | as above |
| `MEASure[:SCALar]:CURRent:RANGe?` | `UA`, `MA` or `A`: the current range of the latest measurement | -113 | yes |

The current is always in amps, also on the DPS-150P in the µA and mA ranges: `0.0000500` is 50 µA.

DPS-150:

```text
-> MEAS:VOLT?;MEAS:CURR?;MEAS:POW?;MEAS:VOLT:INP?;MEAS:TEMP?
<- 5.000;0.0500;0.250;20.00;25.0
```

DPS-150P, 5 V on a 100 kΩ load:

```text
-> MEAS:CURR?;MEAS:POW?;MEAS:CURR:RANG?;MEAS:ALL?
<- 0.0000500;0.000250;UA;5.000,0.0000500,20.00,25.0
```

### Stream of measurements

| Command | Parameter | Reply | Model |
|---|---|---|---|
| `MEASure:STREam <on/off>` | `ON`, `OFF`, `1`, `0` | none | both |
| `MEASure:STREam?` | | `1` or `0` | both |

With the stream on the device sends one line after every measurement, 10 lines a second, without being asked:

```text
DATA,<ms>,<V>,<A>,<range>,<mode>
```

| Field | Meaning |
|---|---|
| `<ms>` | the clock of the device in milliseconds since power-on; it wraps around after 2^32 ms |
| `<V>` | output volts, 3 digits |
| `<A>` | output amps, 4 digits on the DPS-150, 7 on the DPS-150P |
| `<range>` | `UA`, `MA` or `A`; always `A` on the DPS-150 |
| `<mode>` | `OFF`, `CV` or `CC` |

```text
-> MEAS:STRE ON
<- DATA,143824934,5.000,0.0500,A,CV
<- DATA,143825036,5.000,0.0500,A,CV
<- DATA,143825137,5.000,0.0500,A,CV
-> MEAS:STRE OFF;MEAS:STRE?
<- 0
```

- `DATA` lines come between the replies to your commands. Tell them apart by the first word.
- The device never waits for the PC. If the PC does not read fast enough, a line that does not fit into the USB
  buffer is dropped whole. Use `<ms>` to see a gap.
- The stream turns off when the program closes the port. It is not stored: after power-on it is off.
- The stream does not feed the link watchdog. Only commands from the PC do.

### Statistics

| Command | Reply | Model | Notes |
|---|---|---|---|
| `MEASure:STATistics?` | `<min A>,<mean A>,<max A>,<mAh>,<mWh>,<s>` | both | see below |
| `MEASure:STATistics:RESet` | none | both | sets the counters to zero and forgets minimum and maximum |

| Field | Meaning | Digits |
|---|---|---|
| `<min A>`, `<max A>` | lowest and highest current, each a mean over 0.1 s; the first 0.5 s after turn-on are left out | 6 on the DPS-150, 7 on the DPS-150P |
| `<mean A>` | charge divided by the time the output was on | 6 on the DPS-150, 7 on the DPS-150P |
| `<mAh>`, `<mWh>` | charge and energy delivered | 5 |
| `<s>` | time the output was on | 1 |

These are the numbers of the statistics screen: [../use/graph-and-statistics.md](../use/graph-and-statistics.md).
They count while the output is on and are kept when it turns off, until the reset or the power-off.

```text
-> MEAS:STAT?
<- 0.050000,0.050000,0.050000,0.04032,0.20160,2.9
-> MEAS:STAT:RES;MEAS:STAT?
<- NaN,NaN,NaN,0.00000,0.00000,0.0
```

### Memory cells

The six cells **M1**–**M6** of the device. `<n>` is 1 to 6, written right after the word: `PRES3`, `PRESET3`.

| Command | Parameter | Reply | Model | Notes |
|---|---|---|---|---|
| `PRESet<n> <V>,<A>` | 0 to 30 V, 0 to 5.1 A | none | both | writes both values of the cell |
| `PRESet<n>?` | | `<V>,<A>`, 3 digits each | both | |
| `PRESet<n>:VOLTage <V>`, `PRESet<n>:VOLTage?` | 0 to 30 V | volts, 3 digits | both | the voltage of the cell only |
| `PRESet<n>:CURRent <A>`, `PRESet<n>:CURRent?` | 0 to 5.1 A | amps, 3 digits | both | the current limit of the cell only |
| `PRESet<n>:LOAD` | | none | both | copies the cell into the setpoints; acts at once, also with the output on |

Errors: -114 for a cell number outside 1–6, -222 for a value outside the range, -109 if one of the two values is
missing. When a changed cell is stored: [What is kept after power-off](#what-is-kept-after-power-off).

```text
-> PRES1 3.3,0.5;PRES1?;PRES1:LOAD;VOLT?;CURR?
<- 3.300,0.500;3.300;0.500
```

### Current range (DPS-150P)

On the DPS-150 these commands give -113.

| Command | Parameter | Reply | Notes |
|---|---|---|---|
| `SENSe:CURRent:RANGe <mode>` | `AUTO` or `A` | none | `AUTO`: the device picks µA, mA or A by itself. `A`: it stays in the A range. Other text gives -104 |
| `SENSe:CURRent:RANGe?` | | `AUTO` or `A` | |
| `MEASure[:SCALar]:CURRent:RANGe?` | | `UA`, `MA` or `A` | the range of the latest measurement |

This is the row **Current range** of the **System** menu: [../use/current-ranges.md](../use/current-ranges.md).
The device stores the choice by itself; with the output on it does so when the output turns off.

```text
-> SENS:CURR:RANG?
<- AUTO
```

### Calibration

> **These commands change how the device sets and measures voltage and current.** A wrong line makes the output
> differ from the setpoint and from the display. The way back is `CAL:RES`: it restores the factory calibration,
> which this firmware never overwrites. The guided calibration on the screen is the safer way:
> [../use/calibration.md](../use/calibration.md).

Every calibration line is `y = k × x + d`. Voltage and current each have three lines, `<seg>` 0, 1 and 2, for the
low, middle and high part of the range.

| Command | Parameter | Reply to the query | Model | The line converts |
|---|---|---|---|---|
| `CALibration:VSET <seg>,<k>,<d>`, `CALibration:VSET? <seg>` | seg 0–2 | `<k>,<d>`, 6 digits | both | voltage setpoint in V to the value of the control timer |
| `CALibration:VMEAS <seg>,<k>,<d>`, `CALibration:VMEAS? <seg>` | seg 0–2 | `<k>,<d>`, 6 digits | both | volts at the measuring input of the microcontroller to output volts |
| `CALibration:ISET <seg>,<k>,<d>`, `CALibration:ISET? <seg>` | seg 0–2 | `<k>,<d>`, 6 digits | both | current limit in A to the value of the control timer |
| `CALibration:IMEAS <seg>,<k>,<d>`, `CALibration:IMEAS? <seg>` | seg 0–2 | `<k>,<d>`, 6 digits | both | volts at the measuring input of the microcontroller to output amps; segments 0 and 1 are used |
| `CALibration:IUA <k>,<d>`, `CALibration:IUA?` | k in µA per volt, d in µA | `<k>,<d>`, 6 digits | DPS-150P | the µA range. k from 100 to 400, d from -20 to 20, else -222 |
| `CALibration:IMA <k>,<d>`, `CALibration:IMA?` | k in mA per volt, d in mA | `<k>,<d>`, 6 digits | DPS-150P | the mA range. k from 10 to just below 40 (39.99 is taken, 40 is not, because of rounding), d from -0.5 to 0.5, else -222 |
| `CALibration:SOURce?` | | `STOCK` or `USER` | both | `STOCK`: factory calibration; `USER`: your own calibration is in use |
| `CALibration:VIN?` | | `0`, or the input level in volts | both | the USB-PD level the input is at now, within 1.5 V: `9`, `12`, `15`, `20` on the DPS-150; `9`, `12`, `20`, `28` on the DPS-150P; `0` at any other input voltage |
| `CALibration:VIN:STORed?` | | list of levels, or `NONE` | both | the input levels that have their own voltage calibration, for example `12,20` |
| `CALibration:VIN:CLEar` | | none | both | drops the voltage calibrations of all input levels |
| `CALibration:SAVE` | | none | both | the same as `SYST:SAVE` |
| `CALibration:RESet` | | none | both | back to the factory calibration; your own calibration is deleted and the result is saved |

- The device keeps a separate voltage calibration for each USB-PD input level. `CAL:VSET` and `CAL:VMEAS` write to
  the calibration of the level the input is at now (`CAL:VIN?`); at any other input voltage they write to the
  common one. The queries return the line that is in force now.
- A written line acts at once. The command itself does not store it, but the next full save does: `CAL:SAVE`,
  `SYST:SAVE`, or a save the device does by itself
  ([What is kept after power-off](#what-is-kept-after-power-off)). So a power-off does not always undo a trial
  line. To undo it, write the old values back or send `CAL:RES`.
- `<seg>` outside 0–2 gives -222; a missing value -109; a fourth value -108.
- -221: the calibration on the screen is running (for the writing commands and `CAL:VIN:CLE`); for `CAL:RES` also
  when the output is on.
- DPS-150P: writing `CAL:IUA` or `CAL:IMA` also clears the measured current zero of that range.

On the simulated DPS-150P, whose calibration is made of round numbers:

```text
-> CAL:IUA?;CAL:IMA?;CAL:VMEAS? 0
<- 200.000000,-0.200000;19.600000,0.010000;11.000000,-0.020000
-> CAL:SOUR?;CAL:VIN?;CAL:VIN:STOR?
<- STOCK;20;NONE
```

### Sound

| Command | Parameter | Reply | Model | Notes |
|---|---|---|---|---|
| `SYSTem:BEEPer <Hz>[,<ms>]` | 50 to 20000 Hz, or 0; 1 to 10000 ms, 100 if left out | none | both | one tone. `0` stops the sound that is playing. -222 outside the ranges |
| `SYSTem:BEEPer:VOLume <percent>` | 0 to 100 | none | both | the row **Melody volume** of the **System** menu |
| `SYSTem:BEEPer:VOLume?` | | `0` to `100` | both | |
| `SYSTem:BEEPer:PLAY <melody>` | text in RTTTL form | none | both | see below |

A melody is `[name:][settings:]notes`, for example `d=8,o=5,b=140:c,e,4g.,p,c6,a#4`. Double quotes around it are
allowed.

- Settings, separated by commas: `d` default note length (1, 2, 4, 8, 16 or 32; 4 if left out), `o` default octave
  (3 to 8; 5 if left out), `b` tempo in quarter notes per minute (10 to 900; 120 if left out).
- A note is `[length]letter[#][.][octave]`: letters `a` to `h` (`h` is the same as `b`), `p` is a pause, `#` raises
  by a semitone, `.` makes the note half as long again.
- At most 64 notes: more give -222. Any other mistake gives -104.

```text
-> SYST:BEEP 880,200;SYST:BEEP:PLAY d=8,o=5,b=140:c,e,4g.,p,c6,a#4
-> SYST:ERR?
<- 0,"No error"
```

### System

| Command | Parameter | Reply | Model | Notes |
|---|---|---|---|---|
| `SYSTem:ERRor[:NEXT]?` | | `<code>,"<text>"` | both | the last error; clears it. See [Errors](#errors) |
| `SYSTem:SAVE` | | none | both | writes all settings to flash now. -221 with the output on; -200 if the write fails |
| `SYSTem:PD <V>` | DPS-150: 9, 12, 15, 20. DPS-150P: 9, 12, 20, 28 | none | both | the voltage the device asks from a USB-PD source: the row **USB-PD input**. -222 for another number, -221 with the output on |
| `SYSTem:PD?` | | volts | both | |
| `SYSTem:SCReen?` | | none, then `SCR,…` lines | both | a screenshot: [format below](#screenshot-format) |
| `SYSTem:BOOTloader` | | none | DPS-150 | leaves the firmware and opens the factory bootloader, for an update. -221 with the output on. -200 on the DPS-150P and on a DPS-150 whose bootloader the firmware does not recognise |

`SYST:BOOT` only opens the bootloader. The serial port disappears and the device waits for a firmware file. Read
[../install.md](../install.md#update-from-the-pc-without-the-key) before you send it: that page says which file is
for which model and how to get back.

### What is kept after power-off

| What you change | Kept? |
|---|---|
| setpoints (`VOLT`, `CURR`, `PRESn:LOAD`) | yes, the device stores them by itself 2 s after the last change |
| current range mode (`SENS:CURR:RANG`, DPS-150P) | yes, the device stores it by itself |
| protection limits, memory cells, permissions, melody volume, USB-PD voltage, calibration lines | not by the command itself; with the next full save |
| watchdog, auto-off limits, stream | no |

A full save writes one record with all settings of the device, whoever changed them: calibration, protection
limits, memory cells, permissions, sound, USB-PD voltage, setpoints, and the settings of the menu. These store the
whole record:

| From the PC | On the device |
|---|---|
| `SYST:SAVE`, `CAL:SAVE` | a switch row of the **System** menu is toggled |
| `CAL:RES` | a choice in a row of the **System** menu is confirmed with **⇆** |
| `SENS:CURR:RANG` (DPS-150P) | a protection limit is changed on the **Power** page and confirmed |
| | a memory cell is edited and confirmed, or the setpoints are stored into a cell with **M** |
| | the battery capacity for the forecast is changed |
| | a calibration is saved on the screen, or **Restore factory** is done |
| | DPS-150P: the current zero is measured or cleared |
| | the store of the setpoints is full |

`SYST:SAVE` and `CAL:SAVE` answer -221 while the output is on. The other saves wait until the output is off.

So a value changed from the PC and not saved is gone after power-off only if none of these happened in between.
Do not count on the power-off to undo a change: write the old value back.

### Debug

| Command | Parameter | Reply | Model | Notes |
|---|---|---|---|---|
| `SYSTem:DEBug:READ? <address>` | 0x08000000 to 0x0803FFC0, decimal or hex with `0x` | 128 hex digits | both | 64 bytes of the flash of the microcontroller, read only. -222 outside the range |
| `SYSTem:DEBug:DITHer <on/off>` | | none | both | always -200 |
| `SYSTem:DEBug:RAMP <number>` | | none | both | always -200 |
| `SYSTem:DEBug:SEQuence <number>` | | none | both | always -200 |

`SYST:DEB:READ?` is how you copy the factory calibration to a file:
[../recovery.md](../recovery.md#keep-a-copy-of-the-factory-calibration). Ask for one address per line: two replies
do not fit into one reply. The three commands that always fail exist under these names in opendps150; this
firmware knows the names and does nothing.

## Screenshot format

`SYST:SCR?` sends the picture that is on the display, 320 × 240 pixels, as lines of text. The command itself has no
reply; the lines follow the reply line of the commands sent with it.

```text
-> SYST:SCR?
<- SCR,BEGIN,320,240,ON
<- SCR,R,/wAAPwAA
<- SCR,=
<- SCR,=
<- SCR,=
<- SCR,R,AwAAqylFAwAAPyOHAwAAQylFAwAA…
   …
<- SCR,R,/wAAPwAA
<- SCR,=
<- SCR,END
```

| Line | Meaning |
|---|---|
| `SCR,BEGIN,<width>,<height>,<state>` | start. Width 320, height 240. State `ON`, or `SLEEP` when the display is off: the picture is then what the display shows when it wakes |
| `SCR,R,<data>` | the next row of pixels, from the top |
| `SCR,=` | the next row is the same as the row before |
| `SCR,END` | the picture is complete: 240 rows have been sent |
| `SCR,ABORT` | the picture is not complete: throw it away and ask again |

`<data>` is base64 text (alphabet `A`–`Z`, `a`–`z`, `0`–`9`, `+`, `/`, no padding). Every 4 characters are 3 bytes
and describe one run of equal pixels, from left to right:

| Byte | Meaning |
|---|---|
| 1 | run length minus 1: 0 to 255 for 1 to 256 pixels |
| 2, 3 | the colour, RGB565, high byte first: 5 bits red, 6 bits green, 5 bits blue |

The runs of a row add up to 320 pixels. In the example `/wAA` is bytes `FF 00 00`, 256 black pixels, and `PwAA` is
`3F 00 00`, 64 more. A row line is at most 1286 characters long.

What to expect:

- A screenshot takes a fraction of a second. For that time the screen and the keys stand still and no `DATA` lines
  are sent. The protections keep working.
- The device stops the screenshot with `SCR,ABORT` if a key is pressed, if the PC does not read the data, or after
  1 s. The key press is not lost. A row that was cut is ended first, so `SCR,ABORT` is always on a line of its own;
  an empty line can come before it.
- The screenshot changes nothing on the display, and does not wake it.

A decoder in 15 lines of Python is the function `png()` in `pc/dps.py`.

<img src="../../images/150-pc-screenshot.png" width="320" alt="Main screen of the DPS-150 with the output on: 5.00 V, 0.050 A, 0.25 W, mode CV, and the note Off: 50 s">

*A screenshot received from the simulated DPS-150 with `SYST:SCR?`. Screens are drawn by the firmware's own code on
a PC.*

## Model differences

| | DPS-150 | DPS-150P |
|---|---|---|
| model in `*IDN?` | `DPS-150` | `DPS-150P` |
| current in `MEAS:CURR?`, `MEAS:ALL?`, `DATA` | 4 digits (0.1 mA) | 7 digits (0.1 µA) |
| `MEAS:POW?` | 3 digits | 6 digits |
| currents in `MEAS:STAT?` | 6 digits | 7 digits |
| `<range>` in `DATA` | always `A` | `UA`, `MA`, `A` |
| `SENS:CURR:RANG`, `MEAS:CURR:RANG?`, `CAL:IUA`, `CAL:IMA` | -113 | yes |
| `SYST:PD` values | 9, 12, 15, 20 | 9, 12, 20, 28 |
| `SYST:BOOT` | yes | -200 |
| `OUTP:REAS?` | no `FAST`, no `CC` | all words |

## Known limits

- The factory binary protocol is not there: programs made for the factory firmware do not work.
- Only the last error is kept, not a queue of errors.
- `*RST` turns the output off and resets nothing else. `*CLS`, `*OPC?` and the other `*` commands are not there.
- The stream is text, 10 lines a second. A faster or a binary stream is not there.
- The keys of the device cannot be pressed from the PC.

Next: [python.md](python.md) for the Python library, [mcp.md](mcp.md) for an AI assistant.
