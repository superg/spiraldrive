$CASE
NAME HD_AREA
PUBLIC hd_home_offset?
PUBLIC hd_issue_move?
PUBLIC hd_session_two?
PUBLIC spiraldrive_restore_cd_radial_model?
HD_AREA SEGMENT ECODE
RSEG HD_AREA

; DREAMCAST keeps its state in stock variables: the multisession flag with session boundary 45000 enables
; the HD area, pitch 1073 marks the loaded HD model with its shifted home, and 16C0..16C7 hold the
; calibrated CD model meanwhile

; HD spiral fitted to the 25.0 mm frame-0 anchor: 822.8 mm/s, 1073 nm, sled scale for 1.2 um
hd_seed_model:
MOV WR4,#0
MOV WR6,#53923
MOV EDATA 00CF5H,DR4
MOV WR6,#1073
MOV EDATA 00CF9H,WR6
MOV WR6,#6711
MOV EDATA 01000H,WR6
RET

hd_restore_model:
MOV DR4,EDATA 016C0H
MOV EDATA 00CF5H,DR4
MOV WR6,EDATA 016C4H
MOV EDATA 00CF9H,WR6
MOV WR6,EDATA 016C6H
MOV EDATA 01000H,WR6
RET

; A is nonzero while the forced second session is in the TOC
hd_enabled:
MOV R11,EDATA 012BEH
ANL A,#4
JZ hd_enabled_done
MOV DR4,EDATA 012CCH
MOV WR2,#45000
MOV WR0,#0
CMP DR4,DR0
JE hd_enabled_done
CLR A
hd_enabled_done:
RET

; A is nonzero while a C4 DREAMCAST enable command executes
hd_enabling:
JNB 28H.6,hd_enabling_no
MOV R11,EDATA 00B0AH
CJNE A,#0C4H,hd_enabling_no
MOV R11,EDATA 00B0BH
CJNE A,#3,hd_enabling_no
MOV R11,EDATA 00B11H
CJNE A,#1,hd_enabling_no
RET
hd_enabling_no:
CLR A
RET

; an area change loads the other model and runs the stock recovery, which homes with the servo off
; and restarts the controller, the outward steps after home are cut short with the servo on,
; then the radial table follows the model
hd_enter_hd:
MOV WR6,EDATA 00CF9H
CMP WR6,#1073
JE hd_enter_seed
MOV EDATA 016C4H,WR6
MOV DR4,EDATA 00CF5H
MOV EDATA 016C0H,DR4
MOV WR6,EDATA 01000H
MOV EDATA 016C6H,WR6
hd_enter_seed:
LCALL hd_seed_model
SJMP hd_enter_recover
hd_enter_sd:
LCALL hd_restore_model
hd_enter_recover:
ECALL 0FB094BH
ECALL 0FCE645H
RET

; with the HD model loaded, home ends 550 sled steps outward at the start of the HD area, the model takes
; that point as its origin, link in FD for the native near motor call
hd_home_offset?:
MOV WR6,EDATA 00CF9H
CMP WR6,#1073
JNE hd_home_plain
; stock disc recognition holds 0FAE at 3 and starts over in the SD area with the CD model
MOV R11,EDATA 00FAEH
CJNE A,#3,hd_home_step
LCALL hd_enabling
JNZ hd_home_step
LCALL hd_restore_model
SJMP hd_home_plain
hd_home_step:
CLR A
MOV EDATA 01130H,R11
MOV EDATA 01131H,R11
MOV WR6,#550
LCALL 0FD89ADH
MOV WR2,#0849DH
MOV WR0,#1
CLR A
ECALL 0F8A7DCH
hd_home_plain:
MOV WR6,#0855H
EJMP 0FB0920H

; with DREAMCAST enabled, targets from frame 42000 belong to the HD area and lower ones to the SD area,
; a move toward the other area changes the area first and lets the caller measure the distance again
hd_issue_move?:
MOV WR6,EDATA 00CF9H
CMP WR6,#1073
JE hd_move_hd_model
LCALL hd_enabled
JZ hd_move_stock
MOV DR4,EDATA 00E3BH
MOV WR2,#42000
MOV WR0,#0
CMP DR4,DR0
JSL hd_move_stock
; lead-in sentinels stay in the current area
MOV WR2,#0
MOV WR0,#0100H
CMP DR4,DR0
JSGE hd_move_stock
; stock recognition that outlives its enable command stays in the SD area, the refused move lets the
; acquisition run out of time
MOV R11,EDATA 00FAEH
CJNE A,#3,hd_move_enter
LCALL hd_enabling
JNZ hd_move_enter
EJMP 0FC87FCH
hd_move_enter:
LCALL hd_enter_hd
SJMP hd_move_again
hd_move_stock:
MOV WR6,EDATA 00EDEH
EJMP 0FC8709H
hd_move_hd_model:
LCALL hd_enabled
JZ hd_move_leave
MOV DR4,EDATA 00E3BH
MOV WR2,#0
MOV WR0,#0
CMP DR4,DR0
JSL hd_move_hd
MOV WR2,#42000
CMP DR4,DR0
JSGE hd_move_hd
hd_move_leave:
LCALL hd_enter_sd
hd_move_again:
MOV A,#03CH
MOV EDATA 01207H,R11
EJMP 0FC87FCH

; controller jumps of several tracks overrun in the HD area, so moves below 150 tracks step the sled toward
; a point 36 tracks before the target and play forward once within 1200 frames
hd_move_hd:
LCALL hd_seed_model
; the settle of a C4 DREAMCAST enable ends on a Q packet of the HD lead-in with 450 frames left for its TOC,
; every further sled move would risk the tracking pull-in, stock MOV A,#1 and RET report the position as reached
MOV R11,EDATA 00FAEH
CJNE A,#1,hd_move_position
MOV R11,EDATA 0125AH
ANL A,#8
JZ hd_move_position
LCALL hd_leadin_left
CMP WR6,#6676
JNC hd_move_position
CMP WR6,#450
JC hd_move_position
EJMP 0FC231FH
hd_move_position:
MOV WR6,EDATA 00EDEH
CMP WR6,#150
JC hd_short_move
EJMP 0FC8709H
hd_short_move:
MOV R11,EDATA 0125AH
ANL A,#8
JZ hd_program_area
LCALL hd_leadin_left
CMP WR6,#6676
JC hd_leadin_valid
MOV WR6,#1600
hd_leadin_valid:
CMP WR6,#1200
JNC hd_leadin_sled
EJMP 0FC87FCH
hd_leadin_sled:
SRL WR6
SRL WR6
SRL WR6
SRL WR6
SUB WR6,#36
SJMP hd_sled
hd_program_area:
MOV R11,EDATA 00EE3H
JNZ hd_behind
MOV DR4,EDATA 00EE5H
CMP DR4,#1200
JC hd_wait
MOV WR6,EDATA 00EDEH
CMP WR6,#46
JC hd_wait
SUB WR6,#36
SJMP hd_sled
; a target passed by less than 150 frames needs no sled: while the capture start is still 6 to 19 frames
; ahead the target moves two frames ahead of the pickup, otherwise one stock single-track jump goes back
hd_behind:
MOV DR4,EDATA 00EE5H
CMP DR4,#150
JNC hd_behind_sled
MOV DR4,EDATA 01598H
MOV DR0,EDATA 01235H
SUB DR4,DR0
CMP DR4,#6
JC hd_behind_jump
CMP DR4,#20
JNC hd_behind_jump
ADD DR0,#2
MOV EDATA 00E3BH,DR0
EJMP 0FC87FCH
hd_behind_jump:
MOV WR6,#1
MOV EDATA 00EDCH,WR6
EJMP 0FC87EAH
hd_behind_sled:
MOV WR6,EDATA 00EDEH
ADD WR6,#36
hd_sled:
MOV EDATA 00EDEH,WR6
EJMP 0FC87A3H
hd_wait:
EJMP 0FC87FCH

; WR6 = frames left to the program start in the HD lead-in, whose running time ends at F1:28:74,
; or 0FFFFH outside minutes 150 and 151
hd_leadin_left:
MOV R2,EDATA 01242H
MOV R3,#75
MUL R2,R3
MOV R1,EDATA 01243H
MOVZ WR6,R1
ADD WR2,WR6
MOV WR6,#2175
SUB WR6,WR2
MOV R11,EDATA 01241H
CJNE A,#151,hd_leadin_150
RET
hd_leadin_150:
ADD WR6,#4500
CJNE A,#150,hd_leadin_none
RET
hd_leadin_none:
MOV WR6,#0FFFFH
RET

; a C4 DREAMCAST enable in progress forces a second session whose program area starts at frame 45000,
; the stock boundary acquisition gives up on its first positioning error and the stock lead-in search steps
; the sled inward twice, so the ordinary acquisition settles inside the HD lead-in, 60 tracks before its end,
; and the stock session TOC loop reads on from there
hd_session_two?:
LCALL hd_enabling
JNZ hd_session_force
MOV R11,EDATA 00C88H
EJMP 0FBA5F5H
hd_session_force:
MOV WR4,#0
MOV WR6,#45000
MOV EDATA 012CCH,DR4
MOV WR6,#45150
MOV EDATA 012D0H,DR4
MOV R11,EDATA 012BEH
ORL A,#4
MOV EDATA 012BEH,R11
; phase 1 keeps the command waiting while the acquisition recovers as it does outside recognition
MOV A,#1
MOV EDATA 00FAEH,R11
PUSH R14
MOV R14,#3
hd_session_settle:
MOV WR4,#0
MOV WR6,#43900
MOV EDATA 00E3BH,DR4
CLR A
MOV EDATA 00E3FH,R11
MOV A,#4
MOV EDATA 00E44H,R11
ECALL 0FC818BH
DEC A
JZ hd_session_read
; a cancelled acquisition ends the attempts
MOV R11,EDATA 00E3FH
JNZ hd_session_search
DEC R14,#1
JNE hd_session_settle
; without a settled position the stock lead-in search starts from wherever the pickup is
hd_session_search:
POP R14
LCALL hd_session_setup
hd_session_stock:
EJMP 0FBA6B0H
hd_session_read:
POP R14
LCALL hd_session_setup
; the entry below is the one of a pressed disc
MOV R11,EDATA 01006H
ORL R11,EDATA 01008H
JNZ hd_session_stock
; LCALL stores the low byte of its return address first
LCALL hd_session_order
hd_session_order:
POP R7
POP R6
MOV WR4,#WORD0 hd_session_order
CMP R7,R4
JNE hd_session_stock
; stock FBA802 from its prologue to its Q loop at FBA877, without the lead-in search before it, the frame
; returns to FBA6B3 as from the LCALL at FBA6B0
MOV R7,#0B3H
PUSH R7
MOV R7,#0A6H
PUSH R7
PUSH WR14
CLR A
MOV EDATA 00E3FH,R11
MOV EDATA 01259H,R11
MOV EDATA 0FC18H,R11
MOV R11,EDATA 0FC24H
ANL A,#0FCH
MOV EDATA 0FC24H,R11
MOV WR4,#01000H
MOV WR6,#0
MOV EDATA 00E3BH,DR4
MOV A,#15
MOV EDATA 01203H,R11
XRL R15,R15
XRL R14,R14
EJMP 0FBA877H

; stock next-session setup from FBA66F
hd_session_setup:
MOV A,#3
MOV EDATA 00FAEH,R11
MOV R11,EDATA 012BEH
ORL A,#4
MOV EDATA 012BEH,R11
XRL R10,R10
MOV R6,EDATA 012C0H
MOV R7,#6
MUL R6,R7
MOV @WR6+0F2BCH,R10
MOV R7,EDATA 012C0H
MOV EDATA 0FC1BH,R7
MOV A,#2
MOV EDATA 012C9H,R11
MOV R15,#3
MOV A,#4
MOV EDATA 00E44H,R11
RET

; C entry: stock recognition starts from the CD model
spiraldrive_restore_cd_radial_model?:
MOV WR6,EDATA 00CF9H
CMP WR6,#1073
JNE hd_restore_done
LCALL hd_restore_model
hd_restore_done:
ERET
END
