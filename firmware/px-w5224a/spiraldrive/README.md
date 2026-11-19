# SpiralDrive PX-W5224A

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
data. On pressed media this is the first lead-in pit, which lies inward of
the home sensor. The pickup approaches the sensor with controller jumps,
then the sled steps inward until Q packets stop and back outward until they
return. On CD-R and CD-RW it is the ATIP address 45 s before the lead-in
start, ahead of the power calibration area, reached with one stock position
acquisition in the ATIP operating mode. The command ends within 40 s.
C4 SEEK moves the pickup by one signed raw controller displacement and
returns without data.

C4 READ returns each captured frame as DATA (2352 bytes), C2 (294), SUB (96),
SUBQ (12) and WBL (24). WBL is the wobble envelope of the frame in real time.
Slot N covers the Nth 24th of the time from the previous frame event to this
one, and each byte is the mean distance of the wobble carrier from mid-scale,
near 10 without carrier and near 100 with it. On a PlayStation disc the
lead-in carrier is keyed with the SCEx characters, 7.2 slots per bit with
carrier present as a 0 bit. The subcode of a frame is older than its wobble.
Measured against ATIP on two recorded CD-Rs at 4x, the WBL field of the
frame that carries subcode address N covers disc positions N + 2.08 to
N + 3.08 sectors, 50 slots later.

C4 SEEK, REWIND and READ on pressed media run at the SET CD SPEED request up
to 8x. A request below 8x runs at 4x and any other at 8x, which delivers 600
frames per second. Recordable media run at 4x. At 8x about 3% of the SCEx
strings in WBL decode with a wrong character, against 0.3% at 4x.

The Keil C251 build produces `payload/c4.hex` and `payload/c4.map`.
The Rust `fwpatch-plextor` tool packages them using the static
[mont-104.json](../mont-104.json) definition, which owns the `G104` revision,
inquiry text, input paths, and stock-firmware patches.

With Keil C251, CMake 3.21 or newer, and Rust edition 2024 support installed, run
from the repository root:

```sh
cmake -S firmware/px-w5224a/spiraldrive -B build/px-w5224a/spiraldrive
cmake --build build/px-w5224a/spiraldrive --config Release
```

Keil defaults to `C:/Keil_v5/C251`. Configure `KEIL_C251_ROOT` for another
installation. Stock firmware belongs at `data/px-w5224a/MONT_104.bin`, configurable
through `SPIRALDRIVE_ORIGINAL_FIRMWARE`.

The default build compiles the payload and Rust patcher, then writes
`build/px-w5224a/spiraldrive/MONT_104_patched.bin`. The JSON paths are relative to
the definition file. Update them when changing the payload output directory.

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
