#include "c4_handler.h"
#include "c4_media_coroutine.h"
#include "c4_sense.h"
#include "dreamcast.h"
#include "firmware_memory_map.h"
#include "firmware_timing.h"
#include "raw_capture.h"
#include "raw_sector_range.h"



static u8 wait_for_controller_wake(void) reentrant
{
    u8 last_tick = firmware_timer_ticks;
    u16 elapsed = 0;

    /* SET CD SPEED can return while the native coroutine is still waking the controller */
    while(((firmware_raw_read_options & SPIRALDRIVE_C4_STREAM_MARKER) == 0 || firmware_raw_read_state != 3) && (firmware_media_state == 2 || firmware_media_state == 3)
          && (firmware_controller_channel1_value == 0 || firmware_controller_channel2_value == 0 || firmware_drive_control_state == 6))
    {
        u8 now_tick = firmware_timer_ticks;
        elapsed += (u8)(now_tick - last_tick);
        last_tick = now_tick;
        if(elapsed >= 5000000 / FIRMWARE_TIMER_TICK_US)
            return 0;
        /* preserve the native wake-up stack and its saved controller registers until setup completes */
        call_stock_yield0();
    }
    return 1;
}


/* keep stream identity after GOOD clears the command-in-progress bit by using RAM:000f0b bit 2 */
/* stock raw transfer selectors leave bit 2 unused because their option index starts at bit 3 and the C2 selector uses bit 1 */
static void stop_capture(void) reentrant
{
    if((firmware_raw_read_options & SPIRALDRIVE_C4_STREAM_MARKER) != 0)
    {
        /* finish pending C4 setup or idle speed changes before stopping the stream */
        /* after the idle stop the stock scheduler runs coroutine 1, and its state 3 keeps the flag set on recordable media */
        /* a stock acquisition can ignore its cancellation for good, so leave it to the next command after 5 s */
        u8 last_tick = firmware_timer_ticks;
        u16 elapsed = 0;

        firmware_read_command_active = 1;
        while((firmware_raw_read_options & SPIRALDRIVE_C4_STREAM_MARKER) != 0 && spiraldrive_idle_stopped == 0 && (firmware_media_state == 2 || firmware_media_state == 3)
              && firmware_acquisition_in_progress != 0 && elapsed < 5000000 / FIRMWARE_TIMER_TICK_US)
        {
            u8 now_tick = firmware_timer_ticks;
            elapsed += (u8)(now_tick - last_tick);
            last_tick = now_tick;
            call_stock_yield0();
        }
        call_alternate_helper_initialize_cursors();
        /* the next command can replace coroutine 1 before its acquisition loop restores the monitor */
        stop_wobble_capture();
    }
    firmware_raw_read_options &= (u8)~SPIRALDRIVE_C4_STREAM_MARKER;
    firmware_raw_read_state = 0;
    firmware_read_lead_in = 0;
    firmware_read_command_active = 0;
}


/* a sled step waits seconds for the servo to settle without Q, and the whole command stays below the 50 s Redumper command timeout */
/* with the 5 s waits for the stream, the controller wake-up and a cancelled stock acquisition around this budget */
#define SPIRALDRIVE_POSITION_TICKS (30000000 / FIRMWARE_TIMER_TICK_US)


/* elapsed counts the ticks of the whole command, because a stopped drive homes the pickup before its wake-up */
static u8 wait_for_seek_speed(u16 *elapsed) reentrant
{
    u8 last_tick = firmware_timer_ticks;

    for(;;)
    {
        u8 now_tick = firmware_timer_ticks;
        *elapsed += (u8)(now_tick - last_tick);
        last_tick = now_tick;
        if(firmware_sense_key != 0)
            return 0;
        if((firmware_raw_read_options & SPIRALDRIVE_C4_STREAM_MARKER) == 0 || (firmware_media_state != 2 && firmware_media_state != 3))
        {
            spiraldrive_report_c4_failure(SPIRALDRIVE_SENSE_NOT_READY, SPIRALDRIVE_ASC_NOT_READY);
            return 0;
        }
        if(firmware_acquisition_cancel_requested != 0 || *elapsed >= SPIRALDRIVE_POSITION_TICKS)
        {
            spiraldrive_report_c4_failure(SPIRALDRIVE_SENSE_ABORTED_COMMAND, firmware_acquisition_cancel_requested != 0 ? SPIRALDRIVE_ASC_IO_PROCESS_TERMINATED : SPIRALDRIVE_ASC_INSUFFICIENT_TIME);
            firmware_acquisition_cancel_requested = 1;
            return 0;
        }
        if(firmware_acquisition_in_progress == 0)
        {
            if(firmware_operating_code <= firmware_operating_code_limit)
                return 1;
            spiraldrive_report_c4_failure(SPIRALDRIVE_SENSE_HARDWARE_ERROR, SPIRALDRIVE_ASC_INTERNAL_TARGET_FAILURE);
            return 0;
        }
        call_stock_yield0();
    }
}


#define SPIRALDRIVE_REWIND_APPROACH_STEP 200
#define SPIRALDRIVE_REWIND_ESCAPE_STEP 100
#define SPIRALDRIVE_REWIND_PUSH_STEP 30
#define SPIRALDRIVE_REWIND_RETREAT_STEP 8
/* Q returns within two retreat steps while the servo holds */
#define SPIRALDRIVE_REWIND_RETREAT_LIMIT 4
#define SPIRALDRIVE_REWIND_RESTART_LIMIT 2


/* run one positioning request on coroutine 1, which clears the acquisition flag when done, and return its result */
/* elapsed counts the ticks of the whole command */
static u8 run_position_request(u8 request, u8 inward, u16 magnitude, u16 *elapsed) reentrant
{
    u8 last_tick = firmware_timer_ticks;

    spiraldrive_position_request = request;
    spiraldrive_position_inward = inward;
    spiraldrive_position_magnitude = magnitude;
    firmware_acquisition_in_progress = 1;
    call_raw_range_initialize_coroutine1((u32)spiraldrive_position_coroutine1_entry);
    while(firmware_acquisition_in_progress != 0)
    {
        u8 now_tick = firmware_timer_ticks;
        *elapsed += (u8)(now_tick - last_tick);
        last_tick = now_tick;
        if(firmware_sense_key != 0)
            return 0;
        if(*elapsed >= SPIRALDRIVE_POSITION_TICKS)
        {
            spiraldrive_report_c4_failure(SPIRALDRIVE_SENSE_ABORTED_COMMAND, SPIRALDRIVE_ASC_INSUFFICIENT_TIME);
            firmware_acquisition_cancel_requested = 1;
            return 0;
        }
        call_stock_yield0();
    }
    return spiraldrive_position_result;
}


static void fail(u8 sense_key, u16 sense_code) reentrant
{
    stop_capture();
    spiraldrive_report_c4_failure(sense_key, sense_code);
}


static void fail_transfer(void) reentrant
{
    /* snapshot native sense before cleanup can yield to another coroutine */
    if(firmware_sense_key != 0)
        fail(firmware_sense_key, ((u16)firmware_sense_asc << 8) | firmware_sense_ascq);
    else
        fail(SPIRALDRIVE_SENSE_ABORTED_COMMAND, SPIRALDRIVE_ASC_DATA_PHASE_ERROR);
}


/* discard the stream and start the C4 media coroutine, returning 1 when the pickup is ready to move */
static u8 start_movement(u8 moving, u16 *elapsed) reentrant
{
    /* keep the next READ from reusing descriptors captured before this move */
    stop_capture();
    call_stock_no_sense();

    if(moving != 0 && wait_for_controller_wake() == 0)
    {
        spiraldrive_report_c4_failure(SPIRALDRIVE_SENSE_NOT_READY, SPIRALDRIVE_ASC_BECOMING_READY);
        return 0;
    }

    /* replace the stock producer and position-holding worker before yielding during a raw move */
    firmware_read_command_active = 1;
    call_raw_range_reset_queue();
    call_raw_range_initialize_coroutine2(0xf84a00);
    /* wake the stopped controller for movement, while SEEK(0) leaves standby intact */
    if((firmware_media_state == 0 && moving != 0) || ((firmware_media_state == 2 || firmware_media_state == 3) && firmware_controller_channel1_value != 0 && firmware_controller_channel2_value != 0))
    {
        firmware_raw_read_options |= SPIRALDRIVE_C4_STREAM_MARKER;
        firmware_acquisition_cancel_requested = 0;
        firmware_acquisition_in_progress = 0;
        firmware_media_state = 2;
        if(moving != 0)
        {
            initialize_c4_speed();
            firmware_acquisition_in_progress = 1;
        }
        call_raw_range_initialize_coroutine1((u32)spiraldrive_c4_media_coroutine1_entry);
    }
    return moving != 0 && wait_for_seek_speed(elapsed) != 0;
}


/* end a movement command without data, with CHECK CONDITION from the sense a failed step left */
static void finish_movement(void) reentrant
{
    if(firmware_sense_key != 0)
        fail(firmware_sense_key, ((u16)firmware_sense_asc << 8) | firmware_sense_ascq);
    else
        firmware_read_command_active = 0;
}


static void rewind_pickup(u16 *elapsed) reentrant
{
    u8 restarts = 0;

    if(firmware_media_mode != 0)
    {
        u8 result;

        /* the stock acquisition never ends from the end of a GD-ROM HD area or without the servo lock, so it starts at home */
        if(spiraldrive_pickup_homed == 0)
            run_position_request(SPIRALDRIVE_POSITION_HOME, 0, 0, elapsed);
        if(firmware_sense_key != 0)
            return;
        result = run_position_request(SPIRALDRIVE_POSITION_ATIP, 0, 0, elapsed);

        /* the stock acquisition returns 0xff when cancelled */
        if(firmware_sense_key == 0 && result == 0xff)
            spiraldrive_report_c4_failure(SPIRALDRIVE_SENSE_ABORTED_COMMAND, SPIRALDRIVE_ASC_IO_PROCESS_TERMINATED);
        else if(firmware_sense_key == 0 && result != 1)
            spiraldrive_report_c4_failure(SPIRALDRIVE_SENSE_MEDIUM_ERROR, SPIRALDRIVE_ASC_NO_SEEK_COMPLETE);
        return;
    }

    for(;;)
    {
        u8 result = 1;
        u8 late = 0;
        u8 retreats = 0;

        /* stock acquires a position packet between a speed change and a move, and sled steps taken right after the change lose the servo lock, */
        /* without RAM:0011ef bit 1 the stock wait fails at once and sets bit 2 */
        if(restarts == 0 && (firmware_radial_calibration_flags & 2) != 0)
            run_position_request(SPIRALDRIVE_POSITION_Q, 0, 0, elapsed);
        /* chained controller jumps overrun and lose the servo lock, so the sled steps to the sensor like the stock long moves */
        while(firmware_sense_key == 0 && firmware_pickup_home_input != 0)
            run_position_request(SPIRALDRIVE_POSITION_PUSH, 1, SPIRALDRIVE_REWIND_APPROACH_STEP, elapsed);
        /* start the search for the first pits at the outer edge of the sensor */
        while(firmware_sense_key == 0 && firmware_pickup_home_input == 0)
            run_position_request(SPIRALDRIVE_POSITION_PUSH, 0, SPIRALDRIVE_REWIND_ESCAPE_STEP, elapsed);
        /* a servo without lock (RAM:0180f8 bit 0 clear) stays that way under C4 and fails every Q wait at once, so restart it here over the pits */
        if(restarts != 0 || (firmware_controller_port_80f8 & 1) == 0)
        {
            run_position_request(SPIRALDRIVE_POSITION_RESTART, 0, 0, elapsed);
            if((firmware_radial_calibration_flags & 2) != 0)
                run_position_request(SPIRALDRIVE_POSITION_Q, 0, 0, elapsed);
        }
        /* the first lead-in pits lie at the sensor or inward of it, so step in until Q is lost, comes late twice in a row or shows no earlier lead-in time, */
        /* because at the innermost tracks every step loses tracking and each new lock risks the servo */
        spiraldrive_position_q_time = 0xffffffff;
        while(firmware_sense_key == 0 && result != 0 && result != SPIRALDRIVE_POSITION_STALLED_Q && late < 2)
        {
            result = run_position_request(SPIRALDRIVE_POSITION_PUSH_Q, 1, SPIRALDRIVE_REWIND_PUSH_STEP, elapsed);
            late = result == SPIRALDRIVE_POSITION_LATE_Q ? late + 1 : 0;
        }
        /* after a lost Q step back out until it returns */
        while(firmware_sense_key == 0 && result == 0 && retreats < SPIRALDRIVE_REWIND_RETREAT_LIMIT)
        {
            result = run_position_request(SPIRALDRIVE_POSITION_PUSH_Q, 0, SPIRALDRIVE_REWIND_RETREAT_STEP, elapsed);
            ++retreats;
        }
        if(firmware_sense_key != 0 || result != 0)
            return;
        if(restarts == SPIRALDRIVE_REWIND_RESTART_LIMIT)
        {
            spiraldrive_report_c4_failure(SPIRALDRIVE_SENSE_HARDWARE_ERROR, SPIRALDRIVE_ASC_TRACK_FOLLOWING_ERROR);
            return;
        }
        /* the servo lost its lock or does not lock again, so the next pass restarts it */
        ++restarts;
    }
}


void handle_scsi_opcode_c4(void) reentrant
{
    volatile SpiralDriveCDB near *const cdb = (volatile SpiralDriveCDB near *)firmware_command_buffer;

    if(cdb->reserved != 0)
    {
        fail(SPIRALDRIVE_SENSE_ILLEGAL_REQUEST, SPIRALDRIVE_ASC_INVALID_FIELD_IN_CDB);
        return;
    }

    if(cdb->operation == SPIRALDRIVE_OPERATION_SEEK)
    {
        u16 elapsed = 0;

        if(cdb->value < -32767 || cdb->value > 32767)
        {
            fail(SPIRALDRIVE_SENSE_ILLEGAL_REQUEST, SPIRALDRIVE_ASC_INVALID_FIELD_IN_CDB);
            return;
        }

        if(start_movement(cdb->value != 0, &elapsed) != 0)
        {
            u16 magnitude = (u16)(cdb->value < 0 ? -cdb->value : cdb->value);

            /* controller jumps fail inward of the sensor and need tracking, which is absent past the groove start, so a move that starts there steps the sled */
            if(firmware_pickup_home_input == 0)
                run_position_request(SPIRALDRIVE_POSITION_PUSH, cdb->value < 0, magnitude, &elapsed);
            else
                spiraldrive_move_pickup(magnitude, cdb->value < 0);
        }
        finish_movement();
    }
    else if(cdb->operation == SPIRALDRIVE_OPERATION_READ || cdb->operation == SPIRALDRIVE_OPERATION_Q_WOBBLE)
    {
        u8 wobble = cdb->operation == SPIRALDRIVE_OPERATION_Q_WOBBLE;

        if(cdb->timeout_ms == 0 || cdb->value <= 0)
        {
            fail(SPIRALDRIVE_SENSE_ILLEGAL_REQUEST, SPIRALDRIVE_ASC_INVALID_FIELD_IN_CDB);
            return;
        }

        if(wait_for_controller_wake() == 0)
        {
            spiraldrive_report_c4_failure(SPIRALDRIVE_SENSE_NOT_READY, SPIRALDRIVE_ASC_BECOMING_READY);
            return;
        }

        /* only a Q_WOBBLE stream samples the wobble, so the other frame kind starts its own stream */
        if(spiraldrive_stream_wobble != wobble)
            stop_capture();
        spiraldrive_stream_wobble = wobble;

        /* force fresh C4 acquisition unless the previous command retained the C4 stream marker, since mode/format cannot distinguish a leftover D8 producer from a continuing C4 stream */
        if(firmware_read_cd_mode != 0 || (firmware_raw_read_options & SPIRALDRIVE_C4_STREAM_MARKER) == 0)
            firmware_raw_read_state = 7;
        firmware_raw_read_options = 2 | SPIRALDRIVE_C4_STREAM_MARKER;
        firmware_read_cd_mode = 0;
        firmware_read_lead_in = 0;
        firmware_raw_event7_transfer_enabled = 0;
        firmware_raw_scan_enabled = 0;
        firmware_read_command_active = 1;
        if(spiraldrive_execute_raw_sector_read_range((u32)cdb->value, cdb->timeout_ms) != 1)
        {
            /* preserve the range failure while stopping capture */
            fail_transfer();
            return;
        }
        firmware_read_command_active = 0;
    }
    else if(cdb->operation == SPIRALDRIVE_OPERATION_DREAMCAST)
    {
        if(cdb->timeout_ms != 0 || (cdb->value != 0 && cdb->value != 1))
        {
            fail(SPIRALDRIVE_SENSE_ILLEGAL_REQUEST, SPIRALDRIVE_ASC_INVALID_FIELD_IN_CDB);
            return;
        }

        stop_capture();
        call_stock_no_sense();
        spiraldrive_run_dreamcast((u8)cdb->value);
    }
    else if(cdb->operation == SPIRALDRIVE_OPERATION_REWIND)
    {
        u16 elapsed = 0;

        if(cdb->timeout_ms != 0 || cdb->value != 0)
        {
            fail(SPIRALDRIVE_SENSE_ILLEGAL_REQUEST, SPIRALDRIVE_ASC_INVALID_FIELD_IN_CDB);
            return;
        }

        spiraldrive_pickup_homed = 0;
        if(start_movement(1, &elapsed) != 0)
            rewind_pickup(&elapsed);
        finish_movement();
    }
    /* reject unexpected operations */
    else
    {
        fail(SPIRALDRIVE_SENSE_ILLEGAL_REQUEST, SPIRALDRIVE_ASC_INVALID_FIELD_IN_CDB);
    }
}
