#include "c4_acquisition.h"
#include "c4_handler.h"
#include "wobble.h"



/* stock routines of this firmware without a 5224 counterpart */
void call_position_select_tracking_operating_code(void);
void call_acq_clear_port_0088_bit3(void);
void call_acq_set_port_0088_bit3(void);


/* the stock acquisition target that stands for the current position */
#define ACQUISITION_TARGET_CURRENT 0x10000000


/* configure tracking without waiting for or interpreting a position packet, like the start of stock RAM:eb134c */
static void configure_tracking(void) reentrant
{
    firmware_acquisition_error = 0;
    call_position_reset_controller_ports();
    /* selects the operating code and takes the refined radial scale, as the 5224 payload does inline */
    call_position_select_tracking_operating_code();
    /* the stock radial state maps the acquisition target, which C4 does not have, so it runs with the current position */
    /* the routine yields, so the target of the stock code is kept in memory and put back */
    spiraldrive_acquisition_target = firmware_acquisition_target;
    firmware_acquisition_target = ACQUISITION_TARGET_CURRENT;
    call_position_initialize_radial_state();
    firmware_acquisition_target = spiraldrive_acquisition_target;
    firmware_acquisition_low_position_adjusted = 0;
    firmware_acquisition_negative_position = 0;
    firmware_current_q_position_flags &= 0xfe;

    call_position_apply_channels1_through3();
    firmware_drive_control_state = 1;
    firmware_acquisition_target_nudge_pending = 0;
    firmware_b = 0;
    firmware_acquisition_tolerance_flags &= 0xfe;
}


void spiraldrive_process_c4_acquisition(void) reentrant
{
    u8 serviced = 0;

    call_acq_reset_eight_channel();
    if(firmware_controller_operating_mode != 0)
        firmware_controller_mode_flags &= 0xfeff;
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
    call_acq_clear_port_0088_bit3();

    firmware_acquisition_in_progress = 1;
    firmware_acquisition_alternate_path = 1;
    call_acq_select_operating_code();
    configure_tracking();
    call_acq_configure_alternate();
    call_acq_apply_operating_code();
    call_acq_reset_ports();
    call_acq_apply_conditional_ports();
    call_acq_prepare_command_0e();
    firmware_eight_channel_capture_flags |= 8;
    firmware_acquisition_in_progress = 0;
    /* after the stock measurements above, which select their own monitor and restore the default */
    start_wobble_capture();

    /* keep controller calibration serviced while the raw DMA producer runs */
    while(firmware_acquisition_cancel_requested == 0 && firmware_raw_read_state == 3 && firmware_raw_queue_control != 4)
    {
        sample_wobble();
        call_acq_service_eight_channel();
        call_acq_service_command_0e();
        /* stock sets the bit again on the second service pass */
        if(serviced == 1)
            call_acq_set_port_0088_bit3();
        if(serviced < 2)
            ++serviced;
        call_acq_yield1();
    }
    stop_wobble_capture();
    firmware_acquisition_cancel_requested = 0;
    call_acq_finalize_eight_channel();
}
