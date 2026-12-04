#include "raw_capture.h"
#include "c4_handler.h"
#include "wobble.h"



/* frames after arming that the controller needs before its cursors describe a complete frame, the count the stock arm loads for this format, */
/* which also puts the block being written this many ahead of the next descriptor */
#define CAPTURE_WARMUP 4
/* the transfer reads main data and C2 this far into the block of their cursor */
#define MAIN_TRANSFER_OFFSET FIRMWARE_RAW_MAIN_TRANSFER_OFFSET
#define C2_TRANSFER_OFFSET FIRMWARE_RAW_C2_TRANSFER_OFFSET
/* a blank frame, zero main data with every C2 bit set, in the wobble ring, which a READ stream leaves unused */
#define BLANK_MAIN SPIRALDRIVE_WOBBLE_RING
#define BLANK_MAIN_SIZE (MAIN_TRANSFER_OFFSET + SPIRALDRIVE_C4_DATA_SIZE)
#define BLANK_C2 (BLANK_MAIN + BLANK_MAIN_SIZE)
#define BLANK_C2_SIZE (C2_TRANSFER_OFFSET + SPIRALDRIVE_C4_C2_SIZE)


void start_raw_capture(void) reentrant
{
    volatile u8 far *blank = (volatile u8 far *)(BLANK_MAIN + SPIRALDRIVE_CONTROLLER_BUFFER_CPU_OFFSET);
    u16 i;

    /* reserve a zero slot for unavailable SUB or SUBQ in the gap before the Q ring */
    call_clear_controller_buffer(firmware_raw_subcode_buffer_base + firmware_raw_ring_size * SPIRALDRIVE_C4_SUB_SIZE, SPIRALDRIVE_C4_SUB_SIZE);
    /* a Q_WOBBLE stream transfers neither part of the blank frame and keeps its wobble records there */
    if(spiraldrive_stream_wobble == 0)
        for(i = 0; i < BLANK_MAIN_SIZE + BLANK_C2_SIZE; ++i)
            blank[i] = i < BLANK_MAIN_SIZE ? 0 : 0xff;
    spiraldrive_capture_sync_lost = 0;
    spiraldrive_capture_restarted = 0;
    spiraldrive_capture_block = firmware_raw_producer_cursor;
    /* the stock routine stops the DMA so the next controller event arms it at spiraldrive_capture_block */
    call_initialize_capture_state();
}


void process_c4_read_event(void) reentrant
{
    u16 slot;
    u16 q_slot;
    u16 producer_cursor;
    u8 out_of_step;
    u8 restart = 0;

    if((firmware_raw_read_options & SPIRALDRIVE_C4_STREAM_MARKER) == 0 || firmware_raw_read_state != 3)
    {
        call_stock_read_event();
        return;
    }

    firmware_controller_countdown = 0x7d;
    if(firmware_main_cursor_initialized != 0)
    {
        firmware_controller_port_8005_shadow = 0;
        firmware_controller_port_8005 = 0;
        firmware_main_cursor_initialized = 0;
        return;
    }
    if(firmware_raw_pipeline_state == 5)
    {
        /* the stock routine arms the DMA buffers at the producer cursor without waiting for a Q address, so it runs with the block of this arm there, */
        /* masked so no other interrupt sees that cursor */
        firmware_interrupts_enabled = 0;
        producer_cursor = firmware_raw_producer_cursor;
        firmware_raw_producer_cursor = spiraldrive_capture_block;
        call_arm_capture();
        firmware_raw_producer_cursor = producer_cursor;
        firmware_interrupts_enabled = 1;
        return;
    }
    if(firmware_raw_pipeline_state == 6)
    {
        firmware_controller_port_8005_shadow = 0x87;
        firmware_controller_port_8005 = 0x87;
        firmware_raw_pipeline_state = 7;
        return;
    }
    if(firmware_raw_pipeline_state != 7)
        return;

    /* the controller reports the next subchannel slot, 0xffff means no completed slot, */
    /* and with steady subcode sync the slot is the number of the block being written */
    slot = (u16)firmware_controller_port_801d << 8;
    slot |= firmware_controller_port_801c;
    out_of_step = slot != spiraldrive_capture_block;
    spiraldrive_capture_block = (spiraldrive_capture_block + 1) & firmware_raw_ring_mask;

    if(firmware_raw_capture_warmup != 0)
    {
        /* an arm without steady subcode sync leaves the main frames at a random phase against subcode and is repeated */
        if(out_of_step != 0)
            spiraldrive_capture_sync_lost = 1;
        --firmware_raw_capture_warmup;
        /* keep the wobble frame clock running so the first queued frame has a measured period */
        close_wobble_frame();
        /* stock discards the warm-up of a new stream, a restart queues blank frames so the block stays ahead of the descriptor by the warm-up */
        if(spiraldrive_capture_restarted == 0)
            return;
        firmware_raw_controller_slot = firmware_raw_ring_size;
        q_slot = 0xffff;
        firmware_raw_auxiliary_buffer_cursor = BLANK_C2;
        firmware_raw_main_buffer_cursor = BLANK_MAIN;
    }
    else
    {
        q_slot = (u16)firmware_controller_port_8020 << 8;
        q_slot |= firmware_controller_port_801f;
        if(q_slot != 0xffff)
            q_slot = (u16)(q_slot - 1) & firmware_raw_ring_mask;
        firmware_raw_auxiliary_buffer_cursor = firmware_controller_port_8019;
        firmware_raw_auxiliary_buffer_cursor |= (u32)firmware_controller_port_801a << 8;
        firmware_raw_auxiliary_buffer_cursor |= (u32)firmware_controller_port_801b << 16;
        firmware_raw_main_buffer_cursor = firmware_controller_port_800b;
        firmware_raw_main_buffer_cursor |= (u32)firmware_controller_port_800c << 8;
        firmware_raw_main_buffer_cursor |= (u32)firmware_controller_port_800d << 16;

        /* a loss of subcode sync leaves the main frames at a random phase against subcode, so every frame from there selects the zero slot */
        /* and the capture is armed again like a new stream once the controller completes slots again */
        if(out_of_step != 0 || spiraldrive_capture_sync_lost != 0)
        {
            spiraldrive_capture_sync_lost = 1;
            restart = slot != 0xffff;
            firmware_raw_controller_slot = firmware_raw_ring_size;
        }
        else
            firmware_raw_controller_slot = (u16)(slot - 1) & firmware_raw_ring_mask;

        /* the descriptor sequence is the pipeline target, so the transfer finds the wobble record by the same ring slot */
        close_wobble_frame();
    }

    /* retain main/C2 even when the descriptor must select the zero subcode slot */
    call_alternate_step_build_descriptor(0, 0);
    /* queue the independently observed Q slot without decoding or aligning its contents */
    firmware_raw_descriptor_scratch.c4_subq_slot = q_slot;
    call_alternate_step_enqueue_descriptor();
    /* a stock speed change holds the pickup at this address, so keep it near the disc start instead of counting frames past the recorded area */
    firmware_raw_pipeline_target = (firmware_raw_pipeline_target + 1) & firmware_raw_ring_mask;
    if(firmware_raw_queue_count >= firmware_raw_ring_high_water)
    {
        call_alternate_helper_initialize_cursors();
        firmware_raw_queue_control = 4;
    }
    else if(restart != 0)
    {
        /* arm at the block after the one of this frame, which no queued frame uses */
        spiraldrive_capture_sync_lost = 0;
        spiraldrive_capture_restarted = 1;
        spiraldrive_capture_block = (firmware_raw_producer_cursor + CAPTURE_WARMUP) & firmware_raw_ring_mask;
        call_initialize_capture_state();
    }
}
