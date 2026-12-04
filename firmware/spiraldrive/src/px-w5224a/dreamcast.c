#include "dreamcast.h"
#include "c4_handler.h"
#include "c4_sense.h"
#include "firmware_timing.h"
#include "raw_sector_range.h"



#define SPIRALDRIVE_DREAMCAST_HD_BOUNDARY 45000
#define SPIRALDRIVE_DREAMCAST_ATTEMPTS 3
#define SPIRALDRIVE_DREAMCAST_READY_TICKS (5000000 / FIRMWARE_TIMER_TICK_US)
/* the command ends before the 50 s command timeout of Redumper because an aborted command leaves the drive not ready, */
/* so a further attempt starts within the first 22 s, recognition is cancelled after 36 s and abandoned after 43 s, */
/* a cancelled acquisition can take 7 s to return from its recovery */
#define SPIRALDRIVE_DREAMCAST_RETRY_TICKS (22000000 / FIRMWARE_TIMER_TICK_US)
#define SPIRALDRIVE_DREAMCAST_CANCEL_TICKS (36000000 / FIRMWARE_TIMER_TICK_US)
#define SPIRALDRIVE_DREAMCAST_LIMIT_TICKS (43000000 / FIRMWARE_TIMER_TICK_US)


void spiraldrive_run_dreamcast(u8 enable) reentrant
{
    u8 last_tick = firmware_timer_ticks;
    u8 model_flags = firmware_radial_model_flags;
    u8 speed_limit = firmware_disc_read_speed_limit;
    u8 probe_flags = firmware_read_speed_probe_flags;
    u32 elapsed = 0;
    u32 start;
    u8 attempt = 0;
    u8 started;
    u8 failed;

    /* the stock outer-disc speed probe would seek to the end of the HD area and a failed probe limits the read speed, */
    /* the flag that skips it also caps the speed limit from calibration, so the limit is put back afterwards */
    if(enable != 0)
        firmware_radial_model_flags |= 4;
    for(;;)
    {
        firmware_read_command_active = 1;
        firmware_acquisition_cancel_requested = 0;
        spiraldrive_restore_cd_radial_model();
        call_raw_range_reset_queue();
        call_raw_range_initialize_coroutine2(FIRMWARE_IDLE_COROUTINE2_ENTRY);
        /* with this stock flag the read-control coroutine publishes readiness without the medium changed unit attention */
        firmware_host_completion_flags |= 8;
        /* the stock recognition state restarts the media scheduler itself, its session hook reads this CDB */
        call_raw_range_initialize_coroutine1(FIRMWARE_DRIVE_STATE_COROUTINE1_ENTRY);
        started = 0;
        for(;;)
        {
            u8 now_tick = firmware_timer_ticks;

            elapsed += (u8)(now_tick - last_tick);
            last_tick = now_tick;
            /* stock recognition holds this byte at 3 while it runs and leaves 0 or an even failure phase, the session hook uses 1 */
            if(firmware_raw_producer_error == 3 || firmware_raw_producer_error == 1)
                started = 1;
            else if(started != 0)
                break;
            if(elapsed >= SPIRALDRIVE_DREAMCAST_LIMIT_TICKS)
                break;
            if(elapsed >= SPIRALDRIVE_DREAMCAST_CANCEL_TICKS)
            {
                /* the stock session search clears the request on entry and waits out this countdown, so both are held */
                firmware_acquisition_cancel_requested = 1;
                firmware_recognition_seconds_countdown = 0;
            }
            call_stock_yield0();
        }

        /* an unreadable disc ends in the stock failure state */
        failed = started == 0 || firmware_raw_producer_error != 0;
        if(failed != 0 || enable == 0)
            break;
        if((firmware_toc_disc_status & 4) != 0 && firmware_next_session_boundary == SPIRALDRIVE_DREAMCAST_HD_BOUNDARY && firmware_full_toc_session_count == 2)
            break;
        /* without the boundary the next pickup move returns to the SD area and stock behavior */
        firmware_next_session_boundary = 0;
        failed = 1;
        if(++attempt == SPIRALDRIVE_DREAMCAST_ATTEMPTS || elapsed >= SPIRALDRIVE_DREAMCAST_RETRY_TICKS)
            break;
    }

    if(enable != 0)
    {
        firmware_radial_model_flags = model_flags;
        firmware_disc_read_speed_limit = speed_limit;
        firmware_read_speed_probe_flags = probe_flags;
    }
    firmware_read_command_active = 0;
    if(started != 0 && firmware_raw_producer_error == 0)
    {
        /* the read-control coroutine publishes readiness once this command stops blocking it */
        start = elapsed;
        while((firmware_media_ready_flags & 2) == 0 && elapsed - start < SPIRALDRIVE_DREAMCAST_READY_TICKS)
        {
            u8 now_tick = firmware_timer_ticks;

            elapsed += (u8)(now_tick - last_tick);
            last_tick = now_tick;
            call_stock_yield0();
        }
    }
    else
        /* the coroutine consumes the flag only after a completed recognition */
        firmware_host_completion_flags &= 0xf7;
    if(failed == 0)
        return;
    /* recognition that has not ended by the limit still holds its running phase */
    if(started == 0 || firmware_raw_producer_error == 3 || firmware_raw_producer_error == 1)
    {
        call_stock_set_sense(SPIRALDRIVE_SENSE_ABORTED_COMMAND, SPIRALDRIVE_ASC_INSUFFICIENT_TIME);
        return;
    }
    /* a failed or cancelled recognition leaves no boundary either */
    firmware_next_session_boundary = 0;
    if(elapsed >= SPIRALDRIVE_DREAMCAST_CANCEL_TICKS)
        call_stock_set_sense(SPIRALDRIVE_SENSE_ABORTED_COMMAND, SPIRALDRIVE_ASC_IO_PROCESS_TERMINATED);
    /* recognition completed without the HD session */
    else if(firmware_raw_producer_error == 0)
        call_stock_set_sense(SPIRALDRIVE_SENSE_MEDIUM_ERROR, SPIRALDRIVE_ASC_TOC_UNRECOVERED);
    /* the stock failure phase indexes its native sense */
    else if(firmware_raw_producer_error < sizeof(firmware_raw_read_sense_keys))
        call_stock_set_sense(firmware_raw_read_sense_keys[firmware_raw_producer_error], firmware_raw_read_sense_codes[firmware_raw_producer_error]);
    else
        call_stock_set_sense(SPIRALDRIVE_SENSE_HARDWARE_ERROR, SPIRALDRIVE_ASC_INTERNAL_TARGET_FAILURE);
}
