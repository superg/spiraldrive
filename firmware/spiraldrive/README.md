# SpiralDrive

Custom PX-W5224A firmware based on stock MONT 1.04, adding the C4 raw capture,
movement and DREAMCAST commands. Until DREAMCAST is enabled, disc recognition,
positioning and reading are stock.

C4 DREAMCAST enable reruns stock disc recognition and adds the GD-ROM HD area
as session 2, so the TOC lists both areas and D8 reads reach either one. With
it enabled, targets from absolute frame 42000 belong to the HD area and lower
ones to the SD area. A read in the other area first runs the stock recovery
home and controller restart. The HD area uses a fixed radial model whose home
lies 550 sled steps outward. Controller jumps of several tracks overrun
there, so positioning steps the sled to a point before the target and plays
forward. A target passed by less than 150 frames takes stock single-track
jumps instead. Enable aims 60 tracks before the end of the HD lead-in and the
stock session TOC loop reads on from the first lead-in Q packet that leaves
450 frames. The enable command ends within 50 s.
C4 DREAMCAST disable reruns stock recognition and returns to the one-session
TOC. A disc change or drive reset also ends the enabled state.

C4 REWIND moves the pickup to the earliest readable point and returns without
data. The algorithm is the same on all drives and uses no home sensor. On
pressed media these are the first lead-in tracks. After a Q packet confirms the
movement speed, sled steps computed from the absolute time of the packet lead
into the lead-in, also from the HD area of a GD-ROM. Fine steps of 30 tracks
then search inward while the lead-in time falls, as sled steps on the
PX-W5224A and as counted jumps on the PX-755A and PX-760A. A step past the
first track loses tracking and the servo locks again on a later track. With
counted jumps the search returns to the earliest lead-in time it saw and ends
within about 5 s of the first track. With sled steps it ends after four steps
without an earlier time or two late packets, within about 30 s of the first
track. After a step without a packet a sled step back out brings Q back, and
a servo that lost its lock is restarted, then homed with the stock stop.
On CD-R and CD-RW it is the ATIP address 45 s before the lead-in
start, ahead of the power calibration area, reached with one stock position
acquisition in the ATIP operating mode, which starts at home after a stop
and a wake-up of the drive. The command ends within 45 s.
C4 SEEK moves the pickup by one signed raw controller displacement and
returns without data.

C4 READ returns each captured frame as DATA (2352 bytes), C2 (294) and SUB
(96). C4 Q_WOBBLE returns each captured frame as SUBQ (12), the Q packet the
controller decoded, and WBL (24). The two operations take the same CDB fields
and run on separate streams, so a command of the other kind starts a new
stream at the pickup position. Only a Q_WOBBLE stream samples the wobble.
A command takes any number of frames. When the stream stalls or the full
capture buffer has drained, a command that already transferred frames ends
GOOD with a short transfer and the next command reports the condition. The
host drains READ at about 1500 frames per second with one frame per command
and 1900 with 23.

The controller fixes the position of the main data against subcode when a
capture is armed, and a loss of subcode sync, as at a tracking loss or at the
SD/HD transition of a GD-ROM, leaves it at a random position. With steady
sync the subcode slot the controller reports advances with every frame. A
frame whose slot is missing or out of step is returned with zero SUB, and so
is every frame up to the restart. Once slots complete again the capture is
armed again like a new stream, which returns four blank frames, zero DATA and
SUB with every C2 bit set, and an arm whose warm-up is out of step is
repeated. The frames with SUB that follow lie at the stock read offset again.
A restart costs two frame periods without a frame.

A capture starts with the sled following the lens closely, as stock reads do
after a seek. Where the track is interrupted, as at the mirror band and at the
SD/HD transition of a GD-ROM, the stream loses tracking and continues about
2000 frames ahead or behind, so frames repeat or are missing there. A stream
that falls back approaches the place again.

WBL is the wobble envelope of the frame in real time.
Slot N covers the Nth 24th of the time from the previous frame event to this
one, and each byte is the mean distance of the wobble carrier from mid-scale,
near 10 without carrier and near 100 with it. On a PlayStation disc the
lead-in carrier is keyed with the SCEx characters, 7.2 slots per bit with
carrier present as a 0 bit. The subcode of a frame is older than its wobble.
Measured against ATIP on two recorded CD-Rs at 4x, the WBL field of the
frame that carries subcode address N covers disc positions N + 2.08 to
N + 3.08 sectors, 50 slots later.

C4 READ on pressed media runs at the SET CD SPEED request, which
stock maps to 4x below 1406 kB/s, 8x below 1759 kB/s, 8x or 10x below
4229 kB/s, 24x below 5640 kB/s and 32x from there, under the stock raw-read
ceilings. SEEK and REWIND run at that speed up to 8x. 8x is constant linear
velocity and delivers 600 frames per second. 24x and 32x are constant angular
velocity and deliver about 780 and 1050 frames per second at the lead-in,
rising to 1800 and 2400 at the outer edge of a full disc. Recordable media
run at 4x. Q_WOBBLE runs at that speed up to 4x, because at 8x about 3% of
the SCEx strings in WBL decoded with a wrong character, against 0.3% at 4x.
A READ that directly follows Q_WOBBLE runs at 8x at most and reaches the
request after a REWIND.

The Q_WOBBLE CDB is `c4 05 TT TT NN NN NN NN 00 00 00 00` with the stall
timeout `TT TT` in milliseconds and the frame count `NN NN NN NN`, like READ
(`c4 02`).

The Keil C251 build produces `px-w5224a/payload/c4.hex` and `c4.map`.
The Rust `fwpatch-plextor` tool packages them using the static
[mont-104.json](../px-w5224a/mont-104.json) definition, which owns the `G104` revision,
inquiry text, input paths, and stock-firmware patches.

With Keil C251, CMake 3.21 or newer, and Rust edition 2024 support installed, run
from the repository root:

```sh
cmake -S firmware/spiraldrive -B build/spiraldrive
cmake --build build/spiraldrive --config Release
```

Keil defaults to `C:/Keil_v5/C251`. Configure `KEIL_C251_ROOT` for another
installation. Stock firmware belongs at `data/px-w5224a/MONT_104.bin`.

The default build compiles the payload and Rust patcher, then writes
`build/spiraldrive/px-w5224a/MONT_104_patched.bin`. The JSON paths are relative to
the definition file. Update them when changing the payload output directory.

The sources in `src/` are shared by all drive models. `src/px-w5224a/` holds the
memory map, stock call bridges, hook assembly and link ranges of this drive.
`src/px-760a/` holds those of the PX-755A and PX-760A, whose stock images are
identical. Its payload is packaged twice, with [ess-108.json](../px-755a/ess-108.json)
as revision G108 and with [eme-107.json](../px-760a/eme-107.json) as revision G107.

The DREAMCAST CDB is `c4 03 00 00 00 00 00 VV 00 00 00 00` without a data
phase, where `VV` is `01` to enable and `00` to disable. The command returns
after the TOC is rebuilt, about 16 s for enable and 10 s for disable. A sled
move that ends without Q packets costs a stock recovery of about 7 s. Enable
starts another attempt only within the first 22 s and returns CHECK CONDITION
with the stock one-session TOC when no HD session is found. The sense tells
how the last attempt ended:

| Sense | Last attempt |
|---|---|
| 03/57/00 | recognition completed without the HD session |
| 0B/00/06 | recognition cancelled at 36 s and ended |
| 0B/2E/00 | recognition still running at the 43 s limit |
| stock sense | recognition failed, for example 02/57/00, 03/02/00 or 04/09/xx |

A stock recognition failure ends the command without another attempt. Enable
can be repeated.

For a GD-ROM, enable DREAMCAST, dump both sessions with D8 at `--speed=4`, then
disable. The HD session starts at LBA 45000 with track 3. The first HD pregap
sector that reads is about LBA 44866. Use a drive database entry for PX-W5224A
G104 or the existing Plextor/D8 configuration overrides.

On the PX-755A and PX-760A the stock seek positions in the HD area once it
knows the HD geometry, so DREAMCAST leaves all positioning to stock code.
Enable reruns stock disc recognition and forces a second session whose program
area starts at absolute frame 45000. The stock next-session code acquires it
and reads its lead-in TOC. With that session in the TOC, absolute frames from
42000 on take their radius from the HD spiral of the Sega specification,
31.5 mm at frame 45000 and 58.0 mm at frame 549300, in the stock track number,
the stock frames per revolution at 0.965 m/s, and the stock radius estimate of
each absolute minute. A sled move then lands within about 0.1 mm of its target
in either area and between them. Absolute times from 95:00:00 stay positive,
which stock otherwise takes as negative near the start of a disc. A read speed
limit of 8x replaces the stock outer-disc speed probe, which gives about 580
frames per second over the whole HD area, and disable puts back the limit of
the disc. Enable takes about 12 s and disable about 11 s, with the sense codes
of the table above. About one enable in eight takes 17 to 22 s, because a move
at the HD area start stalls and stock recovers from it. Stock ends the search
for a session on pressed media after the first such recovery, so the command
handler holds the stock flag of that search clear during an enable. An inward
seek that starts near the end of the HD area takes up to 2.5 s, because the
drive often stops such sled moves short and stock repeats them, and about one
in five seeks from the last HD sectors to LBA 0 took 11 to 14 s for a stock
recovery. Dump with `--speed=8` or lower.
