# Voltify

A lithium-ion cell monitor built for the COAL semester project. An Arduino Uno measures the cell, 8086-style assembly (MASM) processes the readings, and a C++ program bridges everything and serves a live dashboard to any device on the local network.

## How it works

```
Cell -> Arduino Uno -> serial -> C++ bridge -> MASM (.asm) -> C++ bridge -> HTTP -> Browser dashboard
```

| Layer | Role |
|---|---|
| Arduino Uno | Reads cell voltage and current, sends them over serial |
| MASM (`voltify.asm`) | Filters readings and computes battery state |
| C++ (`main.cpp`) | Links assembly and hardware, serves the dashboard and data |
| Browser | Displays charging state and battery percentage |

## Status

| Part | State |
|---|---|
| Assembly: 8-sample moving average of voltage and current | Done |
| Assembly: charge percentage, state detection, cutoff | Not started |
| C++ test harness with fake samples | Done |
| Arduino sketch | Not started |
| Serial input in C++ | Not started |
| C++ web server and JSON endpoint | Not started |
| HTML dashboard | Not started |

## Requirements

- Windows
- Visual Studio 2026 with the **Desktop development with C++** workload (project toolset is `v145`)
- MASM, included with the C++ workload
- Arduino IDE
- Arduino Uno

Opening `Voltify.slnx` needs a Visual Studio version that supports the `.slnx` solution format.

## Build and run

1. Clone the repo.
2. Open `Voltify.slnx`.
3. Select **Debug | x86**. The assembly is 32-bit only, so x64 is not supported.
4. Build with `Ctrl+Shift+B`, run with `Ctrl+F5`.

Expected console output from the current test harness:

```
first: 3700
1: 3712
2: 3725
3: 3737
4: 3750
5: 3762
6: 3775
7: 3787
8: 3800
10 9 4
```

The last line prints `sizeof(Sample)`, `sizeof(Result)` and the pointer size. It must be `10 9 4`, otherwise the C++ structs no longer match the offsets used in the assembly.

## Repo layout

```
Voltify.slnx
Voltify/
  main.cpp          C++ bridge
  voltify.asm       MASM processing
  Voltify.vcxproj
docs/
  Voltify_Project_Proposal.pdf
```

## Data structures shared by C++ and assembly

`Sample` (input) and `Result` (output) are defined in `main.cpp` with `#pragma pack(1)`. The assembly reads and writes them by byte offset, so any change to a struct must be mirrored in `voltify.asm`.

## Team

Add team member names here.
