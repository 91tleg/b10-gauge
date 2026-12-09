#include "app/ecu_io.h"
#include "app/fw_info.h"
#include "app/gauge.h"
#include "app/hil_test.h"
#include "bsp.h"
#include "hal/hal_log.h"
#include "hal/hal_nvm.h"
#include "hal/hal_time.h"
#include "hal/hal_wdt.h"

/* Allow for ECU and display startup before the first feed. */
#define WDT_TIMEOUT_MS ( 4000u )

/* Yield without delaying a 1953 baud byte. */
#define LOOP_DELAY_MS ( 1u )

int main( void )
{
    /* No backlight line wired yet (see bsp.h); backlight is left at its
     * default id and unused because has_backlight is false. */
    const display_pins_t display_pins = {
        .spi           = BSP_SPI_DISPLAY,
        .cs            = BSP_GPIO_DISPLAY_CS,
        .dc            = BSP_GPIO_DISPLAY_DC,
        .reset         = BSP_GPIO_DISPLAY_RESET,
        .backlight     = ( hal_gpio_id_t )0u,
        .has_backlight = false,
        .spi_hz        = BSP_DISPLAY_SPI_HZ
    };

    const encoder_cfg_t knob = {
        .qdec             = BSP_QDEC_KNOB,
        .counts_per_click = BSP_KNOB_COUNTS_PER_CLICK,
        .reversed         = BSP_KNOB_REVERSED
    };

    hal_status_t ecu_status;
    hal_status_t gauge_status;

    /* Arm before any HAL call that could hang. */
    if ( hal_wdt_start( WDT_TIMEOUT_MS ) != HAL_STATUS_OK )
    {
        hal_log_write( "wdt not armed" );
    }

    /* Print the version before initializing peripherals. */
    hal_log_write( fw_info.version );

    /* The saved page and theme are read while the gauge starts. */
    ( void )hal_nvm_init();

    /* Open the ECU link first: it is quick. An ECU failure must not block
     * the display. */
    ecu_status = ecu_io_init( BSP_UART_ECU );

    /* Draw the first frame before anything slow, so the gauge is showing
     * something almost as soon as it powers on. It runs without an ECU. */
    gauge_status = gauge_init( &display_pins, BSP_GPIO_KNOB_PUSH, &knob );
    if ( gauge_status != HAL_STATUS_OK )
    {
        hal_log_write( "display not ready" );
    }

    hal_wdt_feed();

    for ( ;; )
    {
        uint32_t now = hal_millis();

        if ( ecu_status == HAL_STATUS_OK )
        {
            ecu_io_poll( now );
        }

        gauge_poll( now );
        hil_test_poll();

        hal_wdt_feed();
        hal_delay_ms( LOOP_DELAY_MS );
    }
}
