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
            call_stock_set_sense(SPIRALDRIVE_SENSE_NOT_READY, SPIRALDRIVE_ASC_NOT_READY);
            return 0;
        }
        if(firmware_acquisition_cancel_requested != 0 || *elapsed >= SPIRALDRIVE_POSITION_TICKS)
        {
            call_stock_set_sense(SPIRALDRIVE_SENSE_ABORTED_COMMAND, firmware_acquisition_cancel_requested != 0 ? SPIRALDRIVE_ASC_IO_PROCESS_TERMINATED : SPIRALDRIVE_ASC_INSUFFICIENT_TIME);
            firmware_acquisition_cancel_requested = 1;
            return 0;
        }
        if(firmware_acquisition_in_progress == 0)
        {
            if(firmware_operating_code <= firmware_operating_code_limit)
                return 1;
            call_stock_set_sense(SPIRALDRIVE_SENSE_HARDWARE_ERROR, SPIRALDRIVE_ASC_INTERNAL_TARGET_FAILURE);
            return 0;
        }
        call_stock_yield0();
    }
}


/* Red Book spiral in micrometers: 25 mm at absolute frame 0, 1.6 track pitch and 17.3 mm of track per frame at 1.3 m/s, */
/* so the radius squared grows by the track area per frame over pi */
#define SPIRALDRIVE_SPIRAL_RADIUS_SQUARED_AT_ZERO 625000000
#define SPIRALDRIVE_SPIRAL_RADIUS_SQUARED_PER_FRAME 8811
#define SPIRALDRIVE_SPIRAL_TRACKS(micrometers) ((u32)(micrometers) * 10 / 16)
/* the radius squared of later frames exceeds 32 bits */
#define SPIRALDRIVE_SPIRAL_FRAME_LIMIT 400000
/* the lead-in of a compliant disc spans the radii from 23.0 to 25.0 mm, so the guided steps aim at this radius inside it */
#define SPIRALDRIVE_REWIND_APPROACH_RADIUS 23600
/* a guided step covers 7/8 of the distance, because the pitch and velocity of a disc differ by up to 14% */
#define SPIRALDRIVE_REWIND_APPROACH_TRACKS(tracks) ((tracks) * 7 / 8)
/* longest guided step, 8 mm, which stays outside the lead-in from every frame of a GD-ROM HD area, whose frames lie closer than the spiral above */
#define SPIRALDRIVE_REWIND_APPROACH_LIMIT 5000
#define SPIRALDRIVE_REWIND_PUSH_STEP 30
/* a step covers about 270 frames of the lead-in, so a packet within this many frames of the earliest time seen lies next to it */
#define SPIRALDRIVE_REWIND_FIRST_FRAMES 300
#define SPIRALDRIVE_REWIND_CROSSINGS 2
#define SPIRALDRIVE_REWIND_SLED_STALLS 4
/* a lead-in holds about 50 steps, and the search returns over a few of them after a crossing */
#define SPIRALDRIVE_REWIND_STEP_LIMIT 150
#define SPIRALDRIVE_REWIND_RETREAT_STEP 8
/* Q returns within two retreat steps while the servo holds */
#define SPIRALDRIVE_REWIND_RETREAT_LIMIT 4
/* sled step back into the lead-in after a step past the first track that the lock did not survive, a failed jump there runs on inward */
#define SPIRALDRIVE_REWIND_RECOVER_STEP 500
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
            call_stock_set_sense(SPIRALDRIVE_SENSE_ABORTED_COMMAND, SPIRALDRIVE_ASC_INSUFFICIENT_TIME);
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
    call_stock_set_sense(sense_key, sense_code);
}


/* discard the stream and start the C4 media coroutine, returning 1 when the pickup is ready to move */
static u8 start_movement(u8 moving, u16 *elapsed) reentrant
{
    /* keep the next READ from reusing descriptors captured before this move */
    stop_capture();
    call_stock_no_sense();

    if(moving != 0 && wait_for_controller_wake() == 0)
    {
        call_stock_set_sense(SPIRALDRIVE_SENSE_NOT_READY, SPIRALDRIVE_ASC_BECOMING_READY);
        return 0;
    }

    /* replace the stock producer and position-holding worker before yielding during a raw move */
    firmware_read_command_active = 1;
    call_raw_range_reset_queue();
    call_raw_range_initialize_coroutine2(FIRMWARE_IDLE_COROUTINE2_ENTRY);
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


/* end a command, with CHECK CONDITION from the sense a failed step or transfer left */
static void finish_command(void) reentrant
{
    /* snapshot the sense before cleanup can yield to another coroutine */
    if(firmware_sense_key != 0)
        fail(firmware_sense_key, ((u16)firmware_sense_asc << 8) | firmware_sense_ascq);
    else
        firmware_read_command_active = 0;
}


static u32 frames_from_bcd(volatile u8 near *time) reentrant
{
    return (u32)((time[0] >> 4) * 10 + (time[0] & 15)) * 4500 + ((time[1] >> 4) * 10 + (time[1] & 15)) * 75 + (time[2] >> 4) * 10 + (time[2] & 15);
}


/* wait for a position packet and return 1 with it, about one packet in a hundred carries the catalog number or ISRC instead */
static u8 acquire_position(u16 *elapsed) reentrant
{
    u8 packet;

    for(packet = 0; packet < 3; ++packet)
    {
        if(run_position_request(SPIRALDRIVE_POSITION_Q, 0, 0, elapsed) == 0)
            return 0;
        if((firmware_captured_q_packet[0] & 0x0f) == 1)
            return 1;
    }
    return 0;
}


/* 1 for a packet of the first lead-in, whose time counts up in BCD from a start of its own, the lead-in of a GD-ROM HD area counts in minutes F0 and F1 */
static u8 in_first_lead_in(void) reentrant
{
    return firmware_captured_q_packet[1] == 0 && (firmware_captured_q_packet[3] & 0xf0) <= 0x90 && (firmware_captured_q_packet[3] & 0x0f) <= 9;
}


/* tracks of an inward sled step from the position packet into the lead-in, 0 inside it, where the time of the packets tells no distance */
static u16 approach_tracks(void) reentrant
{
    u32 frames;
    u32 tracks;
    u16 radius;

    if(firmware_captured_q_packet[1] == 0)
        return in_first_lead_in() != 0 ? 0 : SPIRALDRIVE_REWIND_APPROACH_LIMIT;
    frames = frames_from_bcd(firmware_captured_q_packet + 7);
    if(frames > SPIRALDRIVE_SPIRAL_FRAME_LIMIT)
        frames = SPIRALDRIVE_SPIRAL_FRAME_LIMIT;
    radius = call_stock_square_root(SPIRALDRIVE_SPIRAL_RADIUS_SQUARED_AT_ZERO + frames * SPIRALDRIVE_SPIRAL_RADIUS_SQUARED_PER_FRAME);
    tracks = SPIRALDRIVE_REWIND_APPROACH_TRACKS(SPIRALDRIVE_SPIRAL_TRACKS(radius - SPIRALDRIVE_REWIND_APPROACH_RADIUS));
    return tracks > SPIRALDRIVE_REWIND_APPROACH_LIMIT ? SPIRALDRIVE_REWIND_APPROACH_LIMIT : (u16)tracks;
}


typedef enum
{
    /* the pickup is at the first pits found */
    SEARCH_DONE,
    /* a step ended without a packet */
    SEARCH_LOST,
    /* the packets left the first lead-in, as from the lead-in of a later session */
    SEARCH_LEFT
} SearchResult;


/* step in from a packet of the first lead-in toward the first pits, where a step past the first track loses tracking and the servo locks */
/* again on a later track or not at all, and each new lock risks the servo */
/* counted jumps land on their track, so the search returns to the earliest time seen after such a crossing, and because a single place */
/* inside the lead-in loses tracking the same way, the second crossing at the same time confirms the first track, counted in *crossings */
/* sled steps land within some seconds of their aim, so several of them in a row without an earlier time end the search */
static u8 search_first_pits(u8 *crossings, u8 *steps, u16 *elapsed) reentrant
{
    u32 previous = 0xffffffff;
    u8 at_first = 0;
    u8 late = 0;
    u8 stalls = 0;

    for(;;)
    {
        u32 time = frames_from_bcd(firmware_captured_q_packet + 3);
        u8 result;

        if(time < spiraldrive_rewind_first_time)
        {
            spiraldrive_rewind_first_time = time;
            *crossings = 0;
            stalls = 0;
            at_first = 1;
        }
        else if(FIRMWARE_FINE_STEP_COUNTS_TRACKS == 0)
        {
            if(++stalls == SPIRALDRIVE_REWIND_SLED_STALLS)
                return SEARCH_DONE;
        }
        else if(time <= spiraldrive_rewind_first_time + SPIRALDRIVE_REWIND_FIRST_FRAMES)
        {
            /* next to the earliest time, also when a step from there did not move twice in a row */
            if(*crossings == SPIRALDRIVE_REWIND_CROSSINGS || (at_first != 0 && ++stalls == 2))
                return SEARCH_DONE;
            at_first = 1;
        }
        else
        {
            /* a step from the earliest time landed on a later track, the steps after it return there unless they no longer move */
            if(at_first != 0)
            {
                ++*crossings;
                stalls = 0;
            }
            else if(time < previous)
                stalls = 0;
            else if(++stalls == 3)
                return SEARCH_DONE;
            at_first = 0;
        }
        /* packets that come late twice in a row mark the innermost tracks, where every step loses tracking, */
        /* and a search that does not settle ends where it is */
        if(late == 2 || ++*steps == SPIRALDRIVE_REWIND_STEP_LIMIT)
            return SEARCH_DONE;
        previous = time;

        result = run_position_request(SPIRALDRIVE_POSITION_STEP_Q, 1, SPIRALDRIVE_REWIND_PUSH_STEP, elapsed);
        late = result == SPIRALDRIVE_POSITION_LATE_Q ? late + 1 : 0;
        if(result != 0 && (firmware_captured_q_packet[0] & 0x0f) != 1)
            result = acquire_position(elapsed);
        if(firmware_sense_key != 0 || result == 0)
            return SEARCH_LOST;
        if(in_first_lead_in() == 0)
            return SEARCH_LEFT;
    }
}


static void rewind_pickup(u16 *elapsed) reentrant
{
    u8 restarts = 0;
    u8 crossings = 0;
    u8 steps = 0;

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
            call_stock_set_sense(SPIRALDRIVE_SENSE_ABORTED_COMMAND, SPIRALDRIVE_ASC_IO_PROCESS_TERMINATED);
        else if(firmware_sense_key == 0 && result != 1)
            call_stock_set_sense(SPIRALDRIVE_SENSE_MEDIUM_ERROR, SPIRALDRIVE_ASC_NO_SEEK_COMPLETE);
        return;
    }

    spiraldrive_rewind_first_time = 0xffffffff;
    for(;;)
    {
        u8 result = 0;
        u8 retreats = 0;

        /* stock acquires a position packet between a speed change and a move, and sled steps taken right after the change lose the servo lock, */
        /* a servo without lock stays that way under C4 and fails every packet wait at once */
        if(FIRMWARE_SERVO_LOCKED)
            result = acquire_position(elapsed);
        if(firmware_sense_key != 0)
            return;
        if(result != 0)
        {
            u16 tracks = approach_tracks();

            /* sled steps guided by the absolute time of the packet lead into the lead-in from anywhere, chained controller jumps overrun and lose the servo lock */
            if(tracks != 0)
            {
                run_position_request(SPIRALDRIVE_POSITION_PUSH, 1, tracks, elapsed);
                if(firmware_sense_key != 0)
                    return;
                continue;
            }
            result = search_first_pits(&crossings, &steps, elapsed);
            if(firmware_sense_key != 0 || result == SEARCH_DONE)
                return;
            if(result == SEARCH_LEFT)
                continue;
            /* a step that ends without a packet went past the first track, sled steps back out bring Q back, counted jumps need tracking */
            crossings = SPIRALDRIVE_REWIND_CROSSINGS;
            result = 0;
            while(FIRMWARE_FINE_STEP_COUNTS_TRACKS == 0 && firmware_sense_key == 0 && result == 0 && retreats < SPIRALDRIVE_REWIND_RETREAT_LIMIT)
            {
                result = run_position_request(SPIRALDRIVE_POSITION_PUSH_Q, 0, SPIRALDRIVE_REWIND_RETREAT_STEP, elapsed);
                ++retreats;
            }
            if(firmware_sense_key != 0 || result != 0)
                return;
            /* a sled step needs no tracking and ends with the servo closed, and the search returns from there to the earliest time */
            if(run_position_request(SPIRALDRIVE_POSITION_PUSH_Q, 0, SPIRALDRIVE_REWIND_RECOVER_STEP, elapsed) != 0)
                continue;
            if(firmware_sense_key != 0)
                return;
        }
        if(restarts == SPIRALDRIVE_REWIND_RESTART_LIMIT)
        {
            call_stock_set_sense(SPIRALDRIVE_SENSE_HARDWARE_ERROR, SPIRALDRIVE_ASC_TRACK_FOLLOWING_ERROR);
            return;
        }
        /* the servo lost its lock or finds no packet, so it restarts where the pickup is, and after the stock home when that did not help */
        run_position_request(restarts == 0 ? SPIRALDRIVE_POSITION_RESTART : SPIRALDRIVE_POSITION_HOME, 0, 0, elapsed);
        /* a restart away from the pits leaves its sense, and the home moves to them */
        if(restarts == 0 && firmware_sense_key == SPIRALDRIVE_SENSE_HARDWARE_ERROR)
            call_stock_no_sense();
        ++restarts;
    }
}


void handle_scsi_opcode_c4(void) reentrant
{
    volatile SpiralDriveCDB near *const cdb = (volatile SpiralDriveCDB near *)firmware_command_buffer;
    u16 elapsed = 0;

    if(cdb->reserved == 0)
    {
        if(cdb->operation == SPIRALDRIVE_OPERATION_SEEK && cdb->value >= -32767 && cdb->value <= 32767)
        {
            if(start_movement(cdb->value != 0, &elapsed) != 0)
            {
                u16 magnitude = (u16)(cdb->value < 0 ? -cdb->value : cdb->value);

                /* controller jumps fail inward of the sensor and need tracking, which is absent past the groove start, so a move that starts there steps the sled */
                if(FIRMWARE_PICKUP_AT_HOME)
                    run_position_request(SPIRALDRIVE_POSITION_PUSH, cdb->value < 0, magnitude, &elapsed);
                else
                    spiraldrive_move_pickup(magnitude, cdb->value < 0);
            }
            finish_command();
            return;
        }
        if((cdb->operation == SPIRALDRIVE_OPERATION_READ || (FIRMWARE_WOBBLE_MONITOR_AVAILABLE && cdb->operation == SPIRALDRIVE_OPERATION_Q_WOBBLE)) && cdb->timeout_ms != 0 && cdb->value > 0)
        {
            u8 wobble = cdb->operation == SPIRALDRIVE_OPERATION_Q_WOBBLE;

            if(wait_for_controller_wake() == 0)
            {
                call_stock_set_sense(SPIRALDRIVE_SENSE_NOT_READY, SPIRALDRIVE_ASC_BECOMING_READY);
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
            FIRMWARE_SELECT_RAW_C2();
            firmware_read_cd_mode = 0;
            firmware_read_lead_in = 0;
            firmware_raw_event7_transfer_enabled = 0;
            firmware_raw_scan_enabled = 0;
            firmware_read_command_active = 1;
            /* a failed range leaves its sense, which stopping capture preserves */
            spiraldrive_execute_raw_sector_read_range((u32)cdb->value, cdb->timeout_ms);
            finish_command();
            return;
        }
        if(cdb->operation == SPIRALDRIVE_OPERATION_DREAMCAST && cdb->timeout_ms == 0 && (cdb->value == 0 || cdb->value == 1))
        {
            stop_capture();
            call_stock_no_sense();
            spiraldrive_run_dreamcast((u8)cdb->value);
            return;
        }
        if(cdb->operation == SPIRALDRIVE_OPERATION_REWIND && cdb->timeout_ms == 0 && cdb->value == 0)
        {
            spiraldrive_pickup_homed = 0;
            if(start_movement(1, &elapsed) != 0)
                rewind_pickup(&elapsed);
            finish_command();
            return;
        }
    }
    /* reject unexpected operations and fields */
    fail(SPIRALDRIVE_SENSE_ILLEGAL_REQUEST, SPIRALDRIVE_ASC_INVALID_FIELD_IN_CDB);
}
