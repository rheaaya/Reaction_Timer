#include "hal/joystick.h"
#include <stdio.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <linux/spi/spidev.h>
#include <stdlib.h>
#include <time.h>

static const char* DEV = "/dev/spidev0.0";
static uint8_t SPI_MODE = 0;
static uint8_t SPI_BITS = 8;
static uint32_t SPI_SPEED = 250000;
static int spi_fd = -1;

static int centerX = 2048;
static int centerY = 2048;
static int threshold = 600;

static void sleep_ms(int ms) {
    struct timespec ts = { ms/1000, (long)(ms%1000)*1000000L };
    nanosleep(&ts, NULL);
}

static int read_ch(int fd, int ch, uint32_t speed_hz) {
    uint8_t tx[3] = {
        (uint8_t)(0x06 | ((ch & 0x04) >> 2)),
        (uint8_t)((ch & 0x03) << 6),
        0x00
    };
    uint8_t rx[3] = {0};
    struct spi_ioc_transfer tr = {
        .tx_buf = (unsigned long)tx,
        .rx_buf = (unsigned long)rx,
        .len = 3,
        .speed_hz = speed_hz,
        .bits_per_word = 8,
        .cs_change = 0
    };
    if (ioctl(fd, SPI_IOC_MESSAGE(1), &tr) < 1) return -1;
    return ((rx[1] & 0x0F) << 8) | rx[2];
}

void joystick_init(void) {
    spi_fd = open(DEV, O_RDWR);
    if (spi_fd < 0) return;
    ioctl(spi_fd, SPI_IOC_WR_MODE, &SPI_MODE);
    ioctl(spi_fd, SPI_IOC_WR_BITS_PER_WORD, &SPI_BITS);
    ioctl(spi_fd, SPI_IOC_WR_MAX_SPEED_HZ, &SPI_SPEED);

    const int N = 16;
    long sumX = 0, sumY = 0;
    for (int i = 0; i < N; i++) {
        int x = read_ch(spi_fd, 0, SPI_SPEED);
        int y = read_ch(spi_fd, 1, SPI_SPEED);
        if (x >= 0) sumX += x;
        if (y >= 0) sumY += y;
        sleep_ms(5);
    }
    if (sumX > 0 && sumY > 0) {
        centerX = (int)(sumX / N);
        centerY = (int)(sumY / N);
    }
}

void joystick_cleanup(void) {
    if (spi_fd >= 0) {
        close(spi_fd);
        spi_fd = -1;
    }
}

js_dir_t joystick_read_dir(void) {
    if (spi_fd < 0) return JS_NONE;
    int adcX = read_ch(spi_fd, 0, SPI_SPEED);
    int adcY = read_ch(spi_fd, 1, SPI_SPEED);
    if (adcX < 0 || adcY < 0) return JS_NONE;

    int dx = adcX - centerX;
    int dy = adcY - centerY;
    int adx = dx < 0 ? -dx : dx;
    int ady = dy < 0 ? -dy : dy;
    if (adx < threshold && ady < threshold) return JS_NONE;

    if (ady >= adx) {
        if (dy > threshold)  return JS_UP;
        if (-dy > threshold) return JS_DOWN;
    } else {
        if (dx > threshold)  return JS_RIGHT;
        if (-dx > threshold) return JS_LEFT;
    }
    return JS_NONE;
}

int joystick_pressed_up_or_down(void) {
    js_dir_t d = joystick_read_dir();
    return (d == JS_UP || d == JS_DOWN) ? 1 : 0;
}
