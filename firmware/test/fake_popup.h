/* A fake popup, and the dial repaint that follows one, for tests of the gauge:
 * they record what would be on the screen. */
#ifndef FAKE_POPUP_H
#define FAKE_POPUP_H

#include <stdint.h>

#include "lib/ui/dial.h"
#include "lib/ui/popup.h"

extern const char * popup_text; /* NULL while no popup is up */
extern unsigned popup_shows;
extern unsigned popup_redraws; /* drawn again over a page just opened */
extern uint16_t popup_face;
extern unsigned dial_repaints;

#endif /* FAKE_POPUP_H */
