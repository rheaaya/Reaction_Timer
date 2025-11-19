#ifndef HAL_LED_H
#define HAL_LED_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LED_GREEN = 0,
    LED_RED   = 1
} led_color_t;

// Initialize (sets triggers to "none" for direct control)
void led_init(void);

// Leave both LEDs off and (optionally) restore triggers if desired
void led_cleanup(void);

// Turn one LED on/off (note: red visually dominates green if both on)
void led_set(led_color_t color, bool on);

// Convenience: flash an LED 'count' times over 'total_ms' (even on/off)
void led_flash(led_color_t color, int count, int total_ms);

#ifdef __cplusplus
}
#endif

#endif // HAL_LED_H

