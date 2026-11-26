# D8 negative-LBA, lead-in, and C2 analysis

This report applies to PX-W5224A firmware 1.04. Addresses refer to the main
program based at `RAM:f80000` and use the fixed 80251 language.

## D8 command contract

`HandleScsiOpcodeD8` at `RAM:fd6bfe` accepts only these CDB forms:

- `(CDB[1] & 0x1f) == 0`;
- `(CDB[11] & 0xfc) == 0`;
- CDB byte 10 is one of `0`, `1`, `2`, `3`, or `8`.

It reads the big-endian start LBA from CDB bytes 2–5, adds 150, and passes the
biased start in `DR4`. It adds the big-endian sector count from bytes 6–9 to
form the exclusive end in `DR0`. CDB byte 10 supplies the format in `ACC` to
`ExecuteRawSectorReadRange` at `RAM:fd6cf2`.

The special negative interval is tested after the 150-sector bias:

```text
-20000 < biased_start <= -1000
```

Therefore the corresponding original D8 LBA interval is:

```text
-20150 < CDB_start_lba <= -1150
```

The accepted negative path sets `BITS:0013` (`SpecialRawReadMode`). Other
routines can also set this mode, so its name describes verified behavior rather
than assigning it exclusively to negative LBAs. It does not convert the
negative LBA into an ordinary physical seek target.

## Related standard READ CD path

The standard READ CD (`0xbe`) and READ CD MSF (`0xb9`) handlers converge on
`ExecuteReadCdCommand` at `RAM:fd3442`. READ CD copies the signed CDB LBA into
the shared start field without the D8 handler's 150-sector bias; READ CD MSF
converts its start tuple and subtracts 150 before entering the same body. The
shared body classifies its signed start against exact thresholds -1000,
-20000, and -30000, initializes raw-read mode state, and coordinates
`ExecuteRawSectorReadRange` and completion/sense reporting. These checks are
distinct from D8's `-20000 < biased_start <= -1000` admission interval.

The associated `UpdateRawReadProgressCountersAndPhaseFlags` at `RAM:fc6721`
and `ResetRawReadProgressCountersAndPhaseFlags` at `RAM:fc67ff` maintain the
neutral counter/phase state at `RAM:0015e0..0015e4` and
`BITS:003d/003e/0040`; neither exposes a session selector.

## Transfer formats

The internal format index selects three verified tables:

| Internal index | Base bytes/sector | Auxiliary bytes | Pipeline start bias |
|---:|---:|---:|---:|
| 0 | 2352 | 0 | -1 |
| 1 | 2368 | 16 | -3 |
| 2 | 2448 | 96 | -4 |
| 3 | 96 | 0 | -4 |
| 4 | 2448 | 96 | -4 |

The tables are `RawReadBytesPerSectorByFormat` at `RAM:ff95ba`,
`RawReadAuxBytesByFormat` at `RAM:ff95c4`, and
`RawReadStartBiasByFormat` at `RAM:ff95ce`.

D8 CDB format 8 selects internal index 4 and sets bit 1 of
`RawReadOptionFlags` at `RAM:000f0b`. That option adds `0x126` (294) bytes, so
the host transfer length is 2448 + 294 = **2742 bytes per sector**.

## What physically starts negative acquisition

The negative D8 path does use the `0x10000000` acquisition sentinel.

At `RAM:f92a7d`, `SpecialRawReadMode` selects:

```text
signed_adjustment = 0
base_target       = 0x10000000
RequestReadAcquisitionAndWait(base_target, signed_adjustment)
```

The instruction sequence is `SUB DR0,DR0; XRL WR6,WR6; MOV WR4,#0x1000`.
Because `DR4` is the paired value `WR4:WR6`, this constructs `0x10000000`,
not `0x00001000`.

The ordinary path instead uses signed delta `-10` and the requested pipeline
target. `RequestReadAcquisitionAndWait` at `RAM:fdccc1` publishes
`base_target + signed_delta`, waits for the acquisition busy byte to clear,
and returns its result.

Consequently every accepted negative D8 request enters physical acquisition
through the same sentinel, independent of the requested negative number and
the pickup's preceding user-visible LBA. The requested negative
value remains in `ReadPipelineTargetAddress` at `RAM:001598` for virtual stream
progression and range checks.

The lower path recognizes the sentinel at `RAM:fc858f`, clears its pending
state bit, and calls `MovePickupByScaledRadialDelta` at `RAM:fd8380` with a
nonzero inward-direction selector and magnitude `0x00c8` (200). Returning zero
keeps the surrounding acquisition/retry path active.

For this sentinel, the enclosing loop through `RAM:f890e8`, `RAM:fc858f`,
and `RAM:fcfc06` behaves as follows:

```text
repeat:
    move inward by 200 scaled-radial units
    acquire and parse the controller Q-like packet
until packet byte 1 (TNO) == 0

move inward by 200 scaled-radial units once more
acquire and parse another packet
accept when packet byte 1 (TNO) == 0
```

Other controller-error and retry exits remain possible, but the successful
lead-in predicate is exact. `ReadAcquisitionControlFlags` bit 0 at
`RAM:001305` records whether the mandatory extra move is still required.

## Position-field acceptance and session selection

`DecodeControllerPositionFields` at `RAM:fee8f0` normally validates and decodes
the controller bytes at `RAM:018004..018006` as packed BCD. Negative mode
relaxes this validation and permits selected controller sentinel values.
Additional negative-mode branches at `RAM:f92c27` and `RAM:f92d0b` bypass the
ordinary address/Q synchronization path.

Separately, `ParseControllerQPacket` at `RAM:fcfc06` parses the ten-byte packet
at `RAM:00124f`: byte 0 contains control/ADR fields, byte 1 is TNO, byte 2 is
index, and bytes 3–5 and 7–9 are packed-BCD time tuples. It clears
`ParsedQStatusFlags` at `RAM:00125a`, then sets bit 3 exactly when packet TNO
is zero. `PositionPickupForAcquisition` uses that flag for the stop predicate
above.

The controller-packet interrupt marks a ten-byte packet captured and disables external interrupt 1.
`ProcessCapturedControllerQPacket` at `RAM:fcf36f` consumes it according to the
active acquisition mode and ADR. `RearmControllerQPacketCaptureWithTimeout` at
`RAM:fcf345` clears the captured flag, reloads the byte countdown at
`RAM:001205` to 30, acknowledges `SFR:91` bit 1, and re-enables external
interrupt 1. Thus `0xfe` from the processor means pending/rearmed rather than a
successfully accepted Q packet; 0 is a terminal precondition/timeout result and
1 is accepted content.

No field in the decoded D8 handler selects a session number, and the sentinel
search compares TNO only with zero. It does not compare a requested session.

The firmware evidence supports this conclusion:

- D8 negative mode asks the lower acquisition machinery to process the
  `0x10000000` sentinel, which causes repeated 200-unit inward movements.
- The first parsed Q packet with TNO zero triggers one more inward movement;
  a second TNO-zero packet is required for successful acceptance.
- It tolerates position information that the normal read path rejects.
- The first lead-in that survives the step size and confirmation logic wins.
  A narrow later-session lead-in can be stepped over, after which the search
  continues inward toward an earlier session.

Changing the magnitude of the negative D8 LBA changes virtual progression
and bounds, not the initial sentinel supplied to physical acquisition.

## Why negative D8 with C2 returns all zeros

The all-zero main, subchannel, and C2 transfer has a concrete firmware-level
cause in `ProcessControllerReadEvent` at `RAM:f90d22`:

1. With C2 requested, `RAM:f912e7..f91306` reads the controller cursor at
   `RAM:018019..01801b` and stores it as `AuxiliaryRingCursor` at `RAM:00126a`.
2. At `RAM:f9130a`, negative mode takes the jump at `RAM:f9130d` to
   `RAM:f913a4`. This skips the normal main-channel cursor read from
   `RAM:01800b..01800d`.
3. At `RAM:f913a4`, formats other than internal index 4 can read an alternate
   main cursor from `RAM:018008..01800a`.
4. D8 format 8 maps to internal index 4, so it skips that alternate read too.
5. The value still present on the stack—the C2 cursor—is then stored as
   `MainDataRingCursor` at `RAM:00126e`.

Negative + C2 + D8 format 8 therefore points the main/subchannel gather at the
C2 ring. If that ring contains zeros, the complete returned transfer is zero;
there is no need to posit a host-output `memset` in the D8 handler.

Separate buffered code pre-clears C2 slots with `0x126` zero bytes.

## Why D8 returns C2 one sector late

Runtime evidence from a PX-W5224A running MONT 1.04 with the SpiralDrive
payload, 2026-11-20, on the SD area of a pressed GD-ROM at 4x. The scripts are
in `out/agent-tests/c2-shift/`.

The controller cursor ports hold block start addresses that change at the
frame event. In 359 samples taken between events of a C4 capture, and in 464
during the read-ahead of stock D8 formats 0 and 8, every value was a whole
number of blocks. With the main ring at block k they read:

| Port | Value |
|---|---|
| `RAM:01800b..01800d` | main ring, block k |
| `RAM:018008..01800a` | main ring, block k - 1 |
| `RAM:018019..01801b` | C2 ring, block k - 1 |
| `RAM:01801c..01801d` | subcode ring, slot k |

State 7 of `ProcessControllerReadEvent` at `RAM:f90d22` builds the descriptor
of internal format index 4 from the main cursor at `RAM:01800b`, the unchanged
C2 cursor at `RAM:018019`, and the subcode slot minus one. Formats 0 to 3 take
the main cursor from `RAM:018008`. The queued descriptors had the C2 block and
the subcode slot one behind the main block in 506 of 506 C4 frames and 40 of
40 stock D8 format 8 frames. The transfer at `RAM:fd72d9` then sends main from
its cursor plus `0x110` and C2 from its cursor plus `0x22`, which is `0x110`
divided by eight.

A sector therefore carries the main data of block k and the flags of block
k - 1. The measured C2 shift of 294 bytes on this drive places the flags of
main block k in C2 block k at the matching offset, so the controller stores
flags aligned with the data and the firmware pairing causes the lag. D8
formats 0 and 2 returned the same main data as format 8 for LBA 300 to 303.

State 4 of the same function corrects the C2 cursor by whole blocks. It
subtracts the entry of the table at `RAM:ff95a1` for the format index, which
holds 0, `0x498`, `0x126`, 0, and `0x372`. State 7 has no such correction.

The main offset of one block plus `0x110` is 2624 bytes, about 109 frames of
24 bytes. This matches the length of the CIRC de-interleaving delay between
subcode and main data, which is an inference.

## Main frame phase against subcode

Runtime evidence from a PX-W5224A running MONT 1.04 with SpiralDrive release
and debug payloads, 2026-11-22, on a pressed GD-ROM with the HD lead-out at
LBA 549150, at 4x, 8x and 32x. The scripts and captures are in
`out/agent-tests/hd-offset/`. Positions are the byte offset of the data sync
in the 2352-byte main frame as the drive returns it, so 172 is the read offset
of 30 samples plus the disc offset of 13.

- The controller fixes the position of the main frames against subcode when
  states 5 and 6 of `ProcessControllerReadEvent` arm a capture, and the frame
  boundary free-runs from there. More than 140 streams armed with steady
  tracking, stock D8 and C4, put the sync at 172 in the SD and HD areas.
- A loss of subcode sync leaves the boundary at a random position. One C4
  stream over the whole disc went from 172 to 1296, 2304, 1464 and 1420 at its
  four lock losses, the last one the SD/HD transition, and kept 1420 for the
  510000 frames of the HD area. Nine further crossings of the SD end at
  LBA 38577 came back at nine different positions.
- At every frame event of a steady capture the subcode slot port
  `RAM:01801c..01801d` holds the number of the main ring block being written,
  which is `RAM:01800b..01800d` divided by 2352. The descriptor of index d
  holds main block d + 4 and subcode slot d + 3. The four warm-up events after
  an arm write blocks without descriptors, which is where the lead of four
  comes from. An arm starts the main, C2 and subcode rings at the index written
  to `RAM:01801c..01801d` and `RAM:018007..018009`.
- A lock loss shows as slot `0xffff` or as a slot that repeats or skips. In the
  566570 frames of that stream the slot is missing only at the four lock
  losses, 230 frames in four groups.
- `RAM:018022` bit 0 is set at an event whose Q packet the controller
  received. Stock state 5 at `RAM:f93b88` reads the packet from `RAM:018026`
  only then. The port reads `0xc1` in a steady capture and `0x80` to `0xf0`
  with bit 0 clear around a lock loss.
- After `0x8005 = 0x27` stops the DMA, frame events keep arriving every one to
  three milliseconds without subcode sync, so an arm never waits.
- An arm at the first completed slot after a loss ended at a wrong position in
  10 of 24 crossings. Each of those had a warm-up event with a missing or
  out-of-step slot, and the correct ones had slots r to r + 3 for an arm at
  block r. Repeating the arm until the warm-up is in step ended at the stock
  position in all 121 crossings that regained subcode.
- Some arms come out misframed. The main data lies one to three EFM frames of
  24 bytes early, at 168, 124 or 100, and every raw Q fails its CRC while
  `RAM:018022` bit 0 stays set. In the one captured case the raw subcode was
  shifted by 48 symbols. The two traced cases had warm-up slots out of step,
  53, 53, 54, 55 for an arm at 53 and one slot ahead.
- An arm at the producer cursor P rewrites main blocks P to P + 3, which
  belong to the queued frames P - 4 to P - 1.
- The mode 2 sectors in the SD lead-out from LBA 25461 to 38566 have their
  sync at 192, a disc offset of 18 samples against 13 elsewhere.
- With the capture restart of the release payload one C4 stream over the
  whole disc at 8x holds 172 in the SD area, 192 in those mode 2 sectors and
  172 from the HD lead-in to the end. Redumper reports offset +13 for both
  sessions and its 20 tracks equal those of a D8 dump of the disc.
- A C4 stream loses tracking at the mirror band that starts at LBA 24482 and
  at the SD end at LBA 38577, and continues about 2000 frames ahead or behind,
  see the servo ports in `HARDWARE_PLATFORM.md`. A stream that started after a
  speed change or a spindle restart had its lens about 1500 frames ahead of the
  sled and fell back 3500 to 3900 frames. Three such streams fell back 2, 5
  and more than 8 times at the SD end. Before the cause was known one stream
  fell back about 3300 frames at each of 78 successive approaches to the band.
- With port `0x80A5` set to 4 at the capture start, as stock leaves it after a
  pickup jump, eight streams at 8x after a spindle restart passed the band on
  their first approach, 1270 to 1810 frames ahead. At the SD end they fell
  back about 1650 frames 0 to 5 times, 12 times in all, before they continued
  in the HD lead-in. Four streams at 32x fell back at most once at either
  place.

## Read speed selection and the 4x cap

SET CD SPEED at `RAM:fc0789` maps the read speed in kB/s to the selected speed
at `RAM:000c37`:

| kB/s | Selected speed |
|---|---|
| below 701 with `RAM:000c86` bit 6 set | 1 |
| below 1406 | 4 |
| below 1759 | 8 |
| below 4229 | 10 with `RAM:000c86` bit 6 set, otherwise 8 |
| below 5640 | 24 |
| below 7051 | 32 |
| below 8462 | 40 |
| higher | 52 with `RAM:000c88` bit 2 or `RAM:00faed` bit 2 set, otherwise 40 |

`InitializeRawReadSpeedForCurrentDriveState` at `RAM:fbf67c` copies it to the
current read speed at `RAM:000e46` and applies these ceilings in order: 24
unless `RAM:00fbec` is 1, 8 for `RAM:001008` equal to 2 or 32 for other media
when the raw format index is nonzero, 4 with `BITS:000e` set, 4 with
`SpecialRawReadMode` set, 4 with `RAM:000c85` bit 1 clear, and 8 once
`RAM:0015e2` reaches 10.

`RAM:fc8d16` turns the speed into the operating code at `RAM:000e43`: 1, 4,
and 8 map to themselves, 10 and 24 to `0x18`, 32 to `0x20`, 40 to `0x28`, and
52 to `0x34`. Any other value ends in the endless loop at `RAM:fc8d74`.
`ConstrainCurrentOperatingCodeForTransition` at `RAM:fc8d77` raises the code
in stages, from 1 to at most 4 and from 4 to at most 8 in one call.

Of the 20 instructions that read `SpecialRawReadMode`, `RAM:fbf6de` is the
only one that sets a speed. A static review of the others found the D8
admission test, target selection, Q and address comparison bypasses, the
warm-up count, and port `0x8005` values, without a timing constant, PLL
setting, or spindle setting.
The sled push and its Q waits count time in `RAM:001205` and `RAM:001207`
independently of the operating code. The motive for the 4x cap is not
established by the firmware.

Runtime evidence from a PX-W5224A running MONT 1.04 with a SpiralDrive debug
payload whose C4 speed ceiling is set from the host, 2026-11-18, on a pressed
PlayStation disc with its lead-out at LBA 273265. The scripts and logs are in
`out/agent-tests/c4-speed/`. Data identity compares sectors, or audio frames
by Q address, with a 4x capture of the same range.

| Code | Area | Frames per second | Result |
|---|---|---|---|
| 8 | lead-in from REWIND to LBA 800 | 603 | identical data, no C2, 10682 of 10718 Q valid |
| 8 | LBA 100000 | 601 | identical data, no C2 |
| 8 | LBA 255000 | 601 | identical data, no C2 |
| `0x18` | LBA 100000 | 1210 | identical data, no C2 |
| `0x18` | LBA 255000 | above 1312 | identical data, buffer full after 0.86 s |
| `0x20` | lead-in from REWIND to LBA 800 | 979 rising to 1065 | identical data, no C2, 11765 of 11799 Q valid |
| `0x20` | LBA 100000 | 1626 | identical data, buffer full after 0.9 s with wobble sampling |

- Codes 4 and 8 hold their frame rate across the disc. Codes `0x18` and `0x20`
  rise with the radius.
- C4 READ transfers at most about 1115 frames per second with one frame per
  command, 1310 to 1360 with 4 or 23 frames, and at least 1626 with the wobble
  sampling of the acquisition loop skipped. The raw ring holds 512 frames
  with its high-water mark at 506.
- Stock D8 with 23 frames per command at code `0x20` from LBA 200000 delivered
  2047 frames per second while its queue grew and one reacquisition followed.
  With one frame per command it delivered 720 with the queue repeatedly at
  506.
- C4 SEEK jumps of 50 and 500 complete within 0.05 s at codes 4, 8, and
  `0x18`. C4 REWIND takes 1.5 s at code 4 and 0.7 to 1.8 s at code 8. With a
  24x request it ended with 0B/2E/00 after 40 s in three runs, and with a 32x
  request it took 22 s in one run and ended with 0B/2E/00 in another.
- The SCEx strings in the WBL field of the lead-in decode at code 4 (623 found
  for 616 expected) and at code 8 (552 for 563). None decode at code `0x20`.
- A Redumper spiral dump of the whole disc at code 8 returned 285029 frames
  in 475 s without a failed READ or C2, with 347 invalid Q. From REWIND to LBA
  20000 it counted 48 to 49 invalid Q at code 4 and 51 to 55 at code 8.

## GD-ROM HD area

Sega GD-ROM Format Specification 1.32, figure 2-1, places the SD program at
25.0..27.89 mm, the SD lead-out to 28.90 mm, the logo area at 28.95..30.95 mm
with absolute time 05:34:41..08:37:65, the HD lead-in at 31.00..31.50 mm, and
the HD program from 31.50 mm at 10:00:00 to at most 58.00 mm. HD v * pitch is
1.104 mm^2/s against 2.0 for SD.

HD lead-in Q has TNO 0 and a running time whose minute reads as binary 150 or
151 at `RAM:001241..001243`, ending at 151:28:74 before absolute 10:00:00.
Frames to the program start are (151 - minute) * 4500 + 2175 - second * 75 -
frame. The logo band reports TNO AA with SD lead-out absolute times.

A recognition trace of a G104 trace build on one GD-ROM at 4x (2026-11-13)
gives these positioning figures for the HD area:

- The HD home, 550 sled steps outward of the inner limit, first reads Q
  between frames 53600 and 64900.
- A long move from there toward a target near frame 45000 lands between 307
  tracks short and 65 tracks beyond it.
- A five-step sled request through `MovePickupByScaledRadialDelta` at
  `RAM:fd8380` moves the pickup by -36 to +165 tracks.
- 9 of 65 moves ended without a Q packet. The Q wait at `RAM:fc8f04` then
  fails after 3 s (`RAM:001205` reloads to 30) with acquisition result 6, and
  the stock recovery homes and restarts the controller in about 4 s. A
  one-step sled move 0.4 s into the wait, repeated three times, restored no
  Q packet in three waits.
- The acquisition gives one request 6 s (`RAM:001207` reloads to 60). Forward
  play through the lead-in plus two sled corrections exceeds it.
- The later-session lead-in search of `PositionPickupForAcquisition` at
  `RAM:fc858f` steps inward by 200 scaled units and makes one more step after
  the first lead-in Q packet. From frame 46500 it reads the TOC 4 to 159
  tracks inside the lead-in.
- `AcquireNextSessionLeadInToc` entered at its Q loop `RAM:fba877`, with the
  pickup already in the HD lead-in, completes a nine-track session TOC within
  30 frames.
- `RAM:000e3f` cancels an acquisition only until `RAM:fba802` or `RAM:fba73c`
  clears it on entry, and `RAM:fba802` then waits out the seconds countdown
  `RAM:001203`.

LCALL stores the low byte of its return address first. A near frame built
that way for `RAM:fba6b3` returns there from `RAM:fba99f`.

## Reconstruction implications

Preserve these concepts independently in C:

- requested/virtual raw-read position (`RAM:001598`);
- physical acquisition target (`RAM:000c8e` / `RAM:000e3b`);
- negative-LBA compatibility mode (`BITS:0013`);
- raw format index and option flags (`RAM:000f06` / `RAM:000f0b`);
- C2 and main-channel ring cursors (`RAM:00126a` / `RAM:00126e`);
- read-side MMIO cursor interpretations, which overlap write-side controller
  address slots.

Collapsing those values into one `lba` or one buffer pointer would reproduce
neither the lead-in virtualization nor the C2 cursor bug.
