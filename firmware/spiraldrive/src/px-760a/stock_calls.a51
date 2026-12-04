$case
NAME STOCK_CALLS
PUBLIC call_stock_read_event?
PUBLIC call_stock_no_sense?
PUBLIC call_stock_set_sense?
PUBLIC call_stock_yield0?
PUBLIC call_acq_yield1?
PUBLIC call_alternate_raw_read_yield2?
PUBLIC call_raw_range_update_progress?
PUBLIC call_raw_range_reset_queue?
PUBLIC call_raw_range_initialize_coroutine1?
PUBLIC call_raw_range_initialize_coroutine2?
PUBLIC call_raw_range_poll_host_transfer?
PUBLIC call_prepare_raw_batch?
PUBLIC call_count_raw_batch?
PUBLIC call_configure_ata_data_transfer_status?
PUBLIC call_start_raw_batch_transfer?
PUBLIC call_start_component_transfer?
PUBLIC call_stock_initialize_raw_read_speed?
PUBLIC call_alternate_step_build_descriptor?
PUBLIC call_clear_controller_buffer?
PUBLIC call_alternate_step_enqueue_descriptor?
PUBLIC call_alternate_helper_initialize_cursors?
PUBLIC call_initialize_capture_state?
PUBLIC call_arm_capture?
PUBLIC call_acq_reset_eight_channel?
PUBLIC call_acq_set_operating_enable?
PUBLIC call_acq_select_operating_code?
PUBLIC call_acq_clear_port_0088_bit3?
PUBLIC call_acq_set_port_0088_bit3?
PUBLIC call_acq_configure_alternate?
PUBLIC call_acq_apply_operating_code?
PUBLIC call_acq_reset_ports?
PUBLIC call_acq_apply_conditional_ports?
PUBLIC call_acq_prepare_command_0e?
PUBLIC call_acq_service_eight_channel?
PUBLIC call_acq_service_command_0e?
PUBLIC call_acq_finalize_eight_channel?
PUBLIC call_position_reset_controller_ports?
PUBLIC call_position_select_tracking_operating_code?
PUBLIC call_position_select_operating_code?
PUBLIC call_select_operating_code_for_position?
PUBLIC call_position_initialize_radial_state?
PUBLIC call_position_apply_channels1_through3?
PUBLIC call_restore_controller_d6?
PUBLIC call_controller_power_up?
PUBLIC call_initialize_controller_operating_state?
PUBLIC call_stop_and_home_pickup?
PUBLIC call_move_stock_set_channel?
PUBLIC call_move_stock_jump_in_chunks?
PUBLIC call_move_stock_scaled_radial?
PUBLIC call_acquire_q_packet?
PUBLIC call_acquire_disc_read_position?
PUBLIC call_start_recognition?
PUBLIC call_stock_square_root?
; Stock firmware of the PX-760A and PX-755A. Every stock routine yields through the kernel with RotateReadyQueue (RAM:f203b3)
; and WR6 = 0, which saves DR12 and returns in the task that called it.
ROTATE_READY_QUEUE EQU 0F203B3H
START_TASK EQU 0F200E5H
TERMINATE_TASK EQU 0F201F6H
; stock task control blocks, entry far pointer high word at +12H and low word at +14H
MEDIA_TASK EQU 0F497H
RAW_PIPELINE_TASK EQU 0F4F1H
READ_CONTROL_TASK EQU 0F50FH
; A near stock routine cannot be called from another bank, so it returns through a stock ERET of its own bank, which returns
; to the far caller. LCALL stores the low byte of its return address first. B is scratch in stock calls and carries no argument
; of these routines.
STOCK_ERET_E4 EQU 0E4C7D4H
STOCK_ERET_EB EQU 0EB1744H
CALL_NEAR MACRO routine, bank_eret
MOV R10,#BYTE0 (bank_eret)
PUSH R10
MOV R10,#BYTE1 (bank_eret)
PUSH R10
EJMP routine
ENDM
STOCK_CALLS SEGMENT ECODE
RSEG STOCK_CALLS
call_stock_read_event?: EJMP 0E4B3B5H
call_stock_no_sense?: EJMP 0EF708CH
; SetSenseData takes the sense key in ACC and ASC/ASCQ in WR6, and clears the information bytes
call_stock_set_sense?: EJMP 0EF701CH
call_stock_yield0?:
call_acq_yield1?:
call_alternate_raw_read_yield2?:
XRL WR6,WR6
EJMP ROTATE_READY_QUEUE
; the stock D8 caller clears the transfer errors, the error position and the track packet mapping bit before the update
call_raw_range_update_progress?:
CLR A
MOV EDATA 0F5D3H,R11
MOV EDATA 0F5D4H,R11
MOV EDATA 0F5D5H,R11
MOV WR6,#0
MOV WR4,#0
MOV EDATA 01D8EH,DR4
CLR 22H.0
EJMP 0E9B83BH
call_raw_range_reset_queue?: EJMP 0E4C777H
; start a stock task at the payload entry in DR4 with start code 0, the task keeps its stock entry for later stock starts
call_raw_range_initialize_coroutine1?:
MOV WR8,#MEDIA_TASK
SJMP restart_task
; entry 0 stops the stock raw read pipeline task and resets its queue, like the 5224 idle coroutine 2
call_raw_range_initialize_coroutine2?:
CMP DR4,#0
JNE start_raw_pipeline
EJMP 0E4C753H
start_raw_pipeline:
MOV WR8,#RAW_PIPELINE_TASK
restart_task:
PUSH DR4
PUSH WR8
MOV WR6,WR8
ECALL TERMINATE_TASK
POP WR8
POP DR4
MOV WR0,@WR8+12H
MOV WR2,@WR8+14H
PUSH DR0
PUSH WR8
MOV @WR8+12H,WR4
MOV @WR8+14H,WR6
MOV WR6,WR8
CLR A
ECALL START_TASK
POP WR8
POP DR0
MOV @WR8+12H,WR0
MOV @WR8+14H,WR2
ERET
call_raw_range_poll_host_transfer?: EJMP 0E9A5BBH
call_prepare_raw_batch?: EJMP 0E9B961H
call_count_raw_batch?: EJMP 0E9B718H
; stores nothing itself, callers store the ATA transfer flags at RAM:00b211 first
call_configure_ata_data_transfer_status?: EJMP 0EF0000H
; StartBatchedRawReadHostTransferFromSecondaryCursor, returns once the host took the batch
call_start_raw_batch_transfer?: EJMP 0ED06B8H
; the transfer start of the stock raw pipeline takes the block length in WR6, adds the batch count to the completed count and
; returns once the host took the components
call_start_component_transfer?: EJMP 0EFE494H
call_stock_initialize_raw_read_speed?: EJMP 0ED1D25H
; the raw buffer branch of the descriptor build, status in WR6 and mode in ACC
call_alternate_step_build_descriptor?: CALL_NEAR 0E4AF8CH, STOCK_ERET_E4
; C251 passes buffer_address in DR4 and byte_count in DR0, matching stock
call_clear_controller_buffer?:
CLR A
EJMP 0EFCDA9H
; the enqueue takes the near address of the descriptor scratch in DR0
call_alternate_step_enqueue_descriptor?:
MOV WR2,#01CF3H
MOV WR0,#0
EJMP 0EF9D8FH
call_alternate_helper_initialize_cursors?: EJMP 0E4C88EH
call_initialize_capture_state?: CALL_NEAR 0E4CA28H, STOCK_ERET_E4
call_arm_capture?: CALL_NEAR 0E4CAFAH, STOCK_ERET_E4
call_acq_reset_eight_channel?: EJMP 0E6C45CH
call_acq_set_operating_enable?: EJMP 0E91D9CH
call_acq_select_operating_code?: EJMP 0E7C207H
call_acq_clear_port_0088_bit3?: EJMP 0ECE9EDH
call_acq_set_port_0088_bit3?: EJMP 0ECE9CBH
call_acq_configure_alternate?: EJMP 0E9253DH
call_acq_apply_operating_code?: EJMP 0E92456H
call_acq_reset_ports?: EJMP 0ECEA49H
call_acq_apply_conditional_ports?: EJMP 0E61EF0H
call_acq_prepare_command_0e?: EJMP 0E6C856H
call_acq_service_eight_channel?: EJMP 0E6C53BH
call_acq_service_command_0e?: EJMP 0E6C8E5H
call_acq_finalize_eight_channel?: EJMP 0E6C688H
call_position_reset_controller_ports?: EJMP 0E92936H
; operating code and refined radial scale of the position acquisition start, extracted from it in this firmware
call_position_select_tracking_operating_code?: EJMP 0E7DF9BH
; SelectAndApplyOperatingCodeForMediaState takes the settle request in ACC
call_position_select_operating_code?: EJMP 0EB18FEH
; SelectAndConfigureOperatingCodeForThreshold takes the position in DR4
call_select_operating_code_for_position?: EJMP 0E7BD4DH
; InitializeReadAcquisitionRadialState, yields
call_position_initialize_radial_state?: CALL_NEAR 0EB180CH, STOCK_ERET_EB
call_position_apply_channels1_through3?: EJMP 0ECE5FFH
call_restore_controller_d6?: EJMP 0EE0945H
; powers the controller blocks up for CD, as the stock wake-up does after a spin-down
call_controller_power_up?: EJMP 0E9C6B8H
call_initialize_controller_operating_state?: EJMP 0E40AADH
; the stock drive-control reset past its exit for a stopped drive, which stops and homes the pickup unless RAM:009ecb bit 1
; is set, yields
call_stop_and_home_pickup?: EJMP 0E4076DH
; SetIndexedControllerChannelValue takes the channel in ACC and the value in R7
call_move_stock_set_channel?: EJMP 0ECE4C2H
; MovePickupByDistanceInChunks takes the inward flag in ACC and the magnitude in WR6, yields
call_move_stock_jump_in_chunks?: EJMP 0E72675H
; MovePickupByScaledRadialDelta takes the inward flag in ACC and the magnitude in WR6, yields
call_move_stock_scaled_radial?: EJMP 0E74777H
; AcquireAndValidateReadPositionPacket waits out RAM:00a706 for a Q packet and returns 1 in ACC, yields
call_acquire_q_packet?: EJMP 0EB1B07H
; AcquireDiscReadPosition moves to the target at RAM:009ee6 and returns 1 in ACC, yields
call_acquire_disc_read_position?: EJMP 0EB134CH
; the read control task runs stock disc recognition from start code 10, on the media task, and the steps after it
call_start_recognition?:
MOV WR6,#READ_CONTROL_TASK
ECALL TERMINATE_TASK
MOV WR6,#READ_CONTROL_TASK
MOV A,#10
EJMP START_TASK
; integer square root of DR4 in WR6
call_stock_square_root?: EJMP 0EC3CD0H
END
