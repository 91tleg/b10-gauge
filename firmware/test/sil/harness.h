/* The software-in-the-loop harness: the real gauge, push recognizer, ECU
 * glue and SSM1 session talk to a simulated ECU over a fake serial line, in
 * simulated time. Only the edges of the system are faked: the UART bytes, the
 * knob, flash, the display and the text and dial drawing (their text
 * and values are captured, so a test reads what the screen would say). */
#ifndef SIL_HARNESS_H
#define SIL_HARNESS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "app/ecu_io.h"
#include "hal/hal_nvm.h"
#include "hal/hal_status.h"
#include "lib/ecu/ecu.h"
#include "lib/ecu/ssm1/ssm1_params.h"
#include "lib/fmt/fmt.h"
#include "lib/ui/dial.h"
#include "lib/ui/text.h"
#include "test/fake_popup.h"
#include "test/fake_qdec.h"

#define ROM_KEY  ( 0x3671u )
#define NVM_FILE "sil_nvm.bin"

/* The simulated time in milliseconds. */
extern uint32_t now;

/* How the line spoils a byte: it never arrives, or the UART flags it. */
typedef enum
{
    LINE_DROP,
    LINE_ERROR
} line_fault_t;

typedef struct
{
    bool alive;
    bool streaming;
    uint16_t addr;
    uint8_t cmd[4];
    uint8_t cmd_len;
    uint8_t frame[3]; /* the frame going out */
    uint8_t sent;     /* bytes of it already sent */
    uint32_t byte_at;
    uint32_t frame_at;
    bool header_sent; /* a frame with the address went out since the read */
    bool id_pending;  /* ROM ID asked for, sent from the next frame */
    bool id_mode;     /* repeating the ID bytes, no header, until stopped */
    uint8_t offset;   /* added to every value, to change the readings */
    /* Spoils byte fault_pos (0 to 2) of the next fault_count frames. */
    line_fault_t fault;
    uint8_t fault_pos;
    unsigned fault_count;
    unsigned writes;
    uint8_t write_cmd[8][4];
    uint32_t write_at[8];
    uint8_t rom[3]; /* the ROM ID bytes it answers with */
    /* After its first write the ECU may go quiet, as it does while it writes
     * its memory: it still hears commands but sends nothing. */
    bool busy_after_write;
    uint32_t busy_ms;
    bool muted;
    uint32_t mute_end;
    /* An address it never answers, while it answers every other. */
    bool dead_addr_set;
    uint16_t dead_addr;
} sim_t;

extern sim_t sim;

/* Everything the gauge sent, with the time of each byte. */
extern uint8_t tx_log[1024];
extern uint32_t tx_time[1024];
extern size_t tx_count;

/* The order the firmware reached the hardware in, for a test that cares. */
extern const char * trace_log[16];
extern size_t trace_count;
void trace( const char * what );

extern hal_status_t uart_open_result;
extern hal_status_t display_init_result;

/* What the ECU holds at an address. */
uint8_t mem( uint16_t addr );

/* One millisecond of the ECU: the next byte of its stream, when it is due. */
void sim_stream( void );

/* The knob's push switch goes down or up. */
void push( bool level );

typedef struct
{
    char key[HAL_NVM_KEY_MAX];
    uint8_t data[16];
    size_t len;
    bool used;
} nvm_item_t;

extern nvm_item_t nvm_items[6];
extern unsigned nvm_saves; /* writes the firmware asked for, in this run */
extern bool nvm_file_enabled;
extern bool nvm_load_file;
extern bool nvm_file_loaded; /* the file was found and read whole */
extern unsigned nvm_file_writes;

/* Reads the flash file into the table. True only if it was read whole. */
bool nvm_read_file( nvm_item_t * items );

/* What the firmware logged, in order. */
extern const char * log_lines[16];
bool logged( const char * text );

extern unsigned frames_drawn;

/* The text page on screen: the widgets text_init was last given. */
extern text_widget_t * page;

/* What the first frame held when the panel was turned on. */
extern unsigned on_frames;
extern bool on_was_dial;
extern char on_row0[TEXT_MAX + 1u];
extern const dial_cfg_t * on_dial;

/* The dial on screen: what it was given. */
extern const dial_cfg_t * dial_cfg;
extern bool dial_has_value;
extern int32_t dial_value;

/* Runs the firmware and the ECU for one millisecond, or for ms of them. */
void step( void );
void run( unsigned ms );

/* Turns the knob and gives the gauge time to act on it. */
void turn( int32_t clicks );

/* The text of row i of the page on screen, empty if there is none. */
const char * row( size_t i );

/* The profile of the ECU being simulated. */
const ssm1_profile_t * profile( void );

/* What the ECU memory at parameter idx's address decodes to. */
int32_t expected( size_t idx );

/* A fresh simulated ECU of this ROM ID key, powered on. */
void sim_reset( uint16_t key );

/* A first run: nothing stored, so the gauge knows no ECU and opens on the
 * info page. */
void boot_fresh( uint16_t key );

/* A gauge that remembers an ECU profile and a saved page, started against an
 * ECU that may be another one. A run that loads the flash file keeps what the
 * file holds. */
void boot_remembered(
    uint16_t remembered_key,
    uint32_t page_idx,
    uint16_t ecu_key
);

/* A gauge that has been used with this ECU before: its profile and first page
 * are stored, so it opens on that page. */
void boot( uint16_t key );

/* The index of the parameter the gauge is reading, from the last read
 * command it sent for one of the profile's addresses; SIZE_MAX before any. */
size_t reading_page( void );

/* Where the message "tx" first holds this command at or after from. */
size_t find_cmd(
    size_t from,
    uint8_t b0,
    uint8_t b1,
    uint8_t b2
);

#endif /* SIL_HARNESS_H */
