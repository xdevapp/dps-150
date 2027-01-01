# How do I charge a battery?

For anyone who uses a DPS-150 or DPS-150P with this firmware. The device charges one Li-ion or LiFePO4 cell, 1 to 12 NiMH
cells in series, or a 6 V or 12 V lead battery.

> **Tried on one nearly full Li-ion cell only.** LiFePO4, NiMH and lead-acid have not been tried on a real battery. Stay near the battery for the whole charge. The device cannot measure the
> temperature of the battery and has no protection against reversed polarity in this mode.

<table>
<tr>
<td><img src="../../images/150-charge-setup.png" width="320" alt="Charge a battery: type, capacity, speed, cells, current, time limit"></td>
<td><img src="../../images/150-charge-cc.png" width="320" alt="Blue field: CHARGE, CC, 3.98 V, 0.500 A"></td>
<td><img src="../../images/150-charge-done.png" width="320" alt="Orange field: DONE, charge delivered, Disconnect the battery"></td>
</tr>
</table>

1. Turn the output off. Connect the battery: plus to plus.
2. On the main screen press **>** (**Charge**).
3. Choose a row with the knob and change it with **<** and **>**. **Speed** is the current as a share of the capacity: 0.5C is
   500 mA for 1000 mAh. `Current` and `Time limit` follow from it.
4. Hold **⇆** (**Start**).
5. At the end the field turns orange and a melody plays, also if the screen was asleep. Disconnect the battery, then press **⇆** (**OK**).

**RUN** stops the charge at once. While the result is shown, **RUN** only closes it. After a charge the low voltage of the
battery stays set; set your own voltage after you disconnect the battery. Your OVP and OCP are the same as before.

| Text | Meaning |
|---|---|
| `DONE` | The current fell below **Stop at** for 10 s. NiMH: the charge in **Stop at** was delivered. |
| `Output was turned off` | By **RUN**, by a PC or by a protection. |
| `Voltage above the target` | The battery voltage rose 0.15 V above the target. |
| `Time limit reached` | The battery did not fill in the time expected for its capacity. Check the capacity you chose. |
| `No battery, or it is full` | No current flowed from the start. |
| `Input voltage is too low` | The input must be at least 0.3 V above the target. |
