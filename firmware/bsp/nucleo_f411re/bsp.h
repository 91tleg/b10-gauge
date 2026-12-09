/* HAL ids index the devices declared in board.overlay. */
#ifndef BSP_H
#define BSP_H

#include <stdbool.h>

#include "hal_gpio.h"
#include "hal_qdec.h"
#include "hal_spi.h"
#include "hal_uart.h"

/* hal-uarts = < ... >
 * The ECU's serial line, through the level shifter. */
#define BSP_UART_ECU ( ( hal_uart_id_t )0u )

/* hal-gpios = < ... > */
#define BSP_GPIO_DISPLAY_CS    ( ( hal_gpio_id_t )0u )
#define BSP_GPIO_DISPLAY_DC    ( ( hal_gpio_id_t )1u )
#define BSP_GPIO_DISPLAY_RESET ( ( hal_gpio_id_t )2u )
#define BSP_GPIO_KNOB_PUSH     ( ( hal_gpio_id_t )3u )

/* hal-qdecs = < ... > */
#define BSP_QDEC_KNOB ( ( hal_qdec_id_t )0u )

/* The knob fitted: counts for one click, and whether right and left are
 * swapped. */
#define BSP_KNOB_COUNTS_PER_CLICK ( 4u )
#define BSP_KNOB_REVERSED         ( false )

/* hal-spis = < ... > */
#define BSP_SPI_DISPLAY ( ( hal_spi_id_t )0u )

/* The display's bus clock. SPI1 divides 96 MHz by a power of two, so this is
 * exact. That needs short wires; lower it if the picture shows noise. */
#define BSP_DISPLAY_SPI_HZ ( 24000000u )

#endif /* BSP_H */
