#ifndef SPIRALDRIVE_C4_MEDIA_COROUTINE_H
#define SPIRALDRIVE_C4_MEDIA_COROUTINE_H

#include "firmware_memory_map.h"



/* entry stub for the coroutine-1 stack initialized by the stock helper */
void spiraldrive_c4_media_coroutine1_entry(void);
/* what the positioning entry does with spiraldrive_position_inward and spiraldrive_position_magnitude */
typedef enum
{
    /* step the sled */
    SPIRALDRIVE_POSITION_PUSH = 0,
    /* step the sled, then wait for a Q packet */
    SPIRALDRIVE_POSITION_PUSH_Q = 1,
    /* move to the ATIP address before the lead-in, without a step */
    SPIRALDRIVE_POSITION_ATIP = 2,
    /* wait for a Q packet, without a step */
    SPIRALDRIVE_POSITION_Q = 3,
    /* restart the servo like the warm wake-up, without a step */
    SPIRALDRIVE_POSITION_RESTART = 4,
    /* stop, home the pickup and restart the servo there */
    SPIRALDRIVE_POSITION_HOME = 5
} SpiralDrivePositionRequest;

/* result of a Q packet wait whose packet came late, as it does where tracking has to lock again after the step */
#define SPIRALDRIVE_POSITION_LATE_Q 2
/* result of an inward step whose position packet shows no earlier lead-in time than the step before */
#define SPIRALDRIVE_POSITION_STALLED_Q 3

/* entry stub for the positioning request in spiraldrive_position_request, which clears the acquisition flag when done */
void spiraldrive_position_coroutine1_entry(void);

void spiraldrive_run_c4_media_coroutine1(void) reentrant;
void spiraldrive_run_position_coroutine1(void) reentrant;
void initialize_c4_speed(void) reentrant;
/* stock end of media state 2, which finalizes the command 0E measurement capture and clears the capture flags */
void call_finalize_media_state2(void);

#endif
