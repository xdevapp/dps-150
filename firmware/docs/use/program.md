# How do I make the output follow a program?

For anyone who uses a DPS-150 or DPS-150P with this firmware (0.5.0). The device can go through a list of voltages by
itself, or turn the output on and off many times. No PC is needed.

<img src="../../images/150-program.png" width="320" alt="Program screen: Kind List of steps, Repeat 2, three steps, the second one Output off">
<img src="../../images/150-program-pause.png" width="320" alt="Main screen in a pause of a program: orange, PAUSE, Step 2/3, Run 1/2">

## Set it up

1. On the main screen, with the output off, press **<** (**Prog**).
2. The first row chooses the kind: **⇆** (**Switch**) changes between **List of steps** and **On-off cycles**.
3. Turn the knob to a row and press **⇆** (**Edit**). **<** and **>** choose the digit, the knob changes it, **Home**
   (**Done**) keeps the value, **M** (**Cancel**) drops it. In a step **⇆** (**Next**) changes between voltage and time.
4. Hold **⇆** (**Start**).

| Row | Meaning |
|---|---|
| **Repeat** | how many times to run, up to 9999; `0` is until stopped |
| **1.** to **8.** | a voltage and its time, 0.1 to 6000 s. Time `0`: the step is not used. Voltage `0`: the output is off in this step |
| **On for**, **Off for** | the two times of a cycle |

The current limit is the one of the main screen. Cycles also use its voltage.

## While it runs

- The main screen shows the step, the run and the time left in the step.
- An orange screen with `PAUSE` means that the output is off and **will turn on by itself**.
- **RUN** stops the program at once, in a pause too. So do `OUTP OFF`, the link watchdog, every protection and the fuse.
- The setpoint cannot be changed. The setpoint of the main screen comes back after the program, with the output off.

## Known limits

- A step ends up to about 0.1 s late when the screen is being redrawn. The delays do not add up.
- OVP is raised above the highest voltage of the program if it is lower, as with a voltage set by hand.
- OCP and OPP are silent for 0.8 s after every turn-on, so they do not act in shorter on times. The current limit does.
- Soft start and the auto off conditions do not act in a program.
- Going down, the voltage falls at 50 V/s at most, or more slowly if the load keeps a charge.
