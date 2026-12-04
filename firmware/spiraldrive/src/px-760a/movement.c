#include "c4_handler.h"
#include "c4_sense.h"
#include "firmware_memory_map.h"



void call_move_stock_set_channel(u8 channel, u8 value);
/* stock MovePickupByDistanceInChunks RAM:e72675, which jumps at most 100 tracks at a time on CD like every stock caller */
/* of the jump routine, and resets the cached jump setup after a failed jump */
void call_move_stock_jump_in_chunks(u8 inward, u16 magnitude);


/* failed jumps leave this cached jump class, which a successful jump replaces with 0 to 2 */
#define MOVE_CACHED_CLASS_INVALID 3


/* one controller movement through the stock jump routine, which on this firmware yields in the calling task like every stock routine */
u8 spiraldrive_move_pickup(u16 magnitude, u8 inward) reentrant
{
    /* a stopped controller can report immediate completion without moving the pickup */
    if(firmware_controller_channel1_value == 0 || firmware_controller_channel2_value == 0)
    {
        call_stock_set_sense(SPIRALDRIVE_SENSE_NOT_READY, SPIRALDRIVE_ASC_INITIALIZATION_REQUIRED);
        return 0;
    }

    /* apply the saved tracking configuration before issuing the movement */
    call_move_stock_set_channel(1, firmware_controller_channel1_value);
    firmware_move_cached_class = MOVE_CACHED_CLASS_INVALID;
    call_move_stock_jump_in_chunks(inward, magnitude);
    if(firmware_move_cached_class == MOVE_CACHED_CLASS_INVALID)
        call_stock_set_sense(SPIRALDRIVE_SENSE_HARDWARE_ERROR, SPIRALDRIVE_ASC_NO_SEEK_COMPLETE);
    return 0;
}
