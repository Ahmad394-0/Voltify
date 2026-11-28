# Voltify

Li-ion cell monitor for the COAL semester project. An Arduino Uno measures the cell, 8086-style assembly (MASM) does the processing, and a C++ program joins everything and serves a live dashboard to any device on the network.

```
Cell -> Arduino Uno -> USB serial -> C++ (main.cpp) <-> MASM (voltify.asm)
                                          |
                                          +-> HTTP :8080 -> browser dashboard
```

| Part | File | Role |
|---|---|---|
| Arduino | `arduino/voltify_sensor/voltify_sensor.ino` | Reads cell voltage and current, prints one line every 200 ms |
| C++ | `Voltify/main.cpp` | Reads the COM port, calls the assembly, runs the web server |
| MASM | `Voltify/voltify.asm` | 8-sample filter, charge percentage, state, cutoff flag, time estimate |
| Dashboard | `Voltify/dashboard.h` | HTML page embedded in the program, no extra files to deploy |

## Requirements

- Windows
- Visual Studio 2026 with the **Desktop development with C++** workload (project toolset is `v145`). MASM comes with it.
- Arduino IDE
- Arduino Uno

## Run without hardware (simulation)

1. Open `Voltify.slnx`, select **Debug | x86**.
2. Press `Ctrl+F5`.
3. Press Enter at the port prompt.
4. Open `http://localhost:8080`. A fake cell cycles through no cell, charging, full every 90 seconds.

## Run with the Arduino

1. Wire the Arduino (see below) and upload `voltify_sensor.ino` with the Arduino IDE.
2. Close the Arduino Serial Monitor. Only one program can hold the COM port.
3. Find the port in Device Manager under Ports (COM & LPT).
4. Run `Voltify` from Visual Studio (`Ctrl+F5`) and type the port number, for example `3`.
5. Open `http://localhost:8080`. For a phone or another PC on the same network, use the address printed in the console. Allow the program through the Windows firewall (private network) when asked.

## Wiring

```
Cell +  --- 10k --- A0 --- 10k --- GND      voltage divider
ACS712: VCC to 5V, GND to GND, OUT to A1    current sensor in series with the cell
All grounds common
```

Never connect the cell directly to an Arduino pin. Edit the constants at the top of the sketch if the resistors or the ACS712 version differ. Charging current must read positive. If it reads negative, set `CURRENT_SIGN` to `-1`. The sensor measures its zero level at power-up, so power the Arduino while no current flows.

## Serial format

```
S,<cell_mV>,<pin_mV>,<mA>,<t10>,<present>,<flags>
```

115200 baud, one line per reading. `t10` is `32767` when there is no temperature sensor.

## Processing rules (voltify.asm)

| Result | Rule |
|---|---|
| State | no cell, idle, charging, discharging, full |
| Charging / discharging | filtered current above +50 mA / below -50 mA |
| Full | filtered voltage at least 4150 mV and current under 100 mA |
| Cutoff | 1 below 3000 mV, 2 above 4250 mV |
| Percentage | linear interpolation on an open-circuit voltage table |
| Time estimate | percentage and `CAP_MAH` (2000 mAh), set at the top of the file |

The percentage comes from voltage only, so it reads high while charging and low under load. Treat it as an estimate.

## Build notes

- Debug | x86 only. The assembly is 32-bit.
- `Sample` and `Result` in `main.cpp` are read by byte offset in the assembly. Change one, change the other. A `static_assert` checks the sizes (10 and 9 bytes).
- MASM is case-insensitive: a label and a constant with the same name in different case clash.

## Layout

```
Voltify.slnx
Voltify/          main.cpp, dashboard.h, voltify.asm, project files
arduino/          voltify_sensor/voltify_sensor.ino
docs/             project proposal
```

## Team

Add team member names here.
