#ifndef SPIRALDRIVE_DREAMCAST_H
#define SPIRALDRIVE_DREAMCAST_H

#include "firmware_memory_map.h"



/* rebuilds the TOC through stock disc recognition, enable adds the GD-ROM HD area as session 2 */
void spiraldrive_run_dreamcast(u8 enable) reentrant;
/* loads the saved CD radial model if the HD model is active */
void spiraldrive_restore_cd_radial_model(void);

#endif
