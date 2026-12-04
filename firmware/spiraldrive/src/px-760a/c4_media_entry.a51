$CASE
NAME C4_MEDIA_ENTRY

EXTRN ECODE (handle_scsi_opcode_c4??)
EXTRN ECODE (spiraldrive_run_c4_media_coroutine1??)
EXTRN ECODE (spiraldrive_run_position_coroutine1??)
PUBLIC spiraldrive_c4_command_entry?
PUBLIC spiraldrive_c4_media_coroutine1_entry?
PUBLIC spiraldrive_position_coroutine1_entry?

C4_MEDIA_ENTRY SEGMENT ECODE
RSEG C4_MEDIA_ENTRY

; The command processor runs no admission before a handler on this firmware. Stock handlers call CheckCommandAdmission
; themselves, which reports unit attention and, with the D8 table byte, a medium that is not ready. CD-only commands answer
; DVD media (RAM:00b240 nonzero) with the illegal opcode handler.
spiraldrive_c4_command_entry?:
MOV WR6,EDATA 0B240H
CMP WR6,#0
JNE spiraldrive_c4_command_reject
ECALL 0EF16B8H
JZ spiraldrive_c4_command_done
ECALL handle_scsi_opcode_c4??
spiraldrive_c4_command_done:
ERET
spiraldrive_c4_command_reject:
EJMP 0EF730BH

; A task entry has no caller. C handles C4 state 2 and returns only when another media state needs the stock media loop,
; whose CD loop top RAM:e617f1 reads only R15, which 0FFH makes it treat like a new state.
spiraldrive_c4_media_coroutine1_entry?:
ECALL spiraldrive_run_c4_media_coroutine1??
MOV R15,#0FFH
EJMP 0E617F1H

; a positioning request runs its stock move on the media task, then continues as the C4 media coroutine
spiraldrive_position_coroutine1_entry?:
ECALL spiraldrive_run_position_coroutine1??
MOV R15,#0FFH
EJMP 0E617F1H

END
