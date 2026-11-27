#include "c4_acquisition.h"
#include "c4_handler.h"
#include "wobble.h"



#define SLED_CHANNEL_MODE_AFTER_JUMP 4


/* the stock acquisition target that stands for the current position */
#define ACQUISITION_TARGET_CURRENT 0x10000000


/* configure tracking without waiting for or interpreting a position packet */
static void configure_tracking(void) reentrant
{
    firmware_acquisition_error = 0;
    call_position_set_p1_bits();
    firmware_p1_t1 = 1;
    firmware_p1_t0 = 1;
    call_position_reset_controller_ports();
    call_position_select_operating_code(1);
    if(firmware_radial_model_refined_scale != 0 && (firmware_radial_model_flags & 4) != 0)
        firmware_radial_model_scale = firmware_radial_model_refined_scale;
    /* the stock radial state maps the acquisition target, which C4 does not have, so it runs with the current position */
    /* the routine yields, so the target of the stock code is kept in memory and put back */
    spiraldrive_acquisition_target = firmware_acquisition_target;
    firmware_acquisition_target = ACQUISITION_TARGET_CURRENT;
    call_position_initialize_radial_state();
    firmware_acquisition_target = spiraldrive_acquisition_target;
    firmware_acquisition_low_position_adjusted = 0;
    firmware_acquisition_negative_position = 0;
    call_move_stock_write_port(0x80d0, 0);
    call_move_stock_write_port(0x80d3, 0);

    call_position_apply_channels1_through3();
    firmware_drive_control_state = 1;
    firmware_acquisition_target_nudge_pending = 0;
    firmware_b = 0;
    firmware_acquisition_tolerance_flags &= 0xfe;
    call_position_configure_ports();
}


void spiraldrive_process_c4_acquisition(void) reentrant
{
    firmware_startup_acquisition_pending = 0;
    call_acq_update_measurement();
    call_acq_reset_eight_channel();
    if(firmware_controller_operating_mode != 0)
        firmware_controller_mode_flags &= 0xfb;
    firmware_acquisition_tolerance_flags &= 0xfc;
    /* recordable media use the stock ATIP operating mode, which follows the wobble across blank groove, */
    /* its operating-code selection ignores the C4 ceiling and selects 4x from selection value 4 like the stock PMA read */
    if(firmware_media_mode != 0)
    {
        firmware_operating_code_selection = 4;
        call_acq_set_operating_enable(1);
    }
    else if(firmware_controller_operating_mode == 1)
        call_acq_set_operating_enable(0);

    firmware_acquisition_in_progress = 1;
    firmware_acquisition_alternate_path = 1;
    call_acq_select_operating_code();
    configure_tracking();
    call_acq_configure_alternate();
    call_acq_apply_operating_code();
    call_acq_reset_ports();
    call_acq_apply_conditional_ports();
    call_acq_update_measurement();
    call_acq_prepare_command_0e();
    /* stock leaves this sled channel mode after every pickup jump and reads with it, while the channel profile of a speed change or wake-up loads the mode */
    /* where the lens leads the sled by about 1500 frames at 8x and a tracking loss at a ring throws the stream back about 3500 */
    call_move_stock_write_port(0x80a5, SLED_CHANNEL_MODE_AFTER_JUMP);
    firmware_eight_channel_capture_flags |= 8;
    firmware_command_0e_capture_flags |= 0x10;
    firmware_acquisition_in_progress = 0;
    /* after the stock measurements above, which select their own monitor and restore the default */
    start_wobble_capture();

    /* keep controller calibration serviced while the raw DMA producer runs */
    while(firmware_acquisition_cancel_requested == 0 && firmware_raw_read_state == 3 && firmware_raw_queue_control != 4)
    {
        sample_wobble();
        call_acq_service_eight_channel();
        call_acq_service_command_0e();
        call_acq_yield1();
    }
    stop_wobble_capture();
    firmware_acquisition_cancel_requested = 0;
    call_acq_finalize_eight_channel();
}
