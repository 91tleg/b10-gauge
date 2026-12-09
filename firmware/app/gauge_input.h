/* Gestures of the knob's push switch: debounce, tap versus hold, and nothing
 * else. It reports what the user did; gauge.c decides what that does. Turns
 * are read through lib/encoder. */
#ifndef GAUGE_INPUT_H
#define GAUGE_INPUT_H

#include <stdbool.h>
#include <stdint.h>

#include "hal/hal_gpio.h"

typedef enum
{
    PUSH_EVENT_NONE,
    PUSH_EVENT_PRESS, /* debounced down: a tap or a hold may follow */
    PUSH_EVENT_TAP,   /* released within the tap window */
    PUSH_EVENT_HOLD,  /* still down past the tap window */
    PUSH_EVENT_ABORT, /* released too late for a tap, with no LONG */
    PUSH_EVENT_LONG   /* held the full time; then it goes quiet */
} push_event_t;

/* Opens the switch as an input and watches its edges. Logs a line if the
 * watch cannot be set up, since a switch without a watch cannot respond. */
void gauge_input_init( hal_gpio_id_t push_btn );

/* Call once per loop, before the event call: reads the latest edges. */
void gauge_input_poll( void );

/* Call only while a press is being recognized. After LONG it returns
 * nothing until gauge_input_push_reset(). */
push_event_t gauge_input_push( uint32_t now_ms );

/* Back to waiting for a fresh press. If the switch is still down, that press
 * is ignored until it is released, so it cannot also be a tap or a hold. */
void gauge_input_push_reset( void );

/* The switch as it stands now, for a caller that has stopped calling
 * gauge_input_push(): still down, and down for the debounce time. */
bool gauge_input_push_down( void );
bool gauge_input_push_settled( uint32_t now_ms );

#endif /* GAUGE_INPUT_H */
