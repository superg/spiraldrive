#ifndef FIRMWARE_MEMORY_MAP_H
#define FIRMWARE_MEMORY_MAP_H

typedef unsigned char u8;
typedef unsigned int u16;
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

extern bit firmware_unknown_bit_0001;
extern bit firmware_unknown_bit_0002;
extern bit firmware_raw_position_probe_active;
extern bit firmware_raw_read_terminal;
extern bit firmware_track_packet_mapping_active;
extern bit firmware_read_cd_mode;
extern bit firmware_raw_event7_transfer_enabled;
extern bit firmware_unknown_bit_0012;
extern bit firmware_read_lead_in;
extern bit firmware_auxiliary_cursor_initialized;
extern bit firmware_main_cursor_initialized;
extern bit firmware_raw_scan_enabled;
extern bit firmware_unknown_bit_001b;
extern bit firmware_read_negative_range_20000;
extern bit firmware_read_negative_range_30000;
extern bit firmware_unknown_bit_001f;
extern bit firmware_unknown_bit_0022;
extern bit firmware_media_idle_inhibited;
extern bit firmware_read_cd_alternate_length;
extern bit firmware_read_command_active;

extern volatile u32 near firmware_coroutine1_entry;
extern volatile u32 near firmware_raw_read_start_position;
extern volatile u8 near firmware_command_buffer[12];
extern volatile u8 near firmware_sense_response_code;
extern volatile u8 near firmware_sense_key;
extern volatile u8 near firmware_sense_information_byte0;
extern volatile u8 near firmware_sense_information_byte1;
extern volatile u8 near firmware_sense_information_byte2;
extern volatile u8 near firmware_sense_information_byte3;
extern volatile u8 near firmware_sense_asc;
extern volatile u8 near firmware_sense_ascq;
extern volatile u8 near firmware_raw_read_state;
extern volatile u8 near firmware_raw_descriptor_countdown_reload;
extern volatile u16 near firmware_raw_preferred_batch_count;
extern volatile u8 near firmware_host_completion_flags;
extern volatile u8 near firmware_media_ready_flags;
extern volatile u8 near firmware_host_command_status;
extern volatile u8 near firmware_format_state;
extern volatile u32 near firmware_radial_model_scale;
extern volatile u16 near firmware_radial_step_scale;
extern volatile u32 near firmware_acquisition_target;
extern volatile u8 near firmware_acquisition_cancel_requested;
extern volatile u8 near firmware_acquisition_in_progress;
extern volatile u8 near firmware_acquisition_error;
extern volatile u8 near firmware_acquisition_target_track;
extern volatile u8 near firmware_operating_code;
extern volatile u8 near firmware_operating_code_selection;
extern volatile u8 near firmware_operating_code_limit;
extern volatile u8 near firmware_operating_code_candidate;
extern volatile u8 near firmware_operating_code_update_state;
extern volatile u8 near firmware_acquisition_alternate_path;
extern volatile u8 near firmware_acquisition_negative_position;
extern volatile u8 near firmware_acquisition_low_position_adjusted;
extern volatile u16 near firmware_acquisition_radial_target;
extern volatile u8 near firmware_acquisition_position_matched;
extern volatile u8 near firmware_acquisition_radial_target_high;
extern volatile u32 near firmware_acquisition_previous_position;
extern volatile u32 near firmware_operating_code_reference_position;
extern volatile u8 near firmware_move_status40_count;
extern volatile u8 near firmware_acquisition_target_nudge_pending;
extern volatile u8 near firmware_controller_port_8004_shadow;
extern volatile u8 near firmware_controller_port_8005_shadow;
extern volatile u8 near firmware_controller_port_8006_shadow;
extern volatile u8 near firmware_controller_port_8018_shadow;
extern volatile u8 near firmware_controller_port_8019_shadow;
extern volatile u8 near firmware_raw_pipeline_state;
extern volatile u8 near firmware_raw_read_format;
extern volatile u8 near firmware_raw_position_validation_mode;
extern volatile u8 near firmware_raw_read_sequence_state;
extern volatile u8 near firmware_raw_read_options;
extern volatile u32 near firmware_raw_acquisition_position_adjustment;
extern volatile u32 near firmware_raw_read_end_position;
extern volatile u16 near firmware_raw_transfer_block_length;
extern volatile u8 near firmware_raw_position_retry_countdown;
extern volatile u8 near firmware_raw_capture_warmup;
extern volatile u8 near firmware_alternate_countdown;
extern volatile u8 near firmware_raw_descriptor_countdown;
extern volatile u32 near firmware_raw_transfer_position;
extern volatile u32 near firmware_raw_transfer_countdown;
extern volatile u8 near firmware_raw_read_speed_limit;
extern volatile u8 near firmware_raw_speed_recovery_state;
extern volatile u8 near firmware_raw_speed_backoff_code;
extern volatile u8 near firmware_alternate_read_active;
extern volatile u8 near firmware_raw_host_transfer_active;
extern volatile u8 near firmware_unknown_0f48;
extern volatile u8 near firmware_read_operating_code_override;
extern volatile u16 near firmware_raw_transfer_previous_progress;
extern volatile u16 near firmware_raw_scan_sector_count;
extern volatile u8 near firmware_raw_queue_control;
extern volatile u8 near firmware_raw_producer_throttled;
extern volatile u8 near firmware_controller_countdown;
extern volatile u8 near firmware_controller_port_8003_shadow;
extern volatile u8 near firmware_raw_producer_error;
extern volatile u8 near firmware_media_state;
extern volatile u32 near firmware_media_idle_countdown;
extern volatile u8 near firmware_media_idle_speed_countdown;
extern volatile u8 near firmware_operating_code_transition_flags;
extern volatile u8 near firmware_read_acquisition_track;
extern volatile u8 near firmware_acquisition_result;
extern volatile u8 near firmware_controller_port_8002_shadow;
extern volatile u8 near firmware_read_acquisition_packet_flags;
extern volatile u8 near firmware_controller_port_8498_shadow;
extern volatile u8 near firmware_controller_port_8499_shadow;
extern volatile u8 near firmware_controller_operating_mode;
extern volatile u8 near firmware_media_mode;
extern volatile u8 near firmware_radial_estimate_inner;
extern volatile u16 near firmware_radial_position_estimate;
extern volatile u16 near firmware_acquisition_tolerance_countdown;
extern volatile u8 near firmware_acquisition_tolerance_flags;
extern volatile u8 near firmware_raw_speed_recovery_count;
extern volatile u8 near firmware_controller_calibration_flags;
extern volatile u8 near firmware_eight_channel_capture_flags;
extern volatile u8 near firmware_command_0e_capture_flags;
extern volatile u8 near firmware_toc_acquisition_flags;
/* signed frame position of the lead-in start from ATIP, zero until stock recognition has read it */
extern volatile u32 near firmware_atip_lead_in_start;
extern volatile u8 near firmware_radial_calibration_flags;
extern volatile u32 near firmware_move_delay;
extern volatile u16 near firmware_timer_phase2_countdown;
extern volatile u8 near firmware_recognition_seconds_countdown;
extern volatile u8 near firmware_acquisition_packet_countdown;
extern volatile u8 near firmware_move_completion_countdown;
extern volatile u8 near firmware_controller_channel_countdown;
extern volatile u8 near firmware_raw_read_phase;
extern volatile u8 near firmware_timer_ticks;
extern volatile u8 near firmware_current_q_track;
extern volatile u32 near firmware_current_q_position;
extern volatile u8 near firmware_current_q_control_adr;
/* stock Q packet capture: control and ADR, TNO, index, BCD time, zero, BCD absolute time */
extern volatile u8 near firmware_captured_q_packet[10];
extern volatile u8 near firmware_current_q_position_flags;
extern volatile u32 near firmware_raw_controller_slot;
extern volatile u32 near firmware_raw_controller_secondary_slot;
extern volatile u32 near firmware_raw_auxiliary_buffer_cursor;
extern volatile u32 near firmware_raw_main_buffer_cursor;
extern volatile u8 near firmware_raw_q_target_probe_enabled;
extern volatile u16 near firmware_raw_queue_count;
extern volatile u16 near firmware_raw_consumer_cursor;
extern volatile u16 near firmware_raw_producer_cursor;
extern volatile u16 near firmware_raw_secondary_cursor;
extern volatile u16 near firmware_raw_ring_mask;
extern volatile u16 near firmware_raw_ring_high_water;
extern volatile u32 near firmware_raw_descriptor_ring_base;
extern volatile FirmwareRawDescriptor near firmware_raw_descriptor_scratch;
extern volatile u8 near firmware_toc_disc_status;
extern volatile u8 near firmware_full_toc_session_count;
extern volatile u32 near firmware_next_session_boundary;
extern volatile u8 near firmware_drive_control_state;
extern volatile u8 near firmware_controller_runtime_flags;
extern volatile u8 near firmware_controller_mode_flags;
extern volatile u8 near firmware_drive_control_flags;
extern volatile u8 near firmware_media_control_flags;
extern volatile u8 near firmware_media_capture_flags;
extern volatile u8 near firmware_startup_status;
extern volatile u8 near firmware_startup_acquisition_pending;
extern volatile u32 near firmware_read_requested_count;
extern volatile u32 near firmware_read_completed_count;
extern volatile u16 near firmware_read_transfer_length;
extern volatile u16 near firmware_raw_batch_threshold;
extern volatile u16 near firmware_raw_host_batch_count;
extern volatile u32 near firmware_raw_auxiliary_buffer_base;
extern volatile u32 near firmware_raw_subcode_buffer_base;
extern volatile u32 near firmware_raw_ring_size;
extern volatile u32 near firmware_raw_q_buffer_base;
extern volatile u8 near firmware_raw_speed_update_pending;
extern volatile u32 near firmware_raw_pipeline_target;
extern volatile u32 near firmware_raw_inferred_position;
extern volatile u8 near firmware_raw_transfer_progress_state;
/* wobble capture state in RAM that stock leaves unused, shared by the acquisition loop and the frame event */
/* timer tick and Timer0 count at the last loop pass */
extern volatile u8 near spiraldrive_wobble_tick;
/* set by the frame event until the loop has taken over its stamp */
extern volatile u8 near spiraldrive_wobble_event_pending;
extern volatile u16 near spiraldrive_wobble_time;
/* Timer0 counts from the last frame event to the last loop pass */
extern volatile u16 near spiraldrive_wobble_elapsed;
/* Timer0 counts per envelope slot, one 24th of the last measured frame period */
extern volatile u16 near spiraldrive_wobble_slot_width;
/* Timer0 count at the last frame event */
extern volatile u16 near spiraldrive_wobble_event_time;
/* first slot of the open frame that is not written yet */
extern volatile u8 near spiraldrive_wobble_next_slot;
/* last measured envelope */
extern volatile u8 near spiraldrive_wobble_level;
/* positioning request of the SCSI handler to coroutine 1, kept in RAM because registers do not survive the stock yields */
extern volatile u8 near spiraldrive_position_request;
extern volatile u8 near spiraldrive_position_inward;
extern volatile u16 near spiraldrive_position_magnitude;
/* 1 when the request ended with a position packet */
extern volatile u8 near spiraldrive_position_result;
/* 1 while the C4 stream belongs to Q_WOBBLE, which samples the wobble, and 0 for READ */
extern volatile u8 near spiraldrive_stream_wobble;
/* timer tick at the start of the Q packet wait of a positioning request */
extern volatile u8 near spiraldrive_position_q_tick;
/* lead-in time of the last inward step with a Q packet as BCD minute, second and frame, 0xffffffff outside the lead-in */
extern volatile u32 near spiraldrive_position_q_time;
/* capture restart state of the frame event */
/* 1 from a frame whose subcode slot is out of step with its block until the capture is armed again */
extern volatile u8 near spiraldrive_capture_sync_lost;
/* 1 once the stream has armed again, which queues the warm-up as blank frames */
extern volatile u8 near spiraldrive_capture_restarted;
/* ring block the DMA writes at the frame event, which the controller also reports as the subcode slot while subcode sync is steady, and where an arm starts */
extern volatile u16 near spiraldrive_capture_block;
/* 1 from the idle stop, which leaves the stream marker with the stock scheduler on coroutine 1, until the C4 media coroutine starts again */
extern volatile u8 near spiraldrive_idle_stopped;
/* 1 once the wake-up of a REWIND has homed the pickup */
extern volatile u8 near spiraldrive_pickup_homed;
extern volatile u8 xdata firmware_controller_port_8002;
extern volatile u8 xdata firmware_controller_port_8003;
extern volatile u8 xdata firmware_controller_port_8004;
extern volatile u8 xdata firmware_controller_port_8005;
extern volatile u8 xdata firmware_controller_port_8006;
extern volatile u8 xdata firmware_controller_port_8007;
extern volatile u8 xdata firmware_controller_port_8008;
extern volatile u8 xdata firmware_controller_port_8009;
extern volatile u8 xdata firmware_controller_port_800b;
extern volatile u8 xdata firmware_controller_port_800c;
extern volatile u8 xdata firmware_controller_port_800d;
extern volatile u8 xdata firmware_controller_port_800e;
extern volatile u8 xdata firmware_controller_port_8010;
extern volatile u8 xdata firmware_controller_port_8011;
extern volatile u8 xdata firmware_controller_port_8012;
extern volatile u8 xdata firmware_controller_port_8018;
extern volatile u8 xdata firmware_controller_port_8019;
extern volatile u8 xdata firmware_controller_port_801a;
extern volatile u8 xdata firmware_controller_port_801b;
extern volatile u8 xdata firmware_controller_port_801c;
extern volatile u8 xdata firmware_controller_port_801d;
extern volatile u8 xdata firmware_controller_port_801f;
extern volatile u8 xdata firmware_controller_port_8020;
extern volatile u8 xdata firmware_controller_port_8021;
extern volatile u8 xdata firmware_controller_port_8022;
extern volatile u8 xdata firmware_controller_port_802d;
extern volatile u8 xdata firmware_controller_port_8051;
extern volatile u8 xdata firmware_controller_port_8056;
extern volatile u8 xdata firmware_controller_port_805e;
extern volatile u8 near firmware_next_session_lead_in_minute;
extern volatile u8 near firmware_q_packet_capture_result;
extern volatile u8 near firmware_controller_profile_flags;
extern volatile u8 near firmware_controller_channel1_value;
extern volatile u8 near firmware_controller_channel2_value;
extern volatile u8 near firmware_controller_port_80a6_shadow;
extern volatile u8 near firmware_radial_model_flags;
extern volatile u16 near firmware_controller_calibration_status;
extern volatile u8 near firmware_controller_port_setup_flags;
extern volatile u8 near firmware_acquisition_distance_retry_count;
extern volatile u8 near firmware_media_state1_retry_count;
extern volatile u8 near firmware_three_byte_packet_capture_result;
extern volatile u8 near firmware_controller_port_809d_shadow;
extern volatile u8 near firmware_controller_port_809f_shadow;
extern volatile u8 near firmware_disc_read_speed_limit;
extern volatile u8 near firmware_read_speed_probe_flags;
extern volatile u16 near firmware_move_cached_distance;
extern volatile u8 near firmware_move_cached_direction;
extern volatile u8 near firmware_move_cached_class;
extern volatile u8 near firmware_move_cached_mode;
extern volatile u32 near firmware_radial_model_refined_scale;
extern volatile u8 near firmware_acquisition_previous_error;
extern volatile u8 near firmware_acquisition_repeated_error_flags;
extern volatile u8 near firmware_acquisition_retry_count;
extern volatile u8 near firmware_move_failure_count;
extern volatile u8 near firmware_acquisition_position_match_count;
extern volatile u8 huge firmware_controller_port_80f8;
extern const volatile u8 huge firmware_raw_read_sense_keys[20];
extern const volatile u16 huge firmware_raw_read_sense_codes[20];

/* keep SFR declarations here because Keil does not export their symbols */
sbit firmware_external_interrupt0_pending = 0x88 ^ 1;
sfr firmware_timer0_low = 0x8a;
sfr firmware_timer0_high = 0x8c;
sbit firmware_p1_t0 = 0x90;
sbit firmware_p1_t1 = 0x91;
/* active-low mechanical home input, sampled directly so brief assertions are not lost to debounce */
sbit firmware_pickup_home_input = 0x92;
sbit firmware_external_interrupt0_enabled = 0xa8 ^ 0;
sbit firmware_interrupts_enabled = 0xa8 ^ 7;
sbit firmware_p3_rxd = 0xb0;
sbit firmware_p3_txd = 0xb1;
/* sampled input that carries the monitor signal selected in front-end register E2 */
sfr firmware_sampled_input_db = 0xdb;
/* bit 7 starts free-running conversion, the low bits select the converted inputs */
sfr firmware_sampler_control = 0xe1;
sfr firmware_b = 0xf0;
/* bit 3 marks a converted DB sample */
sfr firmware_sampler_ready = 0xf1;

#endif
