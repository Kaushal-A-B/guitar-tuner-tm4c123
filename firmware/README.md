# Firmware

`main.c` is the whole firmware, the version that ran on the board. Plain register access on top of TI's `tm4c123gh6pm.h`, no peripheral library and no math library.

What is in it:

- `PLL_Init`: 80 MHz clock from the 16 MHz crystal
- `UART_setup`, `UART_send`, `UART_receive`, `UART_available`, `UART_puts`, `UART_putu`: UART1 on PB0/PB1, 115200 8N1
- `ADC0_Init`: PE2 as analog input, ADC0 sequencer 3, timer trigger
- `Timer0A_Init`: 16 kHz trigger (load value 4999)
- `Capture`: collects 2048 samples into `buf`, empties the FIFO first
- `loud_enough`: ignores blocks that are too quiet to be a plucked string
- `find_pitch`: autocorrelation, returns the frequency
- `middle_value`: median of the last three readings
- `log2_f`: log2 without the math library
- `show_result`: prints TUNE UP / TUNE DOWN / TUNE DONE and the frequency

The constants you might want to change are at the top: `FS_HZ`, `N_SAMP`, `LAG_MIN`, `LAG_MAX`, `TOL_CENTS`, and the `min_pp[]` and `target[]` tables.

`tm4c123gh6pm.h` is from TI (TivaWare) and is not in this repo. To try the code on a PC without it, use the stub in [../test/stubs](../test/stubs) with `make -C ../test run`.
