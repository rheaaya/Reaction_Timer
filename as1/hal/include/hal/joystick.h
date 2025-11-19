#ifndef HAL_JOYSTICK_H
#define HAL_JOYSTICK_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    JOY_NONE = 0,
    JOY_UP,
    JOY_DOWN,
    JOY_LEFT,
    JOY_RIGHT
} joystick_dir_t;

typedef struct {
    const char *spidev_path;   // e.g., "/dev/spidev0.0"
    uint32_t    speed_hz;      // e.g., 250000
    int         ch_x;          // ADC channel for X axis (0..7)
    int         ch_y;          // ADC channel for Y axis (0..7)

    // Auto-calibration parameters
    int         x_min_init;    // initial guess (e.g., 50)
    int         x_max_init;    // initial guess (e.g., 4040)
    int         y_min_init;    // initial guess
    int         y_max_init;    // initial guess
    int         deadband;      // +/- raw counts around center to treat as neutral (e.g., 100)
    int         press_threshold_pct; // % toward an extreme to consider “pressed” (e.g., 70)

    // Hysteresis in raw counts to prevent chatter near threshold (e.g., 80)
    int         hysteresis_counts;
} joystick_config_t;

// Initialize and cleanup
void joystick_init(const joystick_config_t *cfg);
void joystick_cleanup(void);

// Read current joystick direction (uses auto-calibration + thresholds)
joystick_dir_t joystick_read_direction(void);

// Read raw channels (12-bit: 0..4095); returns 0 on success, -1 on error
int joystick_read_raw(int *out_x, int *out_y);

// True if user is pressing any of up/down/left/right beyond threshold
bool joystick_is_any_pressed(void);

#ifdef __cplusplus
}
#endif

#endif // HAL_JOYSTICK_H

