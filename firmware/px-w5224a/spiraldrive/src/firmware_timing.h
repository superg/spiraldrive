#ifndef FIRMWARE_TIMING_H
#define FIRMWARE_TIMING_H

/* measured Timer0 tick period in microseconds */
#define FIRMWARE_TIMER_TICK_US 1000
/* the stock tick handler at RAM:fd12af reloads Timer0 with this value */
#define FIRMWARE_TIMER0_RELOAD 0xf8e6
#define FIRMWARE_TIMER0_TICK_COUNTS (0xffff - FIRMWARE_TIMER0_RELOAD + 1)

#endif
