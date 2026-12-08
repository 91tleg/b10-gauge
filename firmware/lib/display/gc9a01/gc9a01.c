/* Blocking, single-instance GC9A01 SPI display driver.
 * init_steps follow Zephyr's gc9x01x driver and the Adafruit and Waveshare
 * sequences: FEh and EFh unlock the extended registers before anything else
 * is written. Verify the gamma and voltage values against the panel
 * vendor's before use on hardware; they can vary between panels. */
#include "lib/display/display.h"
#include "lib/display/panel_spi.h"

/* The GC9A01 is a 240 x 240 chip; a different size needs a different
 * driver, so a mismatch stops the build instead of drawing wrongly. */
#if ( DISPLAY_WIDTH != 240u ) || ( DISPLAY_HEIGHT != 240u )
#error                                                                         \
    "gc9a01 drives a 240 x 240 panel: set DISPLAY_WIDTH and DISPLAY_HEIGHT to 240"
#endif

#define CMD_SWRESET ( 0x01u )
#define CMD_SLPOUT  ( 0x11u )
#define CMD_INVON   ( 0x21u )
#define CMD_MADCTL  ( 0x36u )
#define CMD_COLMOD  ( 0x3Au )

/* clang-format off */
static const uint8_t d_eb[]     = { 0x14u };
static const uint8_t d_84[]     = { 0x40u };
static const uint8_t d_85[]     = { 0xFFu };
static const uint8_t d_86[]     = { 0xFFu };
static const uint8_t d_87[]     = { 0xFFu };
static const uint8_t d_88[]     = { 0x0Au };
static const uint8_t d_89[]     = { 0x21u };
static const uint8_t d_8a[]     = { 0x00u };
static const uint8_t d_8b[]     = { 0x80u };
static const uint8_t d_8c[]     = { 0x01u };
static const uint8_t d_8d[]     = { 0x01u };
static const uint8_t d_8e[]     = { 0xFFu };
static const uint8_t d_8f[]     = { 0xFFu };
static const uint8_t d_b6[]     = { 0x00u, 0x00u };
static const uint8_t d_madctl[] = { 0x48u };
static const uint8_t d_colmod[] = { 0x05u }; /* 16 bpp / RGB565 */
static const uint8_t d_90[]     = { 0x08u, 0x08u, 0x08u, 0x08u };
static const uint8_t d_bd[]     = { 0x06u };
static const uint8_t d_bc[]     = { 0x00u };
static const uint8_t d_ff[]     = { 0x60u, 0x01u, 0x04u };
static const uint8_t d_c3[]     = { 0x13u };
static const uint8_t d_c4[]     = { 0x13u };
static const uint8_t d_c9[]     = { 0x22u };
static const uint8_t d_be[]     = { 0x11u };
static const uint8_t d_e1[]     = { 0x10u, 0x0Eu };
static const uint8_t d_df[]     = { 0x21u, 0x0Cu, 0x02u };
static const uint8_t d_f0[]     = { 0x45u, 0x09u, 0x08u, 0x08u, 0x26u, 0x2Au };
static const uint8_t d_f1[]     = { 0x43u, 0x70u, 0x72u, 0x36u, 0x37u, 0x6Fu };
static const uint8_t d_f2[]     = { 0x45u, 0x09u, 0x08u, 0x08u, 0x26u, 0x2Au };
static const uint8_t d_f3[]     = { 0x43u, 0x70u, 0x72u, 0x36u, 0x37u, 0x6Fu };
static const uint8_t d_ed[]     = { 0x1Bu, 0x0Bu };
static const uint8_t d_ae[]     = { 0x77u };
static const uint8_t d_cd[]     = { 0x63u };
static const uint8_t d_70[]     = { 0x07u, 0x07u, 0x04u, 0x0Eu, 0x0Fu, 0x09u,
                                     0x07u, 0x08u, 0x03u };
static const uint8_t d_e8[]     = { 0x34u };
static const uint8_t d_62[]     = { 0x18u, 0x0Du, 0x71u, 0xEDu, 0x70u, 0x70u,
                                     0x18u, 0x0Fu, 0x71u, 0xEFu, 0x70u, 0x70u };
static const uint8_t d_63[]     = { 0x18u, 0x11u, 0x71u, 0xF1u, 0x70u, 0x70u,
                                     0x18u, 0x13u, 0x71u, 0xF3u, 0x70u, 0x70u };
static const uint8_t d_64[]     = { 0x28u, 0x29u, 0xF1u, 0x01u, 0xF1u, 0x00u,
                                     0x07u };
static const uint8_t d_66[]     = { 0x3Cu, 0x00u, 0xCDu, 0x67u, 0x45u, 0x45u,
                                     0x10u, 0x00u, 0x00u, 0x00u };
static const uint8_t d_67[]     = { 0x00u, 0x3Cu, 0x00u, 0x00u, 0x00u, 0x01u,
                                     0x54u, 0x10u, 0x32u, 0x98u };
static const uint8_t d_74[]     = { 0x10u, 0x85u, 0x80u, 0x00u, 0x00u, 0x4Eu,
                                     0x00u };
static const uint8_t d_98[]     = { 0x3Eu, 0x07u };
/* {command, data length, delay after (ms), data} */
static const panel_step_t init_steps[] = {
    { CMD_SWRESET, 0, 120, NULL },
    { 0xFEu, 0, 0, NULL },
    { 0xEFu, 0, 0, NULL },
    { 0xEBu, 1, 0, d_eb },
    { 0x84u, 1, 0, d_84 },
    { 0x85u, 1, 0, d_85 },
    { 0x86u, 1, 0, d_86 },
    { 0x87u, 1, 0, d_87 },
    { 0x88u, 1, 0, d_88 },
    { 0x89u, 1, 0, d_89 },
    { 0x8Au, 1, 0, d_8a },
    { 0x8Bu, 1, 0, d_8b },
    { 0x8Cu, 1, 0, d_8c },
    { 0x8Du, 1, 0, d_8d },
    { 0x8Eu, 1, 0, d_8e },
    { 0x8Fu, 1, 0, d_8f },
    { 0xB6u, 2, 0, d_b6 },
    { CMD_MADCTL, 1, 0, d_madctl },
    { CMD_COLMOD, 1, 0, d_colmod },
    { 0x90u, 4, 0, d_90 },
    { 0xBDu, 1, 0, d_bd },
    { 0xBCu, 1, 0, d_bc },
    { 0xFFu, 3, 0, d_ff },
    { 0xC3u, 1, 0, d_c3 },
    { 0xC4u, 1, 0, d_c4 },
    { 0xC9u, 1, 0, d_c9 },
    { 0xBEu, 1, 0, d_be },
    { 0xE1u, 2, 0, d_e1 },
    { 0xDFu, 3, 0, d_df },
    { 0xF0u, 6, 0, d_f0 },
    { 0xF1u, 6, 0, d_f1 },
    { 0xF2u, 6, 0, d_f2 },
    { 0xF3u, 6, 0, d_f3 },
    { 0xEDu, 2, 0, d_ed },
    { 0xAEu, 1, 0, d_ae },
    { 0xCDu, 1, 0, d_cd },
    { 0x70u, 9, 0, d_70 },
    { 0xE8u, 1, 0, d_e8 },
    { 0x62u, 12, 0, d_62 },
    { 0x63u, 12, 0, d_63 },
    { 0x64u, 7, 0, d_64 },
    { 0x66u, 10, 0, d_66 },
    { 0x67u, 10, 0, d_67 },
    { 0x74u, 7, 0, d_74 },
    { 0x98u, 2, 0, d_98 },
    { CMD_INVON, 0, 0, NULL },
    { CMD_SLPOUT, 0, 120, NULL },
};
/* clang-format on */

const panel_chip_t panel_chip = {
    .steps      = init_steps,
    .step_count = sizeof( init_steps ) / sizeof( init_steps[0] ),
    .max_spi_hz = 0u,
};
