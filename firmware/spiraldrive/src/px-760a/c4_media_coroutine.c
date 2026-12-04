#include "c4_media_coroutine.h"
#include "c4_acquisition.h"
#include "c4_handler.h"
#include "c4_sense.h"
#include "firmware_memory_map.h"
#include "firmware_timing.h"
#include "raw_sector_range.h"



void call_select_operating_code_for_position(u32 position);
void call_restore_controller_d6(void);
void call_controller_power_up(void);
u8 call_initialize_controller_operating_state(void);
void call_stop_and_home_pickup(void);
void call_move_stock_scaled_radial(u8 inward, u16 magnitude);
u8 call_acquire_q_packet(void);
u8 call_acquire_disc_read_position(void);


void initialize_c4_speed(void) reentrant
{
    firmware_operating_code_selection = 1;
    call_stock_initialize_raw_read_speed();
    /* the sled steps of REWIND lose the servo lock at the CAV codes above 8x on the 5224, so only capture follows the host speed past it */
    if(firmware_raw_read_state != 3 && firmware_operating_code_limit > 8)
        firmware_operating_code_limit = 8;
    /* the wobble envelope decodes with ten times the errors at 8x on the 5224, so a Q_WOBBLE stream captures at 4x */
    if(firmware_raw_read_state == 3 && spiraldrive_stream_wobble != 0 && firmware_operating_code_limit > 4)
        firmware_operating_code_limit = 4;
    firmware_operating_code_candidate = firmware_operating_code_limit;
    firmware_raw_read_speed_limit = firmware_operating_code_limit;
    firmware_read_operating_code_override = 0;
    /* the ATIP operating mode of recordable media selects from this value and ignores the ceiling above */
    if(firmware_media_mode != 0)
        firmware_operating_code_selection = 4;
}


/* report why startup failed, unless a stock helper already left its sense */
static u8 fail_wake(u8 sense_key, u16 sense_code) reentrant
{
    if(firmware_sense_key == 0)
        call_stock_set_sense(sense_key, sense_code);
    return 0;
}


/* return 1 on success or 0 with the sense explaining why startup failed */
static u8 wake_controller(u8 restart, u8 home) reentrant
{
    if(restart == 0 && firmware_controller_channel1_value != 0 && firmware_controller_channel2_value != 0)
        return 1;

    /* only use the warm wake-up path, the stock wake-up drops the media mode while a cold start is pending */
    if((firmware_drive_control_flags & 0x0020) != 0)
        return fail_wake(SPIRALDRIVE_SENSE_NOT_READY, SPIRALDRIVE_ASC_INITIALIZATION_REQUIRED);
    if(home != 0)
    {
        /* forward play after a capture can leave the pickup past the end of the groove, so stop and home like stock first */
        /* a stop taken over while it brakes starts again, because its state 2 restores the operating code from a register */
        if(firmware_drive_control_state == 2 || firmware_drive_control_state == 3)
            firmware_drive_control_state = 1;
        firmware_operating_code_transition_flags &= 0xfd;
        call_stop_and_home_pickup();
        spiraldrive_pickup_homed = 1;
    }
    /* the stock spin-down powers the controller blocks down, and its wake-up powers them up before the servo */
    if(firmware_controller_channel1_value == 0 || firmware_controller_channel2_value == 0)
        call_controller_power_up();
    firmware_p0_4 = 1;
    firmware_p0_5 = 0;
    call_restore_controller_d6();
    if(call_initialize_controller_operating_state() == 0)
        return fail_wake(SPIRALDRIVE_SENSE_HARDWARE_ERROR, SPIRALDRIVE_ASC_INTERNAL_TARGET_FAILURE);
    /* native wake-up restores controller profiles before C4 applies its retained ceiling */
    initialize_c4_speed();
    return 1;
}


/* nothing holds the pickup once capture stops, so the stock stop follows 10 s of forward play, in the 2 ms units of RAM:009ec2 */
#define SPIRALDRIVE_IDLE_STOP_COUNTDOWN 5000


static u8 idle_capture(void) reentrant
{
    /* bit 3 serves the eight-channel and the command 0E measurement */
    firmware_eight_channel_capture_flags &= 0xf7;
    /* retain the normal servo controls after DMA stops, without discarding queued frames */
    /* reuse stock state-3 speed selection and its timer, without its position acquisition worker */
    firmware_media_state = 3;
    firmware_media_idle_countdown = SPIRALDRIVE_IDLE_STOP_COUNTDOWN;
    firmware_media_idle_speed_countdown = 10;
    while(firmware_media_state == 3 && firmware_acquisition_cancel_requested == 0)
    {
        if(firmware_read_command_active == 0)
        {
            firmware_acquisition_in_progress = 1;
            call_acq_select_operating_code();
            if(firmware_controller_operating_mode == 0)
                call_position_select_operating_code(1);
            else
                call_select_operating_code_for_position(firmware_operating_code_reference_position);
            firmware_acquisition_in_progress = 0;
            if(firmware_media_state == 3 && firmware_acquisition_cancel_requested == 0 && firmware_media_idle_inhibited == 0 && (s32)firmware_media_idle_countdown < 0)
            {
                /* use the stock idle shutdown with the flag that prevents homing, which stock state 3 does not set */
                firmware_media_state = 0;
                firmware_activity_indicator = firmware_activity_indicator_mode >= 2 ? 1 : 2;
                firmware_operating_code_transition_flags |= 2;
                spiraldrive_idle_stopped = 1;
                return 1;
            }
        }
        call_acq_yield1();
    }
    return 0;
}


/* stock recognition acquires this ATIP address, 45 s before the lead-in and ahead of the power calibration area */
#define SPIRALDRIVE_ATIP_START_FRAMES 3375
/* Q packet wait after a sled step in the 100 ms units of RAM:00a706, where stock waits 6 s */
#define SPIRALDRIVE_Q_PROBE_COUNTDOWN 5
/* the stock wait of pressed media */
#define SPIRALDRIVE_Q_SETTLE_COUNTDOWN 0x3c
/* a step that keeps tracking delivered Q within 6 ms at 4x and 8x on the 5224, and one that has to lock again took 30 to 250 ms, */
/* so a packet later than 8 ms plus a packet period is late */
#define SPIRALDRIVE_Q_LATE_TICKS ((8000 + 16000 / firmware_operating_code) / FIRMWARE_TIMER_TICK_US)


/* run one positioning request on the media task, where the stock moves and packet waits yield */
void spiraldrive_run_position_coroutine1(void) reentrant
{
    spiraldrive_position_result = 0;
    if(spiraldrive_position_request == SPIRALDRIVE_POSITION_ATIP)
    {
        /* the ATIP operating mode addresses the groove without recorded Q, at 4x from selection value 4 */
        firmware_operating_code_selection = 4;
        call_acq_set_operating_enable(1);
        firmware_acquisition_target = firmware_atip_lead_in_start - SPIRALDRIVE_ATIP_START_FRAMES;
        spiraldrive_position_result = call_acquire_disc_read_position();
    }
    else if(spiraldrive_position_request == SPIRALDRIVE_POSITION_RESTART || spiraldrive_position_request == SPIRALDRIVE_POSITION_HOME)
    {
        wake_controller(1, spiraldrive_position_request == SPIRALDRIVE_POSITION_HOME);
        /* the wake-up restarts at 4x, so return to the movement speed like the start of a movement command */
        call_acq_select_operating_code();
        call_position_select_operating_code(1);
    }
    else
    {
        /* the stock scaled radial move steps the sled instead of jumping */
        if(spiraldrive_position_request == SPIRALDRIVE_POSITION_PUSH || spiraldrive_position_request == SPIRALDRIVE_POSITION_PUSH_Q)
            call_move_stock_scaled_radial(spiraldrive_position_inward, spiraldrive_position_magnitude);
        else if(spiraldrive_position_request == SPIRALDRIVE_POSITION_STEP_Q)
        {
            /* a sled step of a few tracks leaves the lens on its track, so the fine step is a counted jump, */
            /* whose failure at the first tracks the packet wait reports */
            u8 sense_key = firmware_sense_key;

            spiraldrive_move_pickup(spiraldrive_position_magnitude, spiraldrive_position_inward);
            if(sense_key == 0 && firmware_sense_key != 0)
                call_stock_no_sense();
        }
        if(spiraldrive_position_request != SPIRALDRIVE_POSITION_PUSH)
        {
            firmware_acquisition_position_matched = 0;
            firmware_acquisition_packet_countdown = spiraldrive_position_request == SPIRALDRIVE_POSITION_Q ? SPIRALDRIVE_Q_SETTLE_COUNTDOWN : SPIRALDRIVE_Q_PROBE_COUNTDOWN;
            spiraldrive_position_q_tick = firmware_timer_ticks;
            spiraldrive_position_result = call_acquire_q_packet();
            /* the tick byte wraps after 512 ms, which the 100 ms countdown covers */
            if(spiraldrive_position_result != 0
                && ((u8)(firmware_timer_ticks - spiraldrive_position_q_tick) > SPIRALDRIVE_Q_LATE_TICKS || firmware_acquisition_packet_countdown + 2 <= SPIRALDRIVE_Q_PROBE_COUNTDOWN))
                spiraldrive_position_result = SPIRALDRIVE_POSITION_LATE_Q;
        }
    }
    /* the stock move leaves the post-move state and step-scale sampling for a stock acquisition that C4 does not run, */
    /* C4 tracking runs in drive-control state 1 */
    firmware_drive_control_state = 1;
    firmware_radial_move_pending = 0;
    /* the C4 idle loop had switched to state 3, which C4 leaves to the stock media loop and its position acquisition */
    firmware_media_state = 2;
    firmware_acquisition_in_progress = 0;
    spiraldrive_run_c4_media_coroutine1();
}


/* custom C4 state-2 route of the stock media task, whose CD loop at RAM:e617f1 the entry stub continues with */
/* the stub returns other states to the unchanged stock loop and keeps C4 position requests out of its state-2 worker */
void spiraldrive_run_c4_media_coroutine1(void) reentrant
{
    u8 previous_state = 0xff;

    spiraldrive_idle_stopped = 0;
    firmware_acquisition_distance_retry_count = 0;
    firmware_controller_calibration_flags &= 0xdf;
    if(firmware_startup_status != 0)
        firmware_media_capture_flags |= 4;

    if(wake_controller(0, 1) == 0)
    {
        firmware_raw_read_state = 0;
        firmware_acquisition_cancel_requested = 1;
        firmware_acquisition_in_progress = 0;
        firmware_operating_code_transition_flags |= 2;
        firmware_media_state = 0;
        return;
    }

    for(;;)
    {
        u8 state;

        if(firmware_media_state == 2 && firmware_raw_read_state == 0)
        {
            /* finish SEEK speed preparation on the task that runs native settling waits */
            if(firmware_acquisition_in_progress != 0 && firmware_acquisition_cancel_requested == 0)
            {
                call_acq_select_operating_code();
                call_position_select_operating_code(1);
                firmware_acquisition_in_progress = 0;
            }
            if(firmware_media_state == 2 && firmware_acquisition_cancel_requested == 0)
                if(idle_capture() != 0)
                    return;
        }
        firmware_operating_code_transition_flags &= 0xfe;
        state = firmware_media_state;
        if(previous_state != 2 || state != 2)
            firmware_acquisition_distance_retry_count = 0;
        previous_state = state;

        if(state != 2 || firmware_raw_read_state != 3 || (firmware_raw_read_options & 4) == 0)
        {
            /* end C4 acquisition on a state change so the C4 range path sees stopped capture and fails before a later stock state-2 iteration can move the pickup */
            firmware_raw_read_state = 0;
            firmware_raw_read_options &= (u8)~SPIRALDRIVE_C4_STREAM_MARKER;
            return;
        }

        firmware_controller_calibration_flags |= 0x20;
        spiraldrive_process_c4_acquisition();
        /* the end of stock media state 2, inline in this firmware */
        firmware_controller_mode_flags &= 0xffdf;
        firmware_controller_runtime_flags &= 0xfeff;
        firmware_controller_calibration_flags &= 0xdf;
        firmware_media_capture_flags |= 4;

        if(firmware_media_state == 2 && (firmware_raw_read_state == 0 || (firmware_raw_queue_control == 4 && firmware_raw_read_state == 3)))
            if(idle_capture() != 0)
                return;
    }
}
