# Guitar tuner on the TM4C123

Guitar tuner for the TM4C123 LaunchPad (TM4C123GH6PM). A piezo disc stuck on the guitar body goes through a small op-amp board into the ADC. The code finds the pitch with autocorrelation and prints TUNE UP, TUNE DOWN or TUNE DONE on the UART, for whichever string you pick with keys 1 to 6.

Made for EE602L (Embedded Systems Lab) at IIT Dharwad, group 5, November 2026. On the bench all six open strings read within about 3.5 cents, and the verdict matched a phone tuner app.

```
TUNE UP    (81.0 Hz)
TUNE DOWN  (83.6 Hz)
TUNE DONE  (82.4 Hz)
```

<p align="center"><img src="docs/figures/fig1_block_diagram.png" width="620" alt="block diagram"></p>

## Quick facts

- TM4C123GH6PM at 80 MHz (16 MHz crystal and PLL)
- input on PE2 (AIN1, J3 pin 8), ADC0 sequencer 3, started by Timer0A
- 16 kHz sampling, 2048 samples per block (128 ms)
- pitch search from 66.7 to 444 Hz (lags 240 down to 36)
- tuned means within 5 cents
- UART1 on PB1 (TX) and PB0 (RX), 115200 8N1
- one C file of about 340 lines, plain register access, no math library
- about 9 KB of RAM

## How it works

The analog board (LM258 on 5 V) puts the piezo signal on a 1.65 V level, amplifies it (gain 1 to 11 with a pot) and runs it through a second order Sallen-Key low-pass at about 958 Hz. That takes 37 dB off at 8 kHz, the Nyquist frequency. A 1k resistor goes to the ADC pin. Schematic, parts and the KiCad PCB are in [hardware](hardware/).

Timer0A triggers each ADC conversion in hardware, so the sample spacing is exact. The main loop fills a block of 2048 samples. The DC level is removed and a normalised autocorrelation is computed for lags up to 241. For every positive lobe we keep the highest point, then take the first peak that reaches 90 % of the highest one. Picking the first one instead of the highest avoids octave errors. If the highest peak is under 0.8 the block is thrown away as not periodic. A parabola through the three points around the peak gives the fractional lag, and the frequency is 16000 divided by that lag. More detail in [docs/algorithm.md](docs/algorithm.md).

The error in cents is 1200 * log2(f / f_target). There is no math library on the project, so log2 is done with a short series. TUNE UP below -5 cents, TUNE DOWN above +5, TUNE DONE in between.

To keep the output steady, each string has its own quiet limit (mains hum matters on the low strings), the first block after a pluck is skipped, and the median of the last three readings is shown.

### Why not an FFT

With 2048 samples at 16 kHz an FFT bin is 7.8 Hz wide, which is up to 80 cents on the low E. Getting to 5 cents by zero padding would need around 33,600 samples, and we don't have that much RAM. The biggest FFT peak on a guitar is also often the 2nd or 3rd harmonic, so you get octave errors. Autocorrelation gives the period straight from a short block.

<p align="center"><img src="docs/figures/fig5_fft_vs_autocorrelation.png" width="720" alt="FFT peak vs autocorrelation"></p>

## Results

Steady part of the ring-down on the real guitar (Table 5 of the report):

| String | Target (Hz) | Detected (Hz) | Error (cents) |
|---|---|---|---|
| E2 | 82.41 | 82.4 to 82.5 | -0.2 to +1.9 |
| A2 | 110.00 | 109.8 to 110.0 | -3.2 to 0 |
| D3 | 146.83 | 146.6 to 146.8 | -2.7 to -0.4 |
| G3 | 196.00 | 195.6 to 195.7 | -3.5 to -2.7 |
| B3 | 246.94 | 246.6 to 247.1 | -2.4 to +1.1 |
| E4 | 329.63 | 329.3 | -1.7 |

One B3 reading (248.1 Hz, about +8 cents) said TUNE DOWN for a moment between good readings. The high strings die out fast on a piezo, so you only get one to a few readings per pluck.

## Folders

- `firmware/` main.c, the whole firmware
- `hardware/` schematic, parts, pin connections, and `kicad/` with the schematic and PCB files
- `test/` a test of the pitch code that runs on a PC
- `docs/` the full report (PDF), the algorithm notes and the figures

## Running it

On the board you need a LaunchPad, the analog board, a USB serial adapter and a terminal.

1. Wire it up as in [hardware/README.md](hardware/README.md). Filter output through 1k to PE2, op-amp supply from the LaunchPad 5 V and GND, UART on PB1 and PB0.
2. In Code Composer Studio make a TM4C123GH6PM project and add `firmware/main.c`. It includes TI's `tm4c123gh6pm.h` (comes with TivaWare), which is not copied here.
3. Build, flash, press reset.
4. Open a terminal, for example `minicom -D /dev/ttyUSB0 -b 115200`.
5. Press 1 to 6 for E2, A2, D3, G3, B3, E4, pluck, and follow the messages until you get TUNE DONE. Pressing another key changes the string.

On a PC, `make -C test run` builds `test/host_test.c`. It includes `firmware/main.c` as it is, stubs only the registers, and feeds fake guitar-like blocks to the real `find_pitch()`. It sweeps all six strings from -40 to +40 cents with three harmonic mixes (one with a weak fundamental), with and without 50 Hz hum. It also checks `log2_f()` against the C library and that noise-only blocks get rejected. Output right now:

```
blocks 324, pitch found 324, octave errors 0, worst error 3.93 cents, wrong direction (>=10 cents off) 0
```

This only tests the algorithm on synthetic signals. It does not replace the measurements on the real guitar above.

## Things that went wrong

- Every block was flagged as an overrun. An old sample was left in the ADC FIFO, so `Capture()` now empties the FIFO first.
- The ADC read 2.6 V at rest instead of 1.7 V, and the bare pin read 3.27 V even in reset. That looked like a fault at PE3 on our board, so the input moved to PE2.
- The pitch was off by about 24 cents. The default PIOSC clock is about 1.4 % off, so we run from the crystal with the PLL.
- On faint tails the pitch was off by tens of cents (50 Hz hum), and the attack gave outliers. Fixed with the per-string quiet limit, skipping the first block and the median of 3.

## What could be better

- The blocks are not back to back (collect 128 ms, process, print), so a short event can fall in the gap. Two buffers with interrupt capture would fix it.
- Hum limits the quiet tail of the low strings. A shielded cable, a lower impedance input stage or a digital high-pass would help.
- Only standard tuning is supported. Other tunings need another target table.
- Output is text only. An LCD or LED meter would suit a tuner better.
- The 30 ms per block processing time is an estimate. It can be measured with a spare GPIO and a scope.

## Authors

Kaushal Aditya Bhooshan (EE23BT041) and Divyaansh Dhingra (EE23BT021), Department of Electrical Engineering, IIT Dharwad.

## References

1. P. McLeod and G. Wyvill, "A smarter way to find pitch", ICMC 2005.
2. A. de Cheveigne and H. Kawahara, "YIN, a fundamental frequency estimator for speech and music", JASA 111(4), 2002.
3. TI, TM4C123GH6PM data sheet.

MIT license, see [LICENSE](LICENSE).
