#include "wobble.h"



/* the handler rejects Q_WOBBLE on this drive, so no stream samples the wobble */
void start_wobble_capture(void) reentrant {}


void sample_wobble(void) reentrant {}


void close_wobble_frame(void) reentrant {}


void stop_wobble_capture(void) reentrant {}
