#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <time.h>

#include "hal/led.h"
#include "hal/joystick.h"

// Time helpers
static long long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return (long long)ts.tv_sec * 1000LL + (long long)(ts.tv_nsec / 1000000LL);
}
static void sleep_ms(long long ms)
{
    const long NS_PER_MS = 1000000L;
    struct timespec req = { .tv_sec = (time_t)(ms / 1000), .tv_nsec = (long)((ms % 1000) * NS_PER_MS) };
    nanosleep(&req, NULL);
}

// Random in [min_ms, max_ms]
static long long rand_range_ms(long long min_ms, long long max_ms)
{
    long long span = max_ms - min_ms;
    long long r = (long long) (rand() % (span + 1));
    return min_ms + r;
}

static void flash_ready_sequence(void)
{
    printf("Get ready...\n");
    for (int i = 0; i < 4; i++) {
        led_set(LED_GREEN, true);
        sleep_ms(250);
        led_set(LED_GREEN, false);
        led_set(LED_RED, true);
        sleep_ms(250);
        led_set(LED_RED, false);
    }
}

int main(void)
{
    // Seed RNG
    struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts);
    srand((unsigned)ts.tv_nsec ^ (unsigned)ts.tv_sec);

    printf("Hello embedded world, from Riya!\n\n");
    printf("When the LEDs light up, press the joystick in that direction!\n");
    printf("(Press left or right to exit)\n");

    // Init HALs
    led_init();

    joystick_config_t jcfg = {
        .spidev_path = "/dev/spidev0.0",
        .speed_hz = 250000,
        .ch_x = 0, .ch_y = 1,          // Adjust if your wiring is different
        .x_min_init = 50, .x_max_init = 4040,
        .y_min_init = 50, .y_max_init = 4040,
        .deadband = 100,
        .press_threshold_pct = 70,     // Must push ~70% toward edge
        .hysteresis_counts = 80
    };
    joystick_init(&jcfg);

    long long best_ms = -1;

    while (1) {
        flash_ready_sequence();

        // Step 2: If user is pressing up/down, tell them once and wait release
        joystick_dir_t d = joystick_read_direction();
        if (d == JOY_UP || d == JOY_DOWN) {
            printf("Please let go of joystick.\n");
            // Wait until neutral (not up/down)
            while (1) {
                d = joystick_read_direction();
                if (!(d == JOY_UP || d == JOY_DOWN)) break;
                // Allow user to exit with left/right even here
                if (d == JOY_LEFT || d == JOY_RIGHT) {
                    printf("User selected to quit.\n");
                    goto cleanup;
                }
                sleep_ms(10);
            }
        }

        // Step 3: Random delay 0.5s..3.0s (no polling during delay as per assignment)
        long long delay_ms = rand_range_ms(500, 3000);
        sleep_ms(delay_ms);

        // Step 4: After the delay, if user is pressing up/down, "too soon" and restart
        d = joystick_read_direction();
        if (d == JOY_UP || d == JOY_DOWN) {
            printf("Too soon! Try again.\n");
            // Small visual cue
            led_flash(LED_RED, 2, 400);
            continue;
        }
        if (d == JOY_LEFT || d == JOY_RIGHT) {
            printf("User selected to quit.\n");
            break;
        }

        // Step 5: pick UP or DOWN
        int want_up = (rand() & 1);
        if (want_up) {
            printf("Press UP now!\n");
            led_set(LED_GREEN, true);
        } else {
            printf("Press DOWN now!\n");
            led_set(LED_RED, true);
        }

        // Step 6: time to first press in any direction, with 5s timeout
        long long t0 = now_ms();
        joystick_dir_t pressed = JOY_NONE;
        while (1) {
            pressed = joystick_read_direction();
            if (pressed != JOY_NONE) break;
            if (now_ms() - t0 > 5000) {
                printf("No input within 5000ms; quitting!\n");
                goto cleanup;
            }
            sleep_ms(5);
        }
        long long elapsed = now_ms() - t0;

        // Clear LED for evaluation and feedback
        led_set(LED_GREEN, false);
        led_set(LED_RED, false);

        // Step 7: evaluate
        if ((want_up && pressed == JOY_UP) || (!want_up && pressed == JOY_DOWN)) {
            printf("Correct!\n");
            if (best_ms < 0 || elapsed < best_ms) {
                best_ms = elapsed;
                printf("New best time!\n");
            }
            printf("Your reaction time was %lldms; best so far in game is %lldms.\n",
                   elapsed, best_ms);
            // Flash green 5 times in 1 second
            led_flash(LED_GREEN, 5, 1000);
        } else if (pressed == JOY_LEFT || pressed == JOY_RIGHT) {
            printf("User selected to quit.\n");
            break;
        } else {
            printf("Incorrect.\n");
            // Flash red 5 times in 1 second
            led_flash(LED_RED, 5, 1000);
        }
    }

cleanup:
    led_cleanup();
    joystick_cleanup();
    return 0;
}

