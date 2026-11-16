#ifndef WOBBLE_H
#define WOBBLE_H

#include "firmware_memory_map.h"



/* wobble envelope samples per frame, slot N covers the Nth 24th of the time between two frame events */
#define SPIRALDRIVE_WOBBLE_SLOTS 24

/* controller buffer unused by stock read, recognition and C4 capture, one record of envelope slots per raw ring slot */
#define SPIRALDRIVE_WOBBLE_RING 0x1e0000ul

/* select the wobble monitor, start the sampler and restart the frame clock */
void start_wobble_capture(void) reentrant;
/* acquisition loop: measure the envelope and store it in the slots of the open frame that have elapsed */
void sample_wobble(void) reentrant;
/* frame event: complete the record of the frame being queued and stamp the start of the next one */
void close_wobble_frame(void) reentrant;
/* stop the sampler and restore the stock monitor selection */
void stop_wobble_capture(void) reentrant;

/* stock ABI takes the register in the high byte and its value in the low byte of WR6 */
void call_write_controller_parameter(u16 parameter_and_value);
void call_restore_controller_monitor(void);

#endif
