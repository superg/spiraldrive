#ifndef FIRMWARE_TIMING_H
#define FIRMWARE_TIMING_H

/* measured Timer0 tick period in microseconds, the tick byte RAM:00e924 advances about 495 times per second */
#define FIRMWARE_TIMER_TICK_US 2000
/* the stock tick handler at RAM:ea1a93 reloads Timer0 with this value */
#define FIRMWARE_TIMER0_RELOAD 0xe3c2
#define FIRMWARE_TIMER0_TICK_COUNTS (0xffff - FIRMWARE_TIMER0_RELOAD + 1)

#endif
