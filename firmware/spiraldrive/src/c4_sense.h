#ifndef SPIRALDRIVE_C4_SENSE_H
#define SPIRALDRIVE_C4_SENSE_H

#include "firmware_memory_map.h"



#define SPIRALDRIVE_SENSE_NOT_READY 0x02
#define SPIRALDRIVE_SENSE_MEDIUM_ERROR 0x03
#define SPIRALDRIVE_SENSE_HARDWARE_ERROR 0x04
#define SPIRALDRIVE_SENSE_ILLEGAL_REQUEST 0x05
#define SPIRALDRIVE_SENSE_ABORTED_COMMAND 0x0b

/* standard ASC/ASCQ pairs; raw capture failures do not imply damaged media */
#define SPIRALDRIVE_ASC_IO_PROCESS_TERMINATED 0x0006
#define SPIRALDRIVE_ASC_NO_SEEK_COMPLETE 0x0200
#define SPIRALDRIVE_ASC_NOT_READY 0x0400
#define SPIRALDRIVE_ASC_BECOMING_READY 0x0401
#define SPIRALDRIVE_ASC_INITIALIZATION_REQUIRED 0x0402
#define SPIRALDRIVE_ASC_TRACK_FOLLOWING_ERROR 0x0900
#define SPIRALDRIVE_ASC_LOSS_OF_STREAMING 0x1111
#define SPIRALDRIVE_ASC_INVALID_FIELD_IN_CDB 0x2400
#define SPIRALDRIVE_ASC_INSUFFICIENT_TIME 0x2e00
#define SPIRALDRIVE_ASC_INTERNAL_TARGET_FAILURE 0x4400
#define SPIRALDRIVE_ASC_TOC_UNRECOVERED 0x5700

/* stock completion derives CHECK CONDITION from a nonzero sense key */
/* the stock routine clears the information bytes, because C4 has no decoded command LBA, including when a stock helper supplies the sense */
void call_stock_set_sense(u8 sense_key, u16 sense_code);

#endif
