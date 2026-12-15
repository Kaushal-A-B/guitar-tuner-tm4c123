# KiCad files

![pcb preview](pcb_preview.png)

The picture is drawn from the .kicad_pcb file with a script (component side, back copper in blue). It is not a KiCad export, so open the project in KiCad for the real view.

Single sided through-hole layout of the analog board. Parts go on top, all copper is on the back.

- `Guitar_Tuner.kicad_sch` schematic
- `Guitar_Tuner.kicad_pcb` board, 50 x 70 mm, rev 1, dated 2026-12-03
- `Guitar_Tuner.kicad_pro` project file

Tracks are 0.6 mm, clearance 0.4 mm, no vias and no zones. Holes are 0.9 mm for resistors, caps and the op-amp, 1.0 mm for the trimmer and headers, 1.2 mm for the diodes.

## Connection to the LaunchPad

J2 is four pins at LaunchPad header positions:

| J2 pin | Signal | LaunchPad |
|---|---|---|
| 1 | 3V3 | J1 pin 1 |
| 2 | 5 V | J3 pin 1 |
| 3 | GND | J3 pin 2 |
| 4 | filter output (through 1k) | J3 pin 8 (PE2) |

J3 is 100 mil inside J1, so pins 1 to 3 sit on two columns 2.54 mm apart and pin 4 is seven rows lower. The grey circles in the picture are the four LaunchPad headers. The board covers the J4/J2 area but has no pads there, so check that your header pins or sockets leave room under the board. The piezo goes on J1 (pin 1 input, pin 2 ground). UART is not on this board.

## Part names

KiCad uses different numbers than the report.

| Part | Report | KiCad |
|---|---|---|
| piezo series resistor | R1 | R1 (1k) |
| bias divider | two 10k | R3, R4 |
| bias resistor | Rbias | R2 (4.7M) |
| bias capacitor | 10 uF | C3 |
| gain resistors | Rg, Rf | R5 (10k), RV1 (100k trimmer) |
| gain capacitor | Cg | C4 (10 uF) |
| filter resistors | R2, R3 | R6, R7 (10k) |
| filter capacitors | C1, C2 | C1 (22 nF), C2 (10 nF) |
| ADC series resistor | R4 | R8 (1k) |
| clamp diodes | D1, D2 | D1, D2 |
| decoupling | 0.1 uF | C5 |

C3 and C4 are polarised, the square pad is plus. On D1 and D2 the band is the cathode, pad 1. U1 pin 1 has the square pad and a dot.

## Good to know

- The schematic and board use C1 = 22 nF and C2 = 10 nF. That gives fc = 1073 Hz and Q = 0.742, 0.04 dB up at 330 Hz and 34.9 dB down at 8 kHz. The report filter used 23.5 nF and 11.75 nF from series parts (957.8 Hz, Q = 0.707, 36.9 dB down at 8 kHz). Both are fine for the strings. The board has one footprint per capacitor, so for the exact report values you would have to stack parts.
- The "Tuner:" footprints are saved inside the .kicad_pcb and there is no separate library. "Update PCB from schematic" will complain, so open the PCB directly.
- The PCB was saved in KiCad 10 and the schematic in the KiCad 8 format. Use KiCad 10.
- `.kicad_prl` is left out, it is only window state.
- These are layout files only. The report is about the circuit as we built and measured it. There are no test results for this PCB here.

## Before you order

1. Run the design rules check in KiCad. A script check found one spot under the 0.4 mm rule: the diagonal GND track passes 0.38 mm from pad 1 of J1. Any board house is fine with that, but the check will list it.
2. Check the real parts against the footprints: trimmer (3 pins in a row, 2.54 mm), electrolytics (2.54 mm spacing, 5 mm diameter), disc caps (5.08 mm), resistors (10.16 mm).
3. For a board house export Gerbers and drill files and look at them in a viewer first. For toner transfer print the back copper mirrored.
