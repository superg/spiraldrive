#ifndef SPIRALDRIVE_C4_HANDLER_H
#define SPIRALDRIVE_C4_HANDLER_H

#include "firmware_memory_map.h"
#include "wobble.h"



typedef enum
{
    SPIRALDRIVE_OPERATION_SEEK = 1,
    /* after draining a full stopped buffer, report CHECK CONDITION once; the next READ starts a new stream */
    SPIRALDRIVE_OPERATION_READ = 2,
    /* returns after the TOC is rebuilt, GOOD without data or CHECK CONDITION when the HD session is absent */
    SPIRALDRIVE_OPERATION_DREAMCAST = 3,
    /* moves to the earliest readable point, the first lead-in pits or the ATIP address 45 s before the lead-in */
    SPIRALDRIVE_OPERATION_REWIND = 4,
    /* READ of the Q packet and wobble envelope of each frame, on its own stream */
    SPIRALDRIVE_OPERATION_Q_WOBBLE = 5
} SpiralDriveOperation;

typedef struct
{
    u8 operation_code;
    u8 operation;
    /* READ and Q_WOBBLE stall timeout; ignored by SEEK, zero for DREAMCAST and REWIND */
    u16 timeout_ms;
    /* raw controller displacement in -32767..32767 for SEEK, positive frame count for READ and Q_WOBBLE, 1 to enable or 0 to disable for DREAMCAST, zero for REWIND */
    s32 value;
    u32 reserved;
} SpiralDriveCDB;

#define SPIRALDRIVE_C4_STREAM_MARKER 0x04

#define SPIRALDRIVE_C4_DATA_SIZE 2352
#define SPIRALDRIVE_C4_C2_SIZE 294
#define SPIRALDRIVE_C4_SUB_SIZE 96
#define SPIRALDRIVE_C4_SUBQ_SIZE 12
#define SPIRALDRIVE_C4_WBL_SIZE SPIRALDRIVE_WOBBLE_SLOTS
#define SPIRALDRIVE_C4_FRAME_SIZE (SPIRALDRIVE_C4_DATA_SIZE + SPIRALDRIVE_C4_C2_SIZE + SPIRALDRIVE_C4_SUB_SIZE)
#define SPIRALDRIVE_C4_Q_WOBBLE_FRAME_SIZE (SPIRALDRIVE_C4_SUBQ_SIZE + SPIRALDRIVE_C4_WBL_SIZE)

/* the CPU reaches controller buffer address A at RAM A + 0x100000, like the stock CD-TEXT pack addressing at RAM:fd781e */
#define SPIRALDRIVE_CONTROLLER_BUFFER_CPU_OFFSET 0x100000ul

/* READ repeats this layout for each captured frame, without a header or padding */
typedef struct
{
    u8 main_data[SPIRALDRIVE_C4_DATA_SIZE];
    u8 c2[SPIRALDRIVE_C4_C2_SIZE];
    /* an unavailable SUB is zero-filled; invalid or repeated records are retained */
    /* from a loss of subcode sync to the restart of the capture every SUB is zero-filled, and the four warm-up frames of a restart are blank, */
    /* zero main data with every C2 bit set */
    u8 sub[SPIRALDRIVE_C4_SUB_SIZE];
} SpiralDriveReadFrame;

/* Q_WOBBLE repeats this layout for each captured frame, without a header or padding */
typedef struct
{
    /* unchanged 12-byte Q packet including CRC, excluding the four trailing slot bytes */
    /* the last completed Q slot observed at capture time; an unavailable SUBQ is zero-filled, invalid or repeated records are retained */
    u8 subq[SPIRALDRIVE_C4_SUBQ_SIZE];
    /* wobble envelope in real time, slot N covers the Nth 24th of the time from the previous frame event to this one, */
    /* each byte is the mean distance of the wobble carrier from mid-scale, 0 without carrier up to 128 */
    u8 wbl[SPIRALDRIVE_C4_WBL_SIZE];
} SpiralDriveQWobbleFrame;

void handle_scsi_opcode_c4(void) reentrant;
void call_stock_no_sense(void);
void call_stock_yield0(void);
/* stock integer square root */
u16 call_stock_square_root(u32 value);
/* magnitude is 1..32767; inward selects inward (1) or outward (0); returns 1 when the home sensor stopped an inward move */
u8 spiraldrive_move_pickup(u16 magnitude, u8 inward) reentrant;

#endif
