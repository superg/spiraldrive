#include "dreamcast.h"
#include "c4_handler.h"
#include "c4_sense.h"
#include "firmware_timing.h"
#include "raw_sector_range.h"



/* DREAMCAST keeps its state in stock variables: the multisession flag with session boundary 45000 marks the forced second session */
#define SPIRALDRIVE_DREAMCAST_HD_BOUNDARY 45000
/* the command ends before the 50 s command timeout of Redumper, so recognition is cancelled after 36 s and abandoned after 43 s */
#define SPIRALDRIVE_DREAMCAST_CANCEL_TICKS (36000000 / FIRMWARE_TIMER_TICK_US)
#define SPIRALDRIVE_DREAMCAST_LIMIT_TICKS (43000000 / FIRMWARE_TIMER_TICK_US)

/* with the forced second session in the TOC, absolute frames from here to the end of the disc lie on the HD spiral */
#define HD_AREA_START 42000
#define HD_AREA_END 600000
/* the HD spiral of the Sega specification, 31.5 mm at absolute frame 45000 and 58.0 mm at frame 549300, as the radius squared in square micrometers, */
/* which 20 sled moves of the PX-755A between frames 45000 and 475000 match within 0.2 mm */
#define HD_RADIUS_SQUARED_AT_ZERO 780613000
#define HD_RADIUS_SQUARED_PER_SECOND 352729
/* stock radial model: radius of absolute frame 0 in micrometers, sled units of 9.375 micrometers and step scale units per micrometer */
#define MODEL_RADIUS_AT_ZERO 25000
#define SLED_UNITS_PER_8_MICROMETERS 75
#define STEP_SCALE_PER_MICROMETER 6991
/* a counted jump of up to 100 tracks covers 15.5 frames per track at 31.9 mm and 26.2 at 53.0 mm, which is 0.965 m/s */
#define HD_FRAMES_PER_REVOLUTION_X100(radius) ((u32)(radius) * 48833 / 1000000)
#define MINUTE_FRAMES 4500
/* the stock outer-disc probe ends with this limit at the end of the HD area, where reads at 24x stall for seconds, and 8x reads the whole area */
#define HD_READ_SPEED_LIMIT 8


/* the read control task runs stock disc recognition */
void call_start_recognition(void);


/* 1 while the forced second session is in the TOC, which also keeps the stock position decoder (RAM:ed76b7) from taking absolute times */
/* from 95:00:00 as negative inside 42.5 mm, where the estimate lies after an inward sled move from the end of the HD area that stopped short */
u8 spiraldrive_hd_session(void) reentrant
{
    return (firmware_toc_disc_status & 4) != 0 && firmware_next_session_boundary == SPIRALDRIVE_DREAMCAST_HD_BOUNDARY;
}


static u8 hd_frame(u32 frame) reentrant
{
    return spiraldrive_hd_session() != 0 && frame >= HD_AREA_START && frame < HD_AREA_END;
}


/* micrometers */
static u16 hd_radius(u32 frame) reentrant
{
    return call_stock_square_root(HD_RADIUS_SQUARED_AT_ZERO + HD_RADIUS_SQUARED_PER_SECOND * (frame / 75));
}


/* stock track number of an absolute frame (RAM:ea1247) for the HD area, 0xffffffff where the stock model applies, */
/* in tracks of the stock sled scale, so a sled move covers the true distance within the HD area and between the areas */
u32 spiraldrive_hd_track_number(u32 frame) reentrant
{
    if(hd_frame(frame) == 0)
        return 0xffffffff;
    return (u32)(hd_radius(frame) - MODEL_RADIUS_AT_ZERO) * STEP_SCALE_PER_MICROMETER / firmware_radial_step_scale;
}


/* stock frames per revolution times 100 at an absolute frame (RAM:ea1107) for the HD area, 0 where the stock model applies */
u16 spiraldrive_hd_frames_per_revolution(u32 frame) reentrant
{
    if(hd_frame(frame) == 0)
        return 0;
    return (u16)HD_FRAMES_PER_REVOLUTION_X100(hd_radius(frame));
}


/* a C4 DREAMCAST enable in progress forces a second session whose program area starts at absolute frame 45000, which the stock */
/* next-session code acquires, and loads the HD radii into the stock estimates, which the stock home travels by */
u8 spiraldrive_force_hd_session(void) reentrant
{
    u8 minute;

    if(firmware_read_command_active == 0 || firmware_command_buffer[0] != 0xc4 || firmware_command_buffer[1] != SPIRALDRIVE_OPERATION_DREAMCAST || firmware_command_buffer[7] != 1)
        return 0;
    for(minute = HD_AREA_START / MINUTE_FRAMES; (u32)minute * MINUTE_FRAMES < HD_AREA_END; ++minute)
        firmware_radial_estimates[minute] = (u16)((u32)hd_radius((u32)minute * MINUTE_FRAMES) * 8 / SLED_UNITS_PER_8_MICROMETERS);
    firmware_next_session_boundary = SPIRALDRIVE_DREAMCAST_HD_BOUNDARY;
    return 1;
}


/* stock recognition probes the read speed at the end of a long disc, which spins the disc up to 40x, so the HD session takes its limit */
/* without the probe, returns 1 when it did */
u8 spiraldrive_limit_hd_read_speed(void) reentrant
{
    if(spiraldrive_hd_session() == 0 || firmware_full_toc_session_count != 2)
        return 0;
    spiraldrive_sd_read_speed_limit = firmware_disc_read_speed_limit;
    if(firmware_disc_read_speed_limit > HD_READ_SPEED_LIMIT)
        firmware_disc_read_speed_limit = HD_READ_SPEED_LIMIT;
    return 1;
}


void spiraldrive_run_dreamcast(u8 enable) reentrant
{
    u8 last_tick = firmware_timer_ticks;
    u32 elapsed = 0;

    /* recognition starts with the read speed limit of the disc, which it keeps from the disc load on */
    if(spiraldrive_hd_session() != 0 && spiraldrive_sd_read_speed_limit != 0)
        firmware_disc_read_speed_limit = spiraldrive_sd_read_speed_limit;
    spiraldrive_sd_read_speed_limit = 0;
    firmware_read_command_active = 1;
    firmware_acquisition_cancel_requested = 0;
    call_raw_range_reset_queue();
    call_raw_range_initialize_coroutine2(FIRMWARE_IDLE_COROUTINE2_ENTRY);
    /* stock recognition holds this byte at 3 while it runs and leaves 0 or an even failure phase, its session hook reads this CDB */
    firmware_raw_producer_error = 3;
    call_start_recognition();
    while(firmware_raw_producer_error == 3 && elapsed < SPIRALDRIVE_DREAMCAST_LIMIT_TICKS)
    {
        u8 now_tick = firmware_timer_ticks;

        elapsed += (u8)(now_tick - last_tick);
        last_tick = now_tick;
        /* stock gives a session boundary of pressed media up after the first recovery of its acquisition (RAM:eb16fc), and about one move */
        /* in eight at the HD area start stalls for 3 s and ends in that recovery, so the flag of that acquisition is held clear */
        if(enable != 0)
            firmware_session_boundary_acquisition = 0;
        if(elapsed >= SPIRALDRIVE_DREAMCAST_CANCEL_TICKS)
        {
            /* the stock session search clears the request on entry and waits out this countdown, so both are held */
            firmware_acquisition_cancel_requested = 1;
            firmware_recognition_seconds_countdown = 0;
        }
        call_stock_yield0();
    }
    firmware_read_command_active = 0;

    if(firmware_raw_producer_error == 0 && (enable == 0 || (spiraldrive_hd_session() != 0 && firmware_full_toc_session_count == 2)))
        return;
    /* without the boundary every frame follows the stock model */
    firmware_next_session_boundary = 0;
    /* recognition that has not ended by the limit still holds its running phase */
    if(firmware_raw_producer_error == 3)
        call_stock_set_sense(SPIRALDRIVE_SENSE_ABORTED_COMMAND, SPIRALDRIVE_ASC_INSUFFICIENT_TIME);
    else if(elapsed >= SPIRALDRIVE_DREAMCAST_CANCEL_TICKS)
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
