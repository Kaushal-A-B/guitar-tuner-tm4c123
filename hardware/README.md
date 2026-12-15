# Hardware

![schematic](schematic.png)

The analog board puts the piezo signal in the middle of the 0 to 3.3 V range of the ADC. U1 is an LM258 dual op-amp (U1A pins 1, 2, 3 and U1B pins 5, 6, 7) on 5 V (pin 8) and ground (pin 4), with 0.1 uF across the supply.

1. Bias. Two 10k resistors from 3.3 V give about 1.65 V, held by an 11 uF capacitor. It reaches the op-amp input through Rbias = 4.7M.
2. Input protection. The piezo goes through R1 = 1k into the input node. D1 and D2 (1N4007) clamp that node to 3.3 V and to ground, so finger taps don't hurt anything. Rbias and the piezo capacitance make a high-pass at 1/(2 pi Rbias Cp), which is 6.8 Hz for Cp = 5 nF and 1.35 Hz for 25 nF. The lowest string is 82 Hz, so it passes fine.
3. Gain stage. Non-inverting, gain 1 + Rf/Rg with Rg = 10k and Rf a 100k pot, so 1 to 11. A 10 uF capacitor in series with Rg makes the DC gain 1, so the bias is not amplified. The pot is wired as a variable resistor with the spare end tied to the wiper, so a bad wiper contact gives maximum gain instead of an open feedback loop. Set the gain so a hard pluck swings about 1.8 V peak to peak around 1.65 V.
4. Anti-aliasing filter. Unity gain Sallen-Key low-pass with R = 10k, C1 = 23.5 nF and C2 = 11.75 nF. That is fc = 957.8 Hz and Q = 0.707. At 330 Hz it is down 0.06 dB and at 8 kHz it is down 36.9 dB.

A 1k resistor after the filter limits current into the ADC pin.

![filter response](../docs/figures/fig2_filter_response.png)

## Parts

Some values were not in the lab, so we made them from series combinations and designed the filter for the real values.

| Needed | Built from | Result |
|---|---|---|
| Rbias 4.7M | 17 x 270k + 1 x 100k in series | 4.69M |
| 10 uF bias capacitor | two 22 uF in series | 11 uF |
| C1 22 nF | two 47 nF in series | 23.5 nF |
| C2 10 nF | four 47 nF in series | 11.75 nF |
| D1, D2 | 1N4007 | clamp diodes |

The rest: piezo disc, LM258, 10k resistors (bias divider, Rg, and the two filter resistors), 1k resistors (R1 and the ADC one), 100k pot, 10 uF capacitor for the gain stage, 0.1 uF decoupling.

## PCB

There is a single sided through-hole layout of this board in [kicad](kicad/). It plugs into J1/J3 of the LaunchPad. Read [kicad/README.md](kicad/README.md) before ordering, the part names there are different from the report.

## LaunchPad connections

| Signal | Pin | Header |
|---|---|---|
| filter output through 1k (ADC input) | PE2 (AIN1) | J3 pin 8 |
| UART TX (to adapter RX) | PB1 (U1TX) | J1 pin 4 |
| UART RX (from adapter TX) | PB0 (U1RX) | J1 pin 3 |
| op-amp supply 5 V | VBUS | J3 pin 1 |
| ground | GND | J3 pin 2 |
| bias divider 3.3 V | 3V3 | J1 pin 1 |

The op-amp runs from the LaunchPad 5 V, so it and the microcontroller power up together and the op-amp output can't drive the ADC pin while the microcontroller is off. The 3.3 V pin only feeds the bias divider and D1. All grounds are joined.

The first board used PE3 (AIN0). It read 2.6 V at rest instead of 1.7 V and the bare pin read 3.27 V even in reset, so we think that pin was faulty on our board and moved the input to PE2 (AIN1).
