# How do I let an AI assistant use the device?

This page is for someone who works with an AI assistant that can use MCP tools, and wants it to set, switch and
measure a DPS-150 or DPS-150P with this firmware. It describes the MCP server `pc/dps_mcp.py`: how to install it,
the limits you give it, every tool, the question it asks you before the output turns on, how the output turns off,
and what the server does not protect from.

**Needs:** this firmware, 0.4.2 or newer, on the device, the device connected and its port usable
([README.md](README.md)), Python 3.11 or newer, an MCP client that can show a question from the server to you (MCP
calls this elicitation). The commands on this page are for Linux.

> **The server guards against mistakes, not against bypass.** Any program that can open the serial port controls the
> device without the server. An assistant that can run commands or write files on your PC can do that too. Read
> [What the server does not protect from](#what-the-server-does-not-protect-from) before you connect a load you
> care about.

## What the server does

- It gives the assistant 9 tools: look at the device, set voltage and current limit, turn the output on and off,
  record measurements, measure a curve, take a screenshot.
- It never goes above the limits you wrote into a file.
- It asks you every time before the output turns on.
- It makes the device turn the output off by itself after the allowed time, and when the server or the PC is gone.
- It has no tools for the protection limits, the calibration, the firmware, the keys of the device, or for sending
  a command of the assistant's own choice.

## Install

1. Install the Python packages. In the root of the repository:

   ```sh
   python3 -m venv .venv
   .venv/bin/pip install -r pc/requirements.txt
   ```

2. Set your limits: [next section](#the-limits-file).

3. Tell your MCP client how to start the server. The server speaks MCP over standard input and output; the client
   starts it as a program. Most clients take a JSON entry of this form. Replace `<repo>` with the full path of the
   repository on your PC:

   ```json
   {
     "mcpServers": {
       "dps": {
         "command": "<repo>/.venv/bin/python",
         "args": ["<repo>/pc/dps_mcp.py"]
       }
     }
   }
   ```

   In Claude Code this is the content of the file `.mcp.json` in the folder of your project. Claude Code asks once
   whether it may use a server from that file, and it shows the questions of the server as a dialog.

4. Restart the client and ask the assistant for the state of the power supply. It calls `supply_status` and tells
   you the model, the setpoints and the measurements.

If the server does not start, run it by hand to see why. With a wrong limits file it prints the reason and ends:

```text
<repo>/pc/dps_mcp.json: max_volts must be above 0 and at most 30
```

With a good one it prints nothing and waits for the client; stop it with Ctrl+C.

### Settings in the environment

All three are optional. Give them in the `env` part of the client entry.

| Variable | Meaning | Without it |
|---|---|---|
| `DPS_MCP_CONFIG` | path of the limits file | `pc/dps_mcp.json` |
| `DPS_RECORDS` | folder for recordings and screenshots | `records/` in the root of the repository |
| `DPS_PORTS` | port names separated by commas; the server uses these ports and does not search USB | the server finds the devices by their USB strings |

`DPS_PORTS` is how you try the server with the simulated device:
[python.md](python.md#try-it-without-a-device).

```json
{
  "mcpServers": {
    "dps": {
      "command": "<repo>/.venv/bin/python",
      "args": ["<repo>/pc/dps_mcp.py"],
      "env": {
        "DPS_MCP_CONFIG": "<folder the assistant cannot write to>/dps_limits.json",
        "DPS_PORTS": "/dev/pts/6"
      }
    }
  }
}
```

## The limits file

The file `pc/dps_mcp.json` holds the highest values the server ever sets. As it comes:

```json
{
  "max_volts": 12,
  "max_amps": 1,
  "max_minutes": 60,
  "supplies": {}
}
```

| Key | Meaning | Allowed values |
|---|---|---|
| `max_volts` | highest voltage setpoint, V | above 0, at most 30 |
| `max_amps` | highest current limit, A | above 0, at most 5.1 |
| `max_minutes` | longest time the output may stay on after one confirmation, minutes | above 0, at most 1440 (24 hours) |
| `supplies` | other limits for single devices, by serial number | any of the three keys |

- The three limits must be there. A missing or wrong value stops the server at start.
- The server reads the file once, when it starts. After you change the file, restart the server (in most clients:
  restart the client).
- Limits for one device replace the common ones for that device. The serial number is the 24 hex digits that
  `supply_status` and `.venv/bin/python pc/dps.py` show:

  ```json
  {
    "max_volts": 12,
    "max_amps": 1,
    "max_minutes": 60,
    "supplies": {
      "513000000000000000000001": {
        "max_volts": 5,
        "max_amps": 0.5
      }
    }
  }
  ```

  With this file the simulated device, which has that serial number, reports in `supply_status`:

  ```text
  {'max_volts': 5.0, 'max_amps': 0.5, 'max_minutes': 60.0}
  ```

- A request above a limit is refused before you are asked anything. The text names the limits file, here
  `limits.json`:

  ```text
  Error executing tool output_on: 6 V is above the allowed 5 V (limits.json)
  ```

The limits of the server are not the protections of the device. OVP, OCP and the others stay as you set them on
the device, and the server cannot change them. Set them for your load on the device itself:
[../use/protections.md](../use/protections.md).

## The question before the output turns on

> **A PC on the micro-USB port can let load current flow past the shunt.** If the minus of your load is connected to
> the ground of the PC, the current limit and the displayed current are too low. Use a USB isolator.
> See [../safety.md](../safety.md#a-pc-on-the-micro-usb-port-can-let-current-flow-past-the-shunt).

> **A battery on the output can feed current back into the device and the source.** Put a diode in series, as the
> vendor's manual says. See [../safety.md](../safety.md#a-battery-on-the-output-can-feed-current-back).

The server asks you, through the client, in these three cases. Each time you see what is about to happen, with the
model and the last 6 digits of the serial number:

| Case | The question |
|---|---|
| `output_on` | `Turn on the output of DPS-150 (000001): 5 V, current limit 0.1 A, for at most 2 min?` |
| `sweep` | `Turn on the output of DPS-150 (000001) and step through 6 points: voltage 1-6 V, current limit 0.05 A, about 4 s?` |
| `set_output` while the output is on, if a new value is above what you confirmed | `The output of DPS-150 (000001) is on. Change it to 8 V, current limit 0.1 A?` |

- The client shows the text with a way to accept and a way to decline. Only accepting lets the tool go on.
- If you decline or close the question, nothing changes on the device, and the assistant gets:

  ```text
  Error executing tool output_on: The human did not approve. Do not try again unless they ask.
  ```

- The question comes every time. A "yes" is not remembered for the next `output_on`.
- The assistant cannot answer for you: the tools have no parameter for the consent.
- `set_output` asks nothing while the output is off, and nothing when it lowers a value or stays at or below what
  you confirmed. If the output was turned on by someone else, for example with the **RUN** key, you confirmed
  nothing, so every change asks.
- A client that cannot show questions cannot turn the output on. The call fails with an error that names the
  missing ability (`Client did not declare the form elicitation capability …`). Reading, recording and
  `set_output` with the output off still work in such a client.

Read the question before you accept. It is the only moment a person looks at the numbers.

## How the output turns off

When the server turns the output on, it also arms two things in the device itself. They work without the server.

| What happens | Who turns the output off | `off_reason` |
|---|---|---|
| the assistant calls `output_off`, or a `sweep` ends | the server | `PC` |
| the minutes you confirmed have passed | the device: its auto-off time limit | `TIME` |
| the client closes the server, or the server gets the signal to end | the server, on its way out | `PC` |
| the server is killed, the PC freezes or the cable is pulled | the device: its link watchdog, after 10 s without a command | `LINK` |
| a protection trips | the device | `OVP`, `OCP`, `OPP`, `OTP`, `LVP`, … |
| you press **RUN** | the device | `KEY` |

Details:

- While the output is on, the server asks the device once a second whether it is still on. That keeps the watchdog
  quiet and the port in use: other programs cannot open the port until the output is off.
- If the device already has a shorter auto-off time (set in its menu), the shorter one stays.
- After the output has turned off, the server puts back the auto-off time the device had before and turns the
  watchdog off. If the server was killed, it cannot: the device keeps the confirmed minutes as its time limit until
  power-off or a choice in the **Output off after** menu row. Measured on the simulated device, 12 s after the
  server was killed with the output on for at most 1 min:

  ```text
  12 s later: False LINK {'seconds': 60.0, 'mah': 0.0, 'amps': 0.0}
  ```

- On its way out the server turns off only an output that it turned on itself. An output you turned on with the
  **RUN** key stays on.
- `output_off` needs no confirmation and works on any output, also one turned on with the key. If the menu row
  **PC may turn output off** is off, the device refuses it.
- The **RUN** key on the device always turns the output off. Keep the device within reach.

## Tools

Every tool but `list_supplies` takes the optional parameter `serial`: the serial number, needed only when several
devices are connected. The three tools marked "reads" are declared read-only to the client.

| Tool | Parameters | Asks you | What it does |
|---|---|---|---|
| `list_supplies` | none | no | reads. Connected devices: port, model, serial number. No port is opened |
| `supply_status` | | no | reads. Setpoints, measurements (V, A, input V, °C), counters, protection limits, why the output is off, allowed limits |
| `screenshot` | `name` (for the file, up to 40 characters; `screen` if left out) | no | reads. The picture on the display, as an image for the assistant and as a PNG file. Does not touch the display or the output |
| `set_output` | `volts`, `amps` (either may be left out) | only with the output on and a value above the confirmed one | changes the setpoints. Does not turn the output on |
| `output_on` | `volts`, `amps`, `minutes` (all three needed) | every time | sets the setpoints and turns the output on; it turns off by itself after `minutes` |
| `output_off` | | no | turns the output off |
| `reset_statistics` | | no | resets the counters (mAh, mWh, time) and the minimum, mean and maximum current |
| `record` | `seconds` (above 0, at most 86400), `name` (`record` if left out) | no | writes voltage and current, 10 times a second, to a CSV file. Does not touch the output; if the output turns off while recording, the recording ends |
| `sweep` | `what` (`voltage` or `current`), `start`, `stop`, `points` (2 to 200), `other_limit`, `settle_s` (0.1 to 60 s; 0.3 if left out), `name` (`sweep` if left out) | every time | measures a curve: turns the output on, steps through the points, averages 3 samples at each, turns the output off and restores the earlier setpoints |

The examples below are real calls on the simulated DPS-150 with a 100 Ω load and the limits file as it comes. Paths
and the date in file names are replaced by `<…>`.

### `list_supplies`

```text
{"port": "/dev/pts/4", "model": null, "serial": null}
```

With real devices `model` and `serial` are filled in from USB. Here the port came from `DPS_PORTS`, so they are
empty.

### `supply_status`

```text
{"model": "DPS-150", "serial": "513000000000000000000001", "firmware": "0.8.0", "output_on": false,
 "off_reason": "NONE", "set_volts": 3.56, "set_amps": 1.0,
 "measured": {"volts": 0.0, "amps": 0.0, "vin": 20.0, "temp": 25.0},
 "statistics": {"min_a": null, "mean_a": null, "max_a": null, "mah": 0.0, "mwh": 0.0, "seconds": 0.0},
 "protections": {"OVP": 30.0, "OCP": 5.1, "OPP": 150.0, "OTP": 80.0, "LVP": 5.0},
 "auto_off": {"seconds": 0.0, "mah": 0.0, "amps": 0.0},
 "turned_on_by_server": false,
 "allowed": {"max_volts": 12.0, "max_amps": 1.0, "max_minutes": 60.0}}
```

| Field | Meaning |
|---|---|
| `output_on`, `off_reason` | whether the output is on; if not, why: the words are in [scpi.md](scpi.md#why-the-output-is-off) |
| `set_volts`, `set_amps` | the setpoints |
| `measured` | output V and A, input V, temperature in °C |
| `statistics` | lowest, mean and highest current in A, charge in mAh, energy in mWh, time with the output on in s; `null` where the device has no value |
| `protections` | the limits set on the device: V, A, W, °C, V |
| `auto_off` | the auto-off limits of the device: s, mAh, A; 0 means none |
| `turned_on_by_server` | `true` if the server turned the output on and is watching it |
| `allowed` | your limits for this device |

`set_output`, `output_on` and `output_off` answer with the same fields.

### `screenshot`

```text
[image image/png, 10448 base64 characters]
<repo>/records/<date>_<time>_before.png
```

The assistant gets the picture and the path of the file. If the display is off, the text says so; the picture is
then what the display shows when it wakes.

### `set_output` and `output_on`

Above a limit, no question:

```text
>>> set_output {"volts": 12.5}
Error executing tool set_output: 12.5 V is above the allowed 12 V (dps_mcp.json)
>>> output_on {"volts": 5, "amps": 1.5, "minutes": 1}
Error executing tool output_on: 1.5 A is above the allowed 1 A (dps_mcp.json)
>>> output_on {"volts": 5, "amps": 0.1, "minutes": 61}
Error executing tool output_on: minutes must be above 0 and at most 60 (dps_mcp.json)
```

Within the limits, after you accept the question. The reply is cut here to the fields that changed:

```text
>>> output_on {"volts": 5, "amps": 0.1, "minutes": 2}
{… "output_on": true, "off_reason": null, "set_volts": 5.0, "set_amps": 0.1,
 "measured": {"volts": 5.0, "amps": 0.05, "vin": 20.0, "temp": 25.0}, …
 "auto_off": {"seconds": 120.0, "mah": 0.0, "amps": 0.0}, "turned_on_by_server": true, …}
```

### `record`

```text
>>> record {"seconds": 2, "name": "led test"}
{"file": "<repo>/records/<date>_<time>_led_test.csv", "samples": 20, "seconds": 1.899, "ended": "done",
 "amps_min": 0.04, "amps_mean": 0.04, "amps_max": 0.04, "volts_mean": 4.0,
 "points_seconds_volts_amps": [[0.0, 4.0, 0.04], [0.099, 4.0, 0.04], [0.202, 4.0, 0.04], …]}
```

The file:

```text
seconds,volts,amps,range,mode
0.000,4.0,0.0400000,A,CV
0.099,4.0,0.0400000,A,CV
0.202,4.0,0.0400000,A,CV
```

- The file holds every sample. The reply holds at most 60 points, each a mean over an equal stretch of the
  recording, so that a long recording does not flood the assistant.
- `ended` is `done`, or `output off: <reason>` if the output was on and turned off during the recording.
- One recording or sweep at a time for each device. A second one gets
  `another recording or sweep is still running`.
- `record` never turns the output on. To record a load, the assistant calls `output_on` first.

### `sweep`

```text
>>> sweep {"what": "voltage", "start": 1, "stop": 6, "points": 6, "other_limit": 0.05}
{"file": "<repo>/records/<date>_<time>_sweep.csv", "ended": "done",
 "points_set_volts_amps_mode": [[1.0, 1.0, 0.01, "CV"], [2.0, 2.0, 0.02, "CV"], [3.0, 3.0, 0.03, "CV"],
 [4.0, 4.0, 0.04, "CV"], [5.0, 5.0, 0.05, "CV"], [6.0, 5.0, 0.05, "CC"]]}
```

The file:

```text
set,volts,amps,mode
1,1.0000,0.0100000,CV
2,2.0000,0.0200000,CV
3,3.0000,0.0300000,CV
4,4.0000,0.0400000,CV
5,5.0000,0.0500000,CV
6,5.0000,0.0500000,CC
```

- `what` chooses the value that is stepped from `start` to `stop` in equal steps. `other_limit` is the fixed value
  of the other one: the current limit in A for a voltage sweep, the voltage in V for a current sweep.
- Both ends and `other_limit` must be within your limits.
- At each point the server sets the value, waits `settle_s` and averages 3 samples.
- The output must be off before the sweep. If it is on, the sweep is refused with `turn the output off first`,
  and you are not asked anything.
- The whole sweep must fit into `max_minutes`. The server counts `points × (settle_s + 2) + 10` seconds for it.
- The sweep ends early, with `ended` set to `output off: <reason>`, if the output turns off on the way.
- At the end, also after an error or a cancelled call, the server turns the output off and puts the earlier
  setpoints back.

### Files

Recordings and screenshots go to the folder `records/` in the root of the repository (or `DPS_RECORDS`). A file is
named `<year><month><day>_<hour><minute><second>_<name>.csv` or `.png`. In `<name>` a run of characters that are not
letters, digits, `_` or `-` becomes one `_`; `_` at the ends is cut off, and an empty name becomes `record`. A second
file within the same second gets `_2` at the end.

## What the server does not protect from

- **Other programs.** Any program that can open the serial port sends any command: it can turn the output on at
  30 V without a question. The server is not a lock on the port.
- **An assistant with a shell or with file access.** If the assistant can run commands on your PC, it can use
  `pc/dps.py` or the port itself. If it can write files, it can change the limits file; the new limits count from
  the next start of the server. Keep the limits file where the assistant cannot write (`DPS_MCP_CONFIG`), and do not
  give the assistant a shell on the PC that the device is connected to if you rely on the limits.
- **A "yes" given without reading.** The server shows the numbers; it cannot know whether they suit your load.
- **A wrong load or wrong wiring.** 12 V and 1 A, the limits as they come, are enough to destroy many parts.
  Lower the limits to what your load stands.
- **What is set on the device.** The server does not touch OVP, OCP, OPP, OTP and LVP. It does not make them
  stricter for you either.
- **The PC ground.** See the warning above: with a common ground the current limit can be too low by the current
  that flows past the shunt.

To be sure that no program can turn the output on, unplug the micro-USB cable. The switch **System → PC may turn
output on** stops a program that only sends `OUTP ON`, but not one that first changes the switch: a program can do that
with `OUTP:PERM:USB:ON 1`.

## Known limits

- The server needs a client that supports elicitation in form mode. In a client without it the output cannot be
  turned on through the server.
- While the server keeps the output on, it holds the port: `.venv/bin/python pc/dps.py` and other programs get
  `cannot open port`. Between calls, with the output off, the port is free.
- No tools for protection limits, memory cells, auto off by charge or current, calibration, sound, firmware update
  or the keys.
- The limits file is read at start only.

Next: [scpi.md](scpi.md) for what the tools send, [python.md](python.md) for the library the server is built on.
