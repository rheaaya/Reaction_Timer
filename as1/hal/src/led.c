#define _POSIX_C_SOURCE 200809L
#include "hal/led.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <time.h>

static const char *LED_GREEN_DIR = "/sys/class/leds/ACT";
static const char *LED_RED_DIR   = "/sys/class/leds/PWR";

static int s_init = 0;

static void write_file(const char *dir, const char *file, const char *val)
{
    char path[256];
    snprintf(path, sizeof(path), "%s/%s", dir, file);

    FILE *f = fopen(path, "w");
    if (!f) {
        perror("led: fopen");
        exit(EXIT_FAILURE);
    }
    if (fprintf(f, "%s", val) <= 0) {
        perror("led: fprintf");
        fclose(f);
        exit(EXIT_FAILURE);
    }
    fclose(f);
}

static void sleep_ms(int ms)
{
    struct timespec ts = { .tv_sec = ms / 1000, .tv_nsec = (long)(ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

void led_init(void)
{
    if (s_init) return;

    // Set trigger to "none" for direct control (per LED guide)
    write_file(LED_GREEN_DIR, "trigger", "none");
    // Small delay to allow kernel to expose brightness reliably
    sleep_ms(100);
    write_file(LED_RED_DIR, "trigger", "none");
    sleep_ms(100);

    // Ensure both off
    write_file(LED_GREEN_DIR, "brightness", "0");
    write_file(LED_RED_DIR,   "brightness", "0");

    s_init = 1;
}

void led_cleanup(void)
{
    if (!s_init) return;

    // Leave both LEDs off at shutdown
    write_file(LED_GREEN_DIR, "brightness", "0");
    write_file(LED_RED_DIR,   "brightness", "0");

    // (Optionally return green to heartbeat)
    // write_file(LED_GREEN_DIR, "trigger", "heartbeat");

    s_init = 0;
}

void led_set(led_color_t color, bool on)
{
    const char *dir = (color == LED_GREEN) ? LED_GREEN_DIR : LED_RED_DIR;
    write_file(dir, "brightness", on ? "1" : "0");
}

void led_flash(led_color_t color, int count, int total_ms)
{
    if (count <= 0 || total_ms <= 0) return;
    int half = total_ms / (count * 2);
    for (int i = 0; i < count; i++) {
        led_set(color, true);
        sleep_ms(half);
        led_set(color, false);
        sleep_ms(half);
    }
}

