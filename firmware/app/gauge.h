/* Gauge UI, ECU data, and knob handling. See gauge.c for widgets. */
#ifndef GAUGE_H
#define GAUGE_H

#include "hal/hal_gpio.h"
#include "lib/display/display.h"
#include "lib/encoder/encoder.h"

/* Starts the panel on the given pins and draws the initial screen. Turning
 * the knob changes the page. A short push changes the theme. A long push
 * saves the page and theme, or clears the codes on a trouble-code page (see
 * gauge.c for the exact behavior of each). */
hal_status_t gauge_init(
    const display_pins_t * pins,
    hal_gpio_id_t push_btn,
    const encoder_cfg_t * knob
);

/* Call every loop: polls the knob and re-checks the ECU value and link
 * state, redrawing only the widgets whose text actually changed (see
 * text.h). */
void gauge_poll( uint32_t now_ms );

#endif /* GAUGE_H */
