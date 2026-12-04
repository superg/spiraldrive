#ifndef FIRMWARE_MEMORY_MAP_H
#define FIRMWARE_MEMORY_MAP_H

/* stock firmware of the PX-760A (eme_107.bin) and PX-755A (ess_108.bin), byte-identical images mapped at RAM:e00000 */

typedef unsigned char u8;
typedef unsigned int u16;
typedef signed int s16;
typedef unsigned long u32;
typedef signed long s32;

typedef struct
{
    u32 firmware_sequence;
    u32 firmware_main_cursor;
    u16 firmware_subcode_slot;
    u32 firmware_auxiliary_cursor;
    u8 firmware_unknown[6];
    /* C4 reuses the last two status bytes after stock descriptor construction */
    u16 c4_subq_slot;
} FirmwareRawDescriptor;

/* the raw descriptor ring lies in the controller buffer, at a far address */
typedef volatile FirmwareRawDescriptor far *FirmwareRawDescriptorPointer;
typedef u32 FirmwareRawDescriptorAddress;

/* the stock raw read pipeline task stops when a start of coroutine 2 names no entry */
#define FIRMWARE_IDLE_COROUTINE2_ENTRY 0
/* the raw transfer reads main data and C2 this far into the block of their cursor */
#define FIRMWARE_RAW_MAIN_TRANSFER_OFFSET 0x118
#define FIRMWARE_RAW_C2_TRANSFER_OFFSET 0x23
/* controller buffer between the CD raw rings, which end at 0x159000, and the tables stock unpacks at 0x16e000 */
#define FIRMWARE_UNUSED_BUFFER 0x159000ul

/* drive behavior that shared code reaches through these hooks */
/* the servo holds its lock, debounced by stock */
#define FIRMWARE_SERVO_LOCKED (firmware_servo_lock != 0)
/* no home sensor reports the pickup position */
#define FIRMWARE_PICKUP_AT_HOME 0
/* no front-end monitor selection puts the wobble carrier on a converter input, so Q_WOBBLE is rejected */
#define FIRMWARE_WOBBLE_MONITOR_AVAILABLE 0
/* stock selects C2 for a raw transfer from a bit that the read commands set from bit 1 of the raw read options */
#define FIRMWARE_SELECT_RAW_C2() (firmware_raw_c2_selected = 1)
/* stock shows a running read with the activity indicator state, which depends on the indicator mode */
#define FIRMWARE_SHOW_READ_ACTIVE() (firmware_activity_indicator = firmware_activity_indicator_mode >= 2 ? 3 : 0)
#define FIRMWARE_SHOW_READ_IDLE() (firmware_activity_indicator = firmware_activity_indicator_mode < 2 ? 3 : 0)
/* transfer component lengths are 24-bit */
#define FIRMWARE_CLEAR_TRANSFER_LENGTH_HIGH() (firmware_controller_port_800f = 0)
/* stock stores the ATA transfer flags for a data-in transfer before it configures the status */
#define FIRMWARE_PREPARE_ATA_DATA_TRANSFER() (firmware_ata_transfer_flags = 0x40)
/* the fine step of REWIND is a counted jump, which lands on its track and needs tracking */
#define FIRMWARE_FINE_STEP_COUNTS_TRACKS 1
/* the stock transfer start counts the frame and returns once the host took the components */
#define FIRMWARE_START_COMPONENT_TRANSFER(byte_count) call_start_component_transfer(byte_count)

void call_start_component_transfer(u16 byte_count);

extern bit firmware_raw_read_terminal;
extern bit firmware_track_packet_mapping_active;
extern bit firmware_read_cd_mode;
extern bit firmware_raw_event7_transfer_enabled;
extern bit firmware_raw_c2_selected;
extern bit firmware_read_lead_in;
extern bit firmware_main_cursor_initialized;
extern bit firmware_raw_scan_enabled;
extern bit firmware_alternate_read_active;
extern bit firmware_read_operating_code_override;
extern bit firmware_read_negative_range_20000;
extern bit firmware_read_negative_range_30000;
extern bit firmware_servo_lock;
extern bit firmware_media_idle_inhibited;

extern volatile u16 near firmware_raw_queue_count;
extern volatile u16 near firmware_raw_consumer_cursor;
extern volatile u16 near firmware_raw_producer_cursor;
extern volatile u16 near firmware_raw_secondary_cursor;
extern volatile u16 near firmware_raw_ring_mask;
extern volatile u16 near firmware_raw_ring_high_water;
extern volatile u32 near firmware_raw_descriptor_ring_base;
extern volatile u32 near firmware_raw_pipeline_target;
extern volatile FirmwareRawDescriptor near firmware_raw_descriptor_scratch;
extern volatile u32 near firmware_read_requested_count;
extern volatile u32 near firmware_read_completed_count;
extern volatile u16 near firmware_read_transfer_length;
extern volatile u16 near firmware_raw_batch_threshold;
extern volatile u8 near firmware_raw_host_transfer_active;
extern volatile u16 near firmware_raw_host_batch_count;
extern volatile u32 near firmware_raw_controller_slot;
extern volatile u32 near firmware_raw_controller_secondary_slot;
extern volatile u32 near firmware_raw_auxiliary_buffer_cursor;
extern volatile u32 near firmware_raw_main_buffer_cursor;
extern volatile u8 near firmware_raw_q_target_probe_enabled;
extern volatile u8 near firmware_raw_pipeline_state;
extern volatile u8 near firmware_raw_read_format;
extern volatile u8 near firmware_raw_read_sequence_state;
extern volatile u8 near firmware_raw_read_options;
extern volatile u32 near firmware_raw_read_end_position;
extern volatile u8 near firmware_raw_capture_warmup;
extern volatile u8 near firmware_controller_countdown;
extern volatile u8 near firmware_raw_producer_error;
extern volatile u8 near firmware_media_state;
/* bit 2 is set while the TOC holds more than one session */
extern volatile u8 near firmware_toc_disc_status;
extern volatile u32 near firmware_media_idle_countdown;
extern volatile u8 near firmware_media_idle_speed_countdown;
extern volatile u8 near firmware_operating_code_transition_flags;
extern volatile u32 near firmware_acquisition_target;
extern volatile u8 near firmware_acquisition_cancel_requested;
extern volatile u8 near firmware_acquisition_in_progress;
extern volatile u8 near firmware_acquisition_error;
extern volatile u8 near firmware_operating_code;
extern volatile u8 near firmware_operating_code_selection;
extern volatile u8 near firmware_operating_code_limit;
extern volatile u8 near firmware_operating_code_candidate;
/* stock Q packet capture: control and ADR, TNO, index, BCD time, zero, BCD absolute time */
extern volatile u8 near firmware_captured_q_packet[10];
extern volatile u8 near firmware_full_toc_session_count;
extern volatile u8 near firmware_read_acquisition_packet_flags;
extern volatile u8 near firmware_controller_operating_mode;
extern volatile u8 near firmware_media_mode;
/* stock sled position estimate, which the scaled radial move and the stock home update */
extern volatile u8 near firmware_acquisition_tolerance_flags;
extern volatile u8 near firmware_acquisition_distance_retry_count;
extern volatile u8 near firmware_controller_channel1_value;
extern volatile u8 near firmware_controller_channel2_value;
extern volatile u32 near firmware_radial_model_scale;
/* radius of each absolute minute in sled units of 9.375 micrometers, which every position packet copies to the stock sled position estimate */
extern volatile u16 near firmware_radial_estimates[160];
extern volatile u32 near firmware_radial_model_refined_scale;
extern volatile u8 near firmware_radial_model_flags;
extern volatile u8 near firmware_startup_status;
extern volatile u8 near firmware_controller_port_1007_shadow;
/* seconds left for the lead-in TOC of a session */
extern volatile u8 near firmware_recognition_seconds_countdown;
/* absolute frame where the program area of the next session starts, from the B0 pointer of the TOC */
extern volatile u32 near firmware_next_session_boundary;
/* highest read speed of the disc, which stock keeps from the disc load on */
extern volatile u8 near firmware_disc_read_speed_limit;
/* signed frame position of the lead-in start from ATIP, zero until stock recognition has read it */
extern volatile u32 near firmware_atip_lead_in_start;
extern volatile u8 near firmware_acquisition_target_nudge_pending;
extern volatile u8 near firmware_acquisition_alternate_path;
extern volatile u8 near firmware_acquisition_negative_position;
/* 1 while stock acquires the start of the next session, where it ends after one recovery on pressed media */
extern volatile u8 near firmware_session_boundary_acquisition;
extern volatile u8 near firmware_acquisition_low_position_adjusted;
extern volatile u8 near firmware_acquisition_position_matched;
/* 100 ms units */
extern volatile s16 near firmware_acquisition_packet_countdown;
extern volatile u32 near firmware_operating_code_reference_position;
extern volatile u8 near firmware_current_q_position_flags;
extern volatile u8 near firmware_drive_control_state;
/* bit 5 is set while a cold start is pending */
extern volatile u16 near firmware_drive_control_flags;
/* bit 8 is cleared before an acquisition with a nonzero operating mode, bit 5 marks a running state-2 worker */
extern volatile u16 near firmware_controller_mode_flags;
/* bit 2 marks a finished media state */
extern volatile u16 near firmware_media_capture_flags;
/* bit 8 is cleared when the state-2 worker ends */
extern volatile u16 near firmware_controller_runtime_flags;
/* sled units per track times 65536 */
extern volatile u16 near firmware_radial_step_scale;
extern volatile u8 near firmware_controller_calibration_flags;
extern volatile u8 near firmware_eight_channel_capture_flags;
extern volatile u16 near firmware_move_cached_distance;
extern volatile u8 near firmware_move_cached_direction;
extern volatile u8 near firmware_move_cached_class;
extern volatile u8 near firmware_move_cached_mode;
extern volatile u8 near firmware_activity_indicator;
extern volatile u32 near firmware_raw_read_start_position;
extern volatile u8 near firmware_command_buffer[12];
extern volatile u8 near firmware_sense_key;
extern volatile u8 near firmware_sense_asc;
extern volatile u8 near firmware_sense_ascq;
extern volatile u8 near firmware_raw_read_state;
extern volatile u8 near firmware_ata_transfer_flags;
extern volatile u8 near firmware_host_completion_flags;
extern volatile u8 near firmware_activity_indicator_mode;
extern volatile u8 near firmware_controller_port_8005_shadow;
extern volatile u8 near firmware_timer_ticks;
extern volatile u8 near firmware_raw_read_phase;
/* 1 after a scaled radial move until a position acquisition starts */
extern volatile u8 near firmware_radial_move_pending;
extern volatile u8 near firmware_controller_channel_countdown;
extern volatile u32 near firmware_raw_ring_size;
extern volatile u32 near firmware_raw_transfer_position;
extern volatile u8 near firmware_raw_read_speed_limit;
extern volatile u8 near firmware_raw_transfer_progress_state;
extern volatile u8 near firmware_raw_producer_throttled;
/* payload state, in near RAM above the last stock variable, which stock clears at startup */
extern volatile u8 near spiraldrive_wobble_tick;
extern volatile u8 near spiraldrive_wobble_event_pending;
extern volatile u16 near spiraldrive_wobble_time;
extern volatile u16 near spiraldrive_wobble_elapsed;
extern volatile u16 near spiraldrive_wobble_slot_width;
extern volatile u16 near spiraldrive_wobble_event_time;
extern volatile u8 near spiraldrive_wobble_next_slot;
extern volatile u8 near spiraldrive_wobble_level;
/* positioning request of the SCSI handler to the media task, kept in RAM because registers do not survive the stock yields */
extern volatile u8 near spiraldrive_position_request;
extern volatile u8 near spiraldrive_position_inward;
extern volatile u16 near spiraldrive_position_magnitude;
/* 1 when the request ended with a position packet */
extern volatile u8 near spiraldrive_position_result;
/* 1 while the C4 stream belongs to Q_WOBBLE, which samples the wobble, and 0 for READ */
extern volatile u8 near spiraldrive_stream_wobble;
/* timer tick at the start of the Q packet wait of a positioning request */
extern volatile u8 near spiraldrive_position_q_tick;
/* earliest lead-in time that the search of a REWIND for the first pits saw, in frames */
extern volatile u32 near spiraldrive_rewind_first_time;
/* capture restart state of the frame event */
/* 1 from a frame whose subcode slot is out of step with its block until the capture is armed again */
extern volatile u8 near spiraldrive_capture_sync_lost;
/* 1 once the stream has armed again, which queues the warm-up as blank frames */
extern volatile u8 near spiraldrive_capture_restarted;
/* ring block the DMA writes at the frame event, which the controller also reports as the subcode slot while subcode sync is steady, and where an arm starts */
extern volatile u16 near spiraldrive_capture_block;
/* 1 from the idle stop, which leaves the stream marker with the stock media loop, until the C4 media coroutine starts again */
extern volatile u8 near spiraldrive_idle_stopped;
/* 1 once the wake-up of a REWIND has homed the pickup */
extern volatile u8 near spiraldrive_pickup_homed;
/* stock acquisition target while the stock radial state initialization of a capture start runs with the current position */
extern volatile u32 near spiraldrive_acquisition_target;
/* 1 while a C4 command executes, which the 5224 kept in a stock bit that this firmware does not have */
extern volatile u8 near firmware_read_command_active;
/* stream state of the C4 producer, 6 running and 4 stopped at the high-water mark, a stock byte on the 5224 */
extern volatile u8 near firmware_raw_queue_control;
/* stock bits of the 5224 that this firmware does not have, kept so the shared code clears something harmless */
extern volatile u8 near firmware_unknown_bit_0001;
extern volatile u8 near firmware_unknown_bit_001b;
extern volatile u8 near firmware_read_cd_alternate_length;
/* read speed limit of the disc while the HD session reads under its own, 0 without one */
extern volatile u8 near spiraldrive_sd_read_speed_limit;
/* this block of controller ports lies at 01:0000, ports keep the numbers of the 5224, where it lies at 01:8000 */
extern volatile u8 xdata firmware_controller_port_8005;
extern volatile u8 xdata firmware_controller_port_800b;
extern volatile u8 xdata firmware_controller_port_800c;
extern volatile u8 xdata firmware_controller_port_800d;
extern volatile u8 xdata firmware_controller_port_800e;
extern volatile u8 xdata firmware_controller_port_800f;
extern volatile u8 xdata firmware_controller_port_8010;
extern volatile u8 xdata firmware_controller_port_8011;
extern volatile u8 xdata firmware_controller_port_8012;
extern volatile u8 xdata firmware_controller_port_8019;
extern volatile u8 xdata firmware_controller_port_801a;
extern volatile u8 xdata firmware_controller_port_801b;
extern volatile u8 xdata firmware_controller_port_801c;
extern volatile u8 xdata firmware_controller_port_801d;
extern volatile u8 xdata firmware_controller_port_801f;
extern volatile u8 xdata firmware_controller_port_8020;
extern volatile u8 xdata firmware_controller_port_8021;
/* sled channel mode, 5224 port 0x80a5 */
extern volatile u8 xdata firmware_controller_port_80a5;
extern volatile u8 xdata firmware_controller_port_1007;
extern volatile u8 huge firmware_controller_port_80f8;
extern const volatile u8 huge firmware_raw_read_sense_keys[24];
extern const volatile u16 huge firmware_raw_read_sense_codes[24];
/* the CD raw rings start at fixed controller buffer addresses */
extern const u32 huge firmware_raw_auxiliary_buffer_base;
extern const u32 huge firmware_raw_subcode_buffer_base;
extern const u32 huge firmware_raw_q_buffer_base;

/* keep SFR declarations here because Keil does not export their symbols */
/* the stock wake-up sets P0.4 and clears P0.5, a stop clears both */
sbit firmware_p0_4 = 0x84;
sbit firmware_p0_5 = 0x85;
sbit firmware_interrupts_enabled = 0xa8 ^ 7;
sfr firmware_b = 0xf0;

#endif
