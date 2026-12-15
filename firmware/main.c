#include <stdint.h>
#include "tm4c123gh6pm.h"

/* Guitar tuner
 * piezo -> analog board -> PE2 (AIN1) -> ADC0 at 16 kHz (Timer0A trigger)
 * 2048 samples -> autocorrelation -> frequency -> compare with the chosen string
 * UART1 (PB1 = TX, PB0 = RX) to a terminal, 115200 8N1
 */

#define SYS_CLK      80000000u
#define FS_HZ        16000u
#define TIMER_LOAD   (SYS_CLK / FS_HZ - 1)   /* 4999 */
#define N_SAMP       2048u

#define LAG_MIN      36u                     /* 16000/36 = 444 Hz */
#define LAG_MAX      240u                    /* 16000/240 = 67 Hz */
#define TOL_CENTS    5                       /* within 5 cents = tuned */

static uint16_t buf[N_SAMP];
static int16_t x[N_SAMP];
static float    nsdf[LAG_MAX + 2];

/* blocks quieter than this are ignored, per string (adc codes); the low strings need more because of mains hum */
static const uint32_t min_pp[6]   = {450, 350, 280, 250, 250, 250};
static const float target[6]      = {82.41f, 110.00f, 146.83f, 196.00f, 246.94f, 329.63f};
static const char *string_name[6] = {"E2", "A2", "D3", "G3", "B3", "E4"};

void PLL_Init(void);
void ADC0_Init(void);
void Timer0A_Init(void);
void Capture(void);
uint32_t loud_enough(uint32_t s);
float middle_value(float *h, uint32_t n);
uint32_t find_pitch(float *freq);
float log2_f(float v);
void show_result(uint32_t s, float freq);
void select_string(uint32_t *s);

void UART_setup(void);
void UART_send(char c);
char UART_receive(void);
int UART_available(void);
void UART_puts(const char *s);
void UART_putu(uint32_t v);

int main(void)
{
    uint32_t s = 0, n = 0, settled = 0;
    float freq, hist[3];

    NVIC_CPAC_R |= 0x00F00000;      /* turn on the FPU */
    PLL_Init();
    UART_setup();
    ADC0_Init();
    Timer0A_Init();

    UART_puts("\r\nGuitar tuner\r\n");
    UART_puts("Select string: 1=E2  2=A2  3=D3  4=G3  5=B3  6=E4\r\n");
    while (s == 0) {                /* wait for the first valid key */
        char k = UART_receive();
        if (k >= '1' && k <= '6') s = k - '0';
    }
    s = s - 1;
    UART_puts("Tuning "); UART_puts(string_name[s]); UART_puts(", pluck the string\r\n");

    while (1) {
        if (UART_available()) {      /* a new key changes the string */
            char k = UART_receive();
            if (k >= '1' && k <= '6') {
                s = k - '1';
                n = 0; settled = 0;
                UART_puts("Tuning "); UART_puts(string_name[s]); UART_puts(", pluck the string\r\n");
            }
        }
        Capture();
        if (!loud_enough(s)) {       /* silence, start over for the next pluck */
            n = 0; settled = 0;
            continue;
        }
        if (!settled) {              /* skip the first block, the pluck itself is not steady */
            settled = 1;
            continue;
        }
        if (find_pitch(&freq)) {
            hist[2] = hist[1]; hist[1] = hist[0]; hist[0] = freq;
            if (n < 3) n++;
            show_result(s, middle_value(hist, n));    /* median of the last 3 readings */
        }
    }
}

/* 80 MHz from the crystal, same as Lab 9 */
void PLL_Init(void)
{
    SYSCTL_RCC2_R |= SYSCTL_RCC2_USERCC2;
    SYSCTL_RCC2_R |= SYSCTL_RCC2_BYPASS2;
    SYSCTL_RCC_R = (SYSCTL_RCC_R & ~SYSCTL_RCC_XTAL_M) | SYSCTL_RCC_XTAL_16MHZ;
    SYSCTL_RCC2_R &= ~SYSCTL_RCC2_OSCSRC2_M;
    SYSCTL_RCC2_R &= ~SYSCTL_RCC2_PWRDN2;
    SYSCTL_RCC2_R |= SYSCTL_RCC2_DIV400;
    SYSCTL_RCC2_R = (SYSCTL_RCC2_R & ~0x1FC00000) | (4 << 22);   /* 400 MHz / 5 */
    while ((SYSCTL_RIS_R & SYSCTL_RIS_PLLLRIS) == 0) {}
    SYSCTL_RCC2_R &= ~SYSCTL_RCC2_BYPASS2;
}

/* PE2 = AIN1, sample sequencer 3, started by Timer0A */
void ADC0_Init(void)
{
    SYSCTL_RCGCGPIO_R |= 0x10;
    while ((SYSCTL_PRGPIO_R & 0x10) == 0) {}
    GPIO_PORTE_DIR_R   &= ~0x04;
    GPIO_PORTE_AFSEL_R |= 0x04;
    GPIO_PORTE_DEN_R   &= ~0x04;
    GPIO_PORTE_AMSEL_R |= 0x04;

    SYSCTL_RCGCADC_R |= 0x01;
    while ((SYSCTL_PRADC_R & 0x01) == 0) {}

    ADC0_PC_R = 0x01;                                  /* 125 ksps max */
    ADC0_CC_R = 0x01;                                  /* PIOSC clock */
    ADC0_ACTSS_R &= ~0x08;
    ADC0_EMUX_R = (ADC0_EMUX_R & ~0xF000) | 0x5000;    /* timer trigger */
    ADC0_SSMUX3_R = 1;                                 /* AIN1 */
    ADC0_SSCTL3_R = 0x06;                              /* one sample, set flag */
    ADC0_IM_R &= ~0x08;
    ADC0_ACTSS_R |= 0x08;
}

/* Timer0A time-out starts one ADC conversion, 16000 times a second */
void Timer0A_Init(void)
{
    SYSCTL_RCGCTIMER_R |= 0x01;
    while ((SYSCTL_PRTIMER_R & 0x01) == 0) {}

    TIMER0_CTL_R &= ~TIMER_CTL_TAEN;
    TIMER0_CFG_R = TIMER_CFG_16_BIT;
    TIMER0_TAMR_R = TIMER_TAMR_TAMR_PERIOD;
    TIMER0_TAPR_R = 0;
    TIMER0_TAILR_R = TIMER_LOAD;
    TIMER0_IMR_R = 0;
    TIMER0_CTL_R |= TIMER_CTL_TAOTE;
    TIMER0_CTL_R |= TIMER_CTL_TAEN;
}

/* read 2048 samples (128 ms) into buf */
void Capture(void)
{
    uint32_t i;

    while ((ADC0_SSFSTAT3_R & 0x100) == 0) {           /* throw away old samples */
        (void)ADC0_SSFIFO3_R;
    }
    ADC0_ISC_R = 0x08;

    for (i = 0; i < N_SAMP; i++) {
        while ((ADC0_RIS_R & 0x08) == 0) {}
        buf[i] = (uint16_t)(ADC0_SSFIFO3_R & 0xFFF);
        ADC0_ISC_R = 0x08;
    }
}

/* 1 if the block is big enough to be a plucked string and not just noise */
uint32_t loud_enough(uint32_t s)
{
    uint32_t i, mn = 4095, mx = 0;

    for (i = 0; i < N_SAMP; i++) {
        if (buf[i] < mn) mn = buf[i];
        if (buf[i] > mx) mx = buf[i];
    }
    return (mx - mn) >= min_pp[s];
}

/* Autocorrelation. Compare the block with a shifted copy of itself;
 * the shift where they match best is the period. Returns 1 if a pitch was found. */
uint32_t find_pitch(float *freq)
{
    uint32_t i, tau, sum = 0;
    int64_t m = 0;

    for (i = 0; i < N_SAMP; i++) sum += buf[i];
    int32_t mean = (int32_t)(sum / N_SAMP);
    for (i = 0; i < N_SAMP; i++) {                   /* remove the dc level */
        x[i] = (int16_t)((int32_t)buf[i] - mean);
        m += 2 * (int32_t)x[i] * (int32_t)x[i];
    }

    /* nsdf = 2*r/m, always between -1 and 1 (1 = perfect match) */
    for (tau = 0; tau <= LAG_MAX + 1; tau++) {
        int64_t r = 0;
        for (i = 0; i + tau < N_SAMP; i++) r += (int32_t)x[i] * (int32_t)x[i + tau];
        nsdf[tau] = (m > 0) ? (2.0f * (float)r) / (float)m : 0.0f;

        m -= (int32_t)x[N_SAMP - 1 - tau] * (int32_t)x[N_SAMP - 1 - tau];
        m -= (int32_t)x[tau] * (int32_t)x[tau];
    }

    /* highest point of each positive lobe after the first one = candidate periods */
    uint32_t pk_lag[16], npk = 0;
    float pk_val[16], top = 0.0f;

    tau = 1;
    while (tau <= LAG_MAX && nsdf[tau] > 0.0f) tau++;
    while (tau <= LAG_MAX) {
        uint32_t best_lag = 0;
        float best = 0.0f;
        while (tau <= LAG_MAX && nsdf[tau] <= 0.0f) tau++;
        while (tau <= LAG_MAX && nsdf[tau] > 0.0f) {
             if (nsdf[tau] > best) { best = nsdf[tau]; best_lag = tau; }
             tau++;
        }
        if (best_lag >= LAG_MIN && npk < 16 &&
             nsdf[best_lag] >= nsdf[best_lag - 1] && nsdf[best_lag] >= nsdf[best_lag + 1]) {
             pk_lag[npk] = best_lag;
             pk_val[npk] = best;
             if (best > top) top = best;
             npk++;
        }
    }
    if (npk == 0 || top < 0.8f) return 0;             /* not periodic enough */

    uint32_t k = 0;
    while (pk_val[k] < 0.9f * top) k++;              /* first strong peak, avoids octave errors */

    /* parabola through the peak and its neighbours for a finer lag */
    uint32_t L = pk_lag[k];
    float y1 = nsdf[L - 1], y2 = nsdf[L], y3 = nsdf[L + 1];
    float den = y1 - 2.0f * y2 + y3;
    float delta = (den < 0.0f) ? 0.5f * (y1 - y3) / den : 0.0f;

    *freq = (float)FS_HZ / ((float)L + delta);
    return 1;
}

/* median of the last n readings (n = 1..3), one stray value does not get through */
float middle_value(float *h, uint32_t n)
{
    float a = h[0], b = h[1], c = h[2];

    if (n == 1) return a;
    if (n == 2) return (a + b) / 2.0f;
    if ((a >= b && a <= c) || (a <= b && a >= c)) return a;
    if ((b >= a && b <= c) || (b <= a && b >= c)) return b;
    return c;
}

/* log2 without the math library: v = m * 2^e, then a series for ln(m) */
float log2_f(float v)
{
    int32_t e = 0;
    while (v >= 2.0f) { v *= 0.5f; e++; }
    while (v < 1.0f) { v *= 2.0f; e--; }

    float z = (v - 1.0f) / (v + 1.0f);
    float z2 = z * z;
    float ln = 2.0f * z * (1.0f + z2 * (1.0f / 3.0f + z2 * (1.0f / 5.0f + z2 * (1.0f / 7.0f + z2 / 9.0f))));
    return (float)e + ln * 1.44269504f;
}

/* TUNE UP / TUNE DOWN / TUNE DONE with the detected frequency in brackets */
void show_result(uint32_t s, float freq)
{
    float cents = 1200.0f * log2_f(freq / target[s]);    /* + = too high, - = too low */
    uint32_t f10 = (uint32_t)(freq * 10.0f + 0.5f);

    if (cents < -TOL_CENTS)       UART_puts("TUNE UP");
    else if (cents > TOL_CENTS)   UART_puts("TUNE DOWN");
    else                          UART_puts("TUNE DONE");

    UART_puts("  (");
    UART_putu(f10 / 10);
    UART_send('.');
    UART_putu(f10 % 10);
    UART_puts(" Hz)\r\n");
}

/* ---- UART1: PB0 = U1RX, PB1 = U1TX ----
 * 80e6 / (16 * 115200) = 43.4028 -> IBRD = 43, FBRD = round(0.4028 * 64) = 26 */

void UART_setup(void)
{
    SYSCTL_RCGCUART_R |= 0x02;
    SYSCTL_RCGCGPIO_R |= 0x02;
    while ((SYSCTL_PRGPIO_R & 0x02) == 0) {}
    while ((SYSCTL_PRUART_R & 0x02) == 0) {}

    GPIO_PORTB_AMSEL_R &= ~0x03;
    GPIO_PORTB_AFSEL_R |= 0x03;
    GPIO_PORTB_PCTL_R   = (GPIO_PORTB_PCTL_R & 0xFFFFFF00) | 0x00000011;
    GPIO_PORTB_DEN_R   |= 0x03;

    UART1_CTL_R &= ~UART_CTL_UARTEN;
    UART1_IBRD_R = 43;
    UART1_FBRD_R = 26;
    UART1_LCRH_R = UART_LCRH_WLEN_8;
    UART1_CC_R   = 0x0;
    UART1_CTL_R |= (UART_CTL_UARTEN | UART_CTL_TXE | UART_CTL_RXE);
}

void UART_send(char c)
{
    while (UART1_FR_R & UART_FR_TXFF) {}
    UART1_DR_R = c;
}

char UART_receive(void)
{
    while (UART1_FR_R & UART_FR_RXFE) {}
    return (char)(UART1_DR_R & 0xFF);
}

int UART_available(void)
{
    return (UART1_FR_R & UART_FR_RXFE) == 0;
}

void UART_puts(const char *s)
{
    while (*s) {
        UART_send(*s++);
    }
}

void UART_putu(uint32_t v)
{
    char t[11];
    int n = 0;
    if (v == 0) {
        t[n++] = '0';
    }
    while (v) {
        t[n++] = (char)('0' + v % 10);
        v /= 10;
    }
    while (n--) {
        UART_send(t[n]);
    }
}
