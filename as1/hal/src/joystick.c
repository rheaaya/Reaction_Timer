#define _POSIX_C_SOURCE 200809L
#include "hal/joystick.h"

#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/spi/spidev.h>
#include <string.h>
#include <time.h>

// -----------------------------------------------------------------------------
// State
// -----------------------------------------------------------------------------
static int s_fd = -1;
static joystick_config_t s_cfg;
static int s_inited = 0;

// Auto-calibration running min/max (12-bit ADC range expected 0..4095)
static int s_x_min, s_x_max, s_y_min, s_y_max;

static joystick_dir_t s_last_dir = JOY_NONE;

// -----------------------------------------------------------------------------
// Helpers
// -----------------------------------------------------------------------------
static inline int clampi(int v, int lo, int hi) {
    return (v < lo) ? lo : (v > hi) ? hi : v;
}

// SPI single-channel 12-bit read (MCP3008-style framing)
static int spi_read_ch(int fd, int ch, uint32_t speed_hz)
{
    if (ch < 0 || ch > 7) return -1;

    // Frame: 3-byte transfer
    // tx[0]: start bit + single-ended: 0x06 | ((ch & 0x04) >> 2)
    // tx[1]: high bits: (ch & 0x03) << 6
    // tx[2]: don't care
    uint8_t tx[3] = {
        (uint8_t)(0x06 | ((ch & 0x04) >> 2)),
        (uint8_t)((ch & 0x03) << 6),
        0x00
    };
    uint8_t rx[3] = {0, 0, 0};

    struct spi_ioc_transfer tr = {
        .tx_buf = (unsigned long)tx,
        .rx_buf = (unsigned long)rx,
        .len = 3,
        .speed_hz = speed_hz,
        .bits_per_word = 8,
        .cs_change = 0
    };

    if (ioctl(fd, SPI_IOC_MESSAGE(1), &tr) < 1) {
        return -1;
    }

    // 12-bit result is: ((rx[1] & 0x0F) << 8) | rx[2]
    return ((rx[1] & 0x0F) << 8) | rx[2];
}

// Convert raw to +/- percentage from center toward extremes with deadband
static void compute_axis_pct(int raw, int minv, int maxv, int deadband,
                             int *pct_neg, int *pct_pos)
{
    int span = maxv - minv;
    if (span < 2) span = 2; // avoid divide-by-zero

    int center = (minv + maxv) / 2;
    int span_half = span / 2;
    if (span_half < 1) span_half = 1;

    int delta = raw - center;

    if (delta > -deadband && delta < deadband) {
        *pct_neg = 0;
        *pct_pos = 0;
        return;
    }

    if (delta < 0) {
        int dist = center - raw;
        int pct = (dist * 100) / span_half;
        *pct_neg = clampi(pct, 0, 100);
        *pct_pos = 0;
    } else {
        int dist = raw - center;
        int pct = (dist * 100) / span_half;
        *pct_pos = clampi(pct, 0, 100);
        *pct_neg = 0;
    }
}

// Small sleep
static void sleep_ms(int ms)
{
    struct timespec ts = { .tv_sec = ms / 1000, .tv_nsec = (long)(ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

// -----------------------------------------------------------------------------
// API
// -----------------------------------------------------------------------------
void joystick_init(const joystick_config_t *cfg)
{
    if (!cfg) {
        fprintf(stderr, "joystick_init: cfg is NULL\n");
        exit(EXIT_FAILURE);
    }
    if (s_inited) return;

    s_cfg = *cfg;

    // Open SPI device
    const char *dev = s_cfg.spidev_path ? s_cfg.spidev_path : "/dev/spidev0.0";
    s_fd = open(dev, O_RDWR);
    if (s_fd < 0) {
        perror("joystick: open spidev");
        exit(EXIT_FAILURE);
    }

    // Configure SPI
    uint8_t mode = 0;
    uint8_t bits = 8;
    if (ioctl(s_fd, SPI_IOC_WR_MODE, &mode) == -1) { perror("joystick: set mode"); exit(EXIT_FAILURE); }
    if (ioctl(s_fd, SPI_IOC_WR_BITS_PER_WORD, &bits) == -1) { perror("joystick: set bpw"); exit(EXIT_FAILURE); }
    if (ioctl(s_fd, SPI_IOC_WR_MAX_SPEED_HZ, &s_cfg.speed_hz) == -1) { perror("joystick: set speed"); exit(EXIT_FAILURE); }

    // Seed min/max with provided initial guesses
    s_x_min = s_cfg.x_min_init; s_x_max = s_cfg.x_max_init;
    s_y_min = s_cfg.y_min_init; s_y_max = s_cfg.y_max_init;

    // Prime a few reads using low-level SPI (no dependency on s_inited)
    for (int i = 0; i < 8; i++) {
        int x = spi_read_ch(s_fd, s_cfg.ch_x, s_cfg.speed_hz);
        int y = spi_read_ch(s_fd, s_cfg.ch_y, s_cfg.speed_hz);
        if (x >= 0 && y >= 0) {
            if (x < s_x_min) s_x_min = x;
            if (x > s_x_max) s_x_max = x;
            if (y < s_y_min) s_y_min = y;
            if (y > s_y_max) s_y_max = y;
        }
        sleep_ms(5);
    }

    s_last_dir = JOY_NONE;
    s_inited = 1;
}

void joystick_cleanup(void)
{
    if (!s_inited) return;
    close(s_fd);
    s_fd = -1;
    s_inited = 0;
}

// Read raw X,Y (0..4095). Returns 0 on success, -1 on error.
int joystick_read_raw(int *out_x, int *out_y)
{
    if (!s_inited) return -1;
    if (!out_x || !out_y) return -1;

    int x = spi_read_ch(s_fd, s_cfg.ch_x, s_cfg.speed_hz);
    int y = spi_read_ch(s_fd, s_cfg.ch_y, s_cfg.speed_hz);
    if (x < 0 || y < 0) return -1;

    *out_x = x;
    *out_y = y;

    // Update auto-calibration
    if (x < s_x_min) s_x_min = x;
    if (x > s_x_max) s_x_max = x;
    if (y < s_y_min) s_y_min = y;
    if (y > s_y_max) s_y_max = y;

    return 0;
}

joystick_dir_t joystick_read_direction(void)
{
    if (!s_inited) return JOY_NONE;

    int x, y;
    if (joystick_read_raw(&x, &y) != 0) return JOY_NONE;

    int x_neg=0, x_pos=0, y_neg=0, y_pos=0;
    compute_axis_pct(x, s_x_min, s_x_max, s_cfg.deadband, &x_neg, &x_pos);
    compute_axis_pct(y, s_y_min, s_y_max, s_cfg.deadband, &y_neg, &y_pos);

    int th = s_cfg.press_threshold_pct;
    if (th < 0) th = 0; 
    else if (th > 100) th = 100;

    // Hysteresis: convert raw hysteresis_counts into an approx % of half-span
    int span_x = (s_x_max - s_x_min); if (span_x < 2) span_x = 2;
    int span_y = (s_y_max - s_y_min); if (span_y < 2) span_y = 2;

    int half_x = span_x / 2; if (half_x < 1) half_x = 1;
    int half_y = span_y / 2; if (half_y < 1) half_y = 1;

    int hyst_pct_x = (s_cfg.hysteresis_counts * 100) / half_x;
    int hyst_pct_y = (s_cfg.hysteresis_counts * 100) / half_y;

    int th_off_updn = th - hyst_pct_y; if (th_off_updn < 0) th_off_updn = 0;
    int th_off_lr   = th - hyst_pct_x; if (th_off_lr   < 0) th_off_lr   = 0;

    joystick_dir_t cand = JOY_NONE;

    // Priority: up/down over left/right (tweak if desired)
    if (y_pos >= th)       cand = JOY_UP;
    else if (y_neg >= th)  cand = JOY_DOWN;
    else if (x_neg >= th)  cand = JOY_LEFT;
    else if (x_pos >= th)  cand = JOY_RIGHT;

    // Stickiness when releasing (hysteresis)
    if (cand == JOY_NONE && s_last_dir != JOY_NONE) {
        switch (s_last_dir) {
            case JOY_UP:    if (y_pos > th_off_updn) cand = JOY_UP;    break;
            case JOY_DOWN:  if (y_neg > th_off_updn) cand = JOY_DOWN;  break;
            case JOY_LEFT:  if (x_neg > th_off_lr)   cand = JOY_LEFT;  break;
            case JOY_RIGHT: if (x_pos > th_off_lr)   cand = JOY_RIGHT; break;
            default: break;
        }
    }

    s_last_dir = cand;
    return cand;
}

bool joystick_is_any_pressed(void)
{
    return joystick_read_direction() != JOY_NONE;
}

