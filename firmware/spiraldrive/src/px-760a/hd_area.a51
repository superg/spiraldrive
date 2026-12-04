$CASE
NAME HD_AREA
EXTRN ECODE (spiraldrive_force_hd_session??)
EXTRN ECODE (spiraldrive_hd_session??)
EXTRN ECODE (spiraldrive_limit_hd_read_speed??)
EXTRN ECODE (spiraldrive_hd_track_number??)
EXTRN ECODE (spiraldrive_hd_frames_per_revolution??)
PUBLIC hd_session_two?
PUBLIC hd_speed_probe?
PUBLIC hd_inner_zone?
PUBLIC hd_track_number?
PUBLIC hd_frames_per_revolution?
HD_AREA SEGMENT ECODE
RSEG HD_AREA

; DREAMCAST hooks of the stock CD code, each continues in stock code unless the forced second session applies

; stock BuildFullTocForAvailableSessions at RAM:e9dca9, the forced session continues at the stock next-session setup
hd_session_two?:
ECALL spiraldrive_force_hd_session??
JNZ hd_session_force
MOV R11,EDATA 0B22DH
EJMP 0E9DCADH
hd_session_force:
EJMP 0E9DD2AH

; stock call of the outer-disc read speed probe (RAM:e2f71c) in CD recognition at RAM:e9d4c2
hd_speed_probe?:
ECALL spiraldrive_limit_hd_read_speed??
JZ hd_speed_probe_stock
ERET
hd_speed_probe_stock:
EJMP 0E2F71CH

; stock call of the test for a pickup inside 42.5 mm (RAM:eb93fe) in the position decoder at RAM:ed76b7
hd_inner_zone?:
ECALL spiraldrive_hd_session??
JZ hd_inner_zone_stock
CLR A
ERET
hd_inner_zone_stock:
EJMP 0EB93FEH

; CD branch of the stock track number of the absolute frame in DR12 at RAM:ea1271, result in DR4
hd_track_number?:
MOV DR4,DR12
ECALL spiraldrive_hd_track_number??
INC DR4,#1
JE hd_track_number_stock
DEC DR4,#1
SUB DR60,#8
POP DR12
ERET
hd_track_number_stock:
MOV DR0,#04BH
EJMP 0EA1275H

; CD branch of the stock frames per revolution at the absolute frame in DR12 at RAM:ea116c, result in WR6
hd_frames_per_revolution?:
MOV DR4,DR12
ECALL spiraldrive_hd_frames_per_revolution??
CMP WR6,#0
JE hd_frames_per_revolution_stock
SUB DR60,#6
POP DR12
ERET
hd_frames_per_revolution_stock:
CMP DR12,#0
JSL hd_frames_per_revolution_negative
EJMP 0EA1172H
hd_frames_per_revolution_negative:
EJMP 0EA11BCH
END
