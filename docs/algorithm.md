# Pitch detection

This is `find_pitch()` in [firmware/main.c](../firmware/main.c). It works on one block of 2048 samples taken at 16 kHz. The method is close to the normalised square difference function from McLeod and Wyvill (MPM), and to YIN.

## Steps

1. Subtract the block mean to get x[i]. The mean is not exactly 1.65 V because the op-amp input current shifts the bias by about 0.2 V.

2. For lags 0 to 241 compute

   ```
              2 * sum x[i] * x[i+t]
   n(t) = ---------------------------
           sum ( x[i]^2 + x[i+t]^2 )
   ```

   The sums run over the i where both samples exist. n(t) is between -1 and 1 and n(0) = 1. A value close to 1 means the signal repeats after t samples. The denominator is updated from one lag to the next by dropping two squares, so it is not recomputed every time.

3. After the first positive lobe (the big one at lag 0), the highest point of each later positive lobe is a candidate. Lags below 36 (above 444 Hz) are ignored.

4. Later peaks are multiples of the real period, and taking the highest one can give an octave error. So the code takes the first candidate that is at least 90 % of the highest. If even the highest is below 0.8, the block is not periodic enough and is rejected.

5. A parabola through n(t0-1), n(t0), n(t0+1) gives the offset

   ```
        n(t0-1) - n(t0+1)
   d = ------------------------------------,     f = 16000 / (t0 + d)
        2 * ( n(t0-1) - 2 n(t0) + n(t0+1) )
   ```

   One lag step is 8.9 cents on the low E and 36 cents on the high E, so without this the high strings would be too coarse.

## Comparing with the string

e = 1200 * log2(f / f_target), in cents, positive when the string is too high. TUNE UP for e < -5, TUNE DOWN for e > +5, TUNE DONE otherwise.

There is no log function on the project, so log2 splits v into m * 2^k with 1 <= m < 2 and sums the series ln m = 2 (z + z^3/3 + z^5/5 + ...) with z = (m-1)/(m+1). It agrees with the C library to about 0.002 cents over the range used (checked in `test/host_test.c`).

## Keeping the display steady

- Quiet limit per string. Blocks with a peak to peak under 450, 350, 280, 250, 250 and 250 ADC codes (E2, A2, D3, G3, B3, E4) are ignored. When the pluck fades, 50 Hz hum from the high impedance input becomes as big as the signal and pulls the low strings, so those need bigger limits.
- The first block after a pluck is skipped. The attack gave outliers, for example 85.3 Hz on the low E.
- The median of the last three readings is shown, so one stray value does not change the message.

<p align="center"><img src="figures/fig6_main_loop.png" width="380" alt="main loop"></p>

## FFT vs autocorrelation

| | FFT peak | Autocorrelation |
|---|---|---|
| Resolution at 82 Hz (2048 samples) | bin 7.8 Hz, up to 80 cents | lag step 8.9 cents, interpolated to a few cents |
| Weak fundamental | picks a harmonic | finds the real period |
| Samples needed for 5 cents | about 33,600 | 2048 |
| RAM | at least 16 KB plus tables | about 9 KB in total |
| Work per block | about 11,000 butterflies | about 466,000 multiply-adds |

![worst case rounding error](figures/fig4_error_vs_frequency.png)

Autocorrelation costs more. The 242 lags take about 466,000 multiply-accumulates, against about 11,000 butterflies for a 2048 point FFT. The Cortex-M4 does a multiply-accumulate in one cycle, and we estimate roughly 30 ms per block against the 128 ms it takes to collect one. That 30 ms is an estimate, not a measurement.

## Signal levels

At rest the block mean was about 2161 codes (1.74 V), near the designed 1.65 V, with 70 to 130 mV peak to peak of noise. A hard pluck on the low E gave a first block with a minimum of 1625 and a maximum of 3487 codes (1500 mV peak to peak, peak 2.81 V), so nothing clips. The pluck took about 2.3 s to die out and stayed above the noise the whole time.

![pluck decay](figures/fig7_pluck_decay.png)
