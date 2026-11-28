# PX-W5224A hardware platform

## Observed board components

A PX-W5224TA board inspection identifies the main controller as a Sanyo `LC898095`
(`XF8H 3RKN5`), external flash as an SST `39LF400A`, and SDRAM as a Winbond
`W9816168H-6` 16-Mbit part. See the
[PX-W5224TA board inspection](https://diit.cz/clanek/co-je-uvnitr-specifikace-a-technologie9).
Plextor’s [PX-W5224TA installation manual](https://www.manualslib.com/manual/311259/Plextor-Px-W5224ta.html)
names `PX-W5224TA` as the retail model and `PX-W5224A` as its ATAPI
INQUIRY identifier. That resolves the model-name difference with the 1.04
firmware image, which contains `PX-W5224A`.

Sanyo describes the LC898095 as a 52x CD-R/RW encoder/decoder containing:

- an 8051-source-compatible, 80251-compatible CPU;
- CD main-channel, CIRC, CD-ROM ECC/EDC, subcode, ATIP, servo, write-strategy,
  ATAPI, and external-buffer controllers;
- configurable external-RAM areas for main channel, C2 flags, and subcode plus
  a batch-transfer facility;
- a 33.8688-MHz clock and support for 2-MiB-class external RAM.

Primary source for the controller: [Sanyo DVD/CD LSI brochure](https://bitsavers.trailing-edge.com/components/sanyo/cdrom/2005_Sanyo_DVD_CD_LSI_Brochure.pdf).
The [SST39LF400A manufacturer datasheet](https://ww1.microchip.com/downloads/aemDocuments/documents/MPD/ProductDocuments/DataSheets/SST39LFX00A-SST39VFX00A-2-Mbit-4-Mbit-8-Mbit-x16-Multi-Purpose-Flash-DS20005001.pdf)
specifies 512 KiB of x16 flash, uniform 4-KiB sectors (2 Kwords), and uniform
64-KiB blocks (32 Kwords). Its six-write `0x30` sequence erases one sector;
its `0x50` sequence erases one block.

## Address-map confidence

| Range | Interpretation | Confidence |
|---|---|---|
| `RAM:000000..0000ff` | MCS-251 register banks/direct internal RAM | Architecture-backed |
| `RAM:000100..efffff` | External data address space | Analysis model confirmed; physical partition incomplete |
| `RAM:f00000..f7ffff` | Flash programming window, reads as `RAM:f80000..ffffff` | Live F5 reads |
| `RAM:f80000..ff9fff` | 512-KiB firmware image through checksum | Image-backed |
| `RAM:ff0000..ff7fff` | Protected rescue monitor at runtime, erased in download | Image, capture, and live F5 reads |
| `RAM:ffa000..ffffff` | Erased in download; selected ROM/overlay data exists at runtime | Image and capture-backed |
| `RAM:018000+` | LC898095 controller MMIO window | Repeated-access evidence; fields unresolved |

Live F5 selector-zero reads in normal and recovery mode return byte-identical
512-KiB views of `RAM:f00000..f7ffff` and `RAM:f80000..ffffff`, equal to stock
1.04 through `RAM:feffff` plus the runtime capture at `RAM:ff0000..ffffff`.
F5 reads of `RAM:2bc6ef` return the current Mode Page 03 bytes, matching
MODE SENSE(10) page 03. Flash programming and the P3 bits around it are in
`FIRMWARE_UPDATE_ANALYSIS.md`.

## SFR and MMIO naming

The stock Ghidra 80251 specification includes peripheral aliases inherited
from Intel parts. They are not an LC898095 register map. The fixed language
uses neutral labels such as `SFR_A9`, `SFR_D8` through `SFR_DB`, `SFR_E1`,
`SFR_E4`, and `SFR_F1`; these identify addresses only.

Extended bit instructions address internal RAM below byte address `0x80` and
SFR space at or above `0x80`. Architectural names such as `ACC`, `PSW`, `SP`,
and `DPTR` are safe where the MCS-251 specification defines them. Controller
ports, event bits, measurements, pins, and signals must retain neutral names
until firmware data flow, runtime tests, or authoritative hardware material
establishes a physical role. Preserve their volatile access order in C.

## Wobble monitor on the sampled inputs

Runtime evidence from a PX-W5224A running MONT 1.04 with a SpiralDrive debug
payload, 2026-11-15, on a pressed PlayStation disc at operating code 4. The
scripts and captures are in `out/agent-tests/scex/`.

`WriteControllerParameterWord` at `RAM:f8a964` sends a register byte through
`SFR:D5` and a value byte through `SFR:D6`, and waits for `SFR:D7` bits 3..0 to
clear. Two of these registers route a monitor signal to the sampled inputs:

| Register | Field | Observed role |
|---|---|---|
| `E2` | bits 7..3 | Monitor selection. Selection 2 (`E2 = 0x10..0x17`) is the wobble signal. |
| `E2` | bit 1 | Lowers the monitored level by about 52 counts. Stock values always set it. |
| `D4` | bit 4 | Enables the peak detector seen on `SFR:D8` for the wobble selection. |
| `D4` | bits 7..5 | Peak detector droop, `000` slowest through `100` fastest at about 87 counts per ms. |

Selector code `0x14` of `WriteControllerParametersD4AndE2ForCode` at
`RAM:fca6fb` writes `E2 = 0x12` and `D4 = 0x12`, the wobble selection with the
slowest droop. The default `E2 = 0x5a` shows no wobble.

Writing `SFR:E1 = 0x80` starts free-running conversion. `SFR:D8` is ready on
`SFR:F1` bit 0. `SFR:E1 = 0x81` also converts `SFR:DB`, ready on `SFR:F1` bit 3.
Back-to-back reads 5.5 us apart return distinct values. The main firmware does
not use the `SFR:E1` bit-7 interrupt while reading, `RAM:fd10df` only processes
samples when `BITS:002b` is set.

With `E2 = 0x12`, `SFR:DB` carries the band-passed wobble carrier around
mid-scale 127 and `SFR:D8` its peak-held envelope:

- In the program area both stay at their idle level.
- In the lead-in the carrier is keyed on and off with 1.00 ms per bit, and the
  pattern repeats every 62.4 ms. At operating code 4 this is the 250 bit/s
  SCEx signal with its 248 ms repeat.
- Each character has one start bit, eight data bits sent least significant
  first, and two stop bits. Carrier present is a 0 bit and carrier absent is a
  1 bit. The test disc decodes as `SCEA`.
- The mean of `|sample - 127|` over 12 consecutive `SFR:DB` reads separates
  carrier from noise at a threshold of 45. The noise level rises during the
  18 ms gap between strings.
- A C4 READ of 2738 lead-in frames with `E2 = 0x12` and the converter running
  returned 0 to 5 C2-flagged frames, against 0 to 4 with the default selection.

## Wobble and subcode timing in C4 frames

Runtime evidence from a PX-W5224A running MONT 1.04 with a SpiralDrive debug
payload, 2026-11-16, on two recorded CD-Rs from different writers, a 13-track
disc with its lead-out at 36:13:57 and a one-track disc with its lead-out at
27:00:17.
The scripts and captures are in `out/agent-tests/wbl-offset/`.

- Controller ports `RAM:01802B..01802D` hold the BCD minutes, seconds, and
  frames of the last decoded ATIP frame. During C4 capture they advance once
  per frame in the ATIP operating mode and in the normal mode, with bit 2 of
  port `0x8003` set or clear. `RAM:01802A` read `0xC0` or `0xC7` meanwhile, with
  occasional `0x40` or `0x47`.
- The acquisition loop polled the ports and stamped each change on the frame
  clock of the wobble sampler. Taking a change as the end of the ATIP frame it
  names, the pickup is at N + 2.08 sectors when the frame that carries subcode
  address N opens. Its 24 WBL slots cover N + 2.08 to N + 3.08.
- On the first disc six captures of 276 to 690 frames at 4x gave medians of
  2.085 to 2.094 sectors. On the second disc six captures of 690 frames at
  three radii gave 2.073 to 2.080. 90% of the frames lie within 0.025 of the
  median, and both operating modes agree.
- On the first disc the median stayed between 2.087 and 2.093 while the
  spindle slowed from 7.5x to 4x, and moved from 2.088 to 2.114 during one
  acceleration from 4.2x to 10.6x.
- With SET CD SPEED at 176 kB/s the capture still ran at 302 frames per second.

## Controller register pages

Port `0x8002` bit 3 selects a second register page for the ports at
`RAM:018000..0180ff`. Stock code keeps the port value in `RAM:000fca`, sets the
bit with `ORL A,#0x8`, writes the paged registers, and clears bits 4..3 with
`ANL A,#0xe7`, as in the controller initialization at `RAM:fdbc83`. No stock
code sets bit 4.

Page 1 values written by the initialization at `RAM:fdbc83`:

| Port | Value |
|---|---|
| `0x8001` | `0x71` |
| `0x8008`, `0x8009` | `0x41`, `0x00` |
| `0x800A` | `0xA0` |
| `0x800B` | `0xD2` |
| `0x800C` | `0x7F`, then `0xFF` |
| `0x800F` | `0x04` |
| `0x8023` | `0x10` |
| `0x8031` | `0x40` when `RAM:001158` is 5 |
| `0x803A` | `0x83` |
| `0x806E` | `0x02` |

The routine at `RAM:fab693`, called from `RAM:f8748e`, `RAM:fd9661`, and
`RAM:fdd897`, rewrites page 1 `0x800A` to `0x00`, `0xF0`, `0xF1`, or `0xB0` and
`0x803A` to `0x80` or `0x42`, and writes page 1 ports `0x80C0..0x80C3` and
`0x80CF`. On page 0 ports `0x8007..0x8009` and `0x800A..0x800C` hold buffer
addresses.

Runtime evidence from a PX-W5224A running MONT 1.04 with a SpiralDrive debug
payload, 2026-11-16, on a pressed one-track Mode 2 disc at operating code 4.
The debug payload writes and reads paged ports with interrupts disabled. The
scripts and captures are in `out/agent-tests/circ/`.

- Page 1 reads return 0 for ports `0x8000..0x803F`, `0x8060..0x806F`, and
  `0x80C0..0x80CF`, except `0x8002` (the port value with bit 3 set), `0x800E`
  (`0x88`), `0x8031` (`0x80`), and `0x80C0` (`0x05` during a capture).
- Page 0 reads of `0x8009..0x800D` and `0x8034..0x8038` change continuously
  during a capture.
- Page 1 values persist across stock D8 reads and C4 captures.
- In C4 frames the sector sync starts 128 bytes into the main data of the
  frame whose Q address names the sector. With bit 7 of page 1 `0x800A` clear
  (`0x00` or `0x20`) at capture start, it starts at 124 bytes and the data is
  otherwise identical, with the EDC of every sector valid. A stock D8 read in
  that state failed once with 03/02/00.
- Setting bit 7 again during a running capture left one 16-bit word of every
  four displaced by 8 bytes until the capture was restarted.
- Changing any other single bit of page 1 `0x800A` (from `0xA0`) or `0x803A`
  (from `0x83`) before a capture of 184 frames left the sync position, the EDC
  of all sectors, and the C2 flags unchanged.
- Writing `0xD3` to page 1 `0x800B` before a capture stopped the drive from
  answering host commands, including TEST UNIT READY, until a power cycle.
- One C4 pass over the disc at 4x flagged C2 in 45 of 105087 frames, in
  clusters around LBA 13200 to 17900, 31500 to 34500, and 100700 to 101500.
  From LBA 33000 to 34500 about 14% of the Q packets fail their CRC, against
  3% near LBA 5000.
- Over LBA 33000 to 34500, captures of 1518 frames gave 10 to 17 sectors with
  a wrong EDC in nine stock passes. The same range resulted with every single
  bit of page 1 `0x800A` and `0x803A` changed, with `0x800A` at `0x00`, `0xF0`,
  and `0xF1`, with `0x803A` at `0x42`, and with `0x8031` at `0x40`.
- Page 0 reads of `0x8034..0x8035` and `0x8037..0x8038` advance by a fixed
  step per frame in clean and damaged areas alike.

The page 1 values at `0x8001` and `0x8008..0x800C` decode consistently under
the register definitions of the Sanyo LC8951 CD-ROM decoder, with `0x800A` as
CTRL0 (decoder and sector ECC requests) and `0x800B` as CTRL1 (sync insertion,
sync detection, descrambling off). This is an inference from the values. That
decoder receives data after CIRC, which agrees with the damaged-area result.
Source: [LC8950/LC8951 design manual](https://www.mirrorservice.org/sites/www.bitsavers.org/pdf/sony/cdrom/CDU535-88_SLCD/LC8950_LC8951_Design_Manual.pdf).

## Decoder statistics readout

Firmware evidence from MONT 1.04. `CaptureEightChannelMeasurementInputsAndStatus`
at `RAM:fa8382`, called from the Q packet interrupt at `RAM:fcfce6`, runs while
bit 0 of `RAM:00105c` is set. Through the ready-wait read at `RAM:f8a803` it
reads port `0x8083` five times into `RAM:001067..00106b` and port `0x8084` four
times into `RAM:00106c..00106f`. `RAM:fa84c4` sums the first eight values over
75 frames into `RAM:001087..001096` with the window start in `RAM:001083`, and
vendor command F3 returns the sums. `RAM:fbe5e5` sets the bit.

Runtime, PX-W5224A with a debug payload on 2026-11-17, pressed Mode 2 disc at
4x, operating code 4:

- The Q packet interrupt does not run during a C4 capture. `RAM:00105c` reads
  `0x08`. With bit 0 set by hand it becomes `0x0d` and the value bytes stay zero.
- Read from the capture loop after the ready wait on bit 5 of port `0x8015`,
  the two ports return per-sector counters of the CIRC decoder. A new set is
  latched once per sector near the C4 frame event, and the read sequence
  restarts with it. Reads at wobble slots 2, 8, 14 and 20 of a frame return the
  same set.
- With an uncorrectable C2 count in a frame, the C2 bits are in the same C4
  frame or the one before it.
- With the decoder unlocked every frame carries C2 bits and the first value of
  `0x8083` reads about 24.

| Port, read | Counter per sector | Basis |
|---|---|---|
| `0x8083`, 1 | C1 frames with errors (BLER) | equals the sum of reads 2 to 4 in 1259 of 1262 frames |
| `0x8083`, 2 | C1 uncorrectable (E31) | C2 corrections follow where it is high |
| `0x8083`, 3 and 4 | C1 corrected, two classes | inference, E21 then E11 is a hypothesis |
| `0x8083`, 5 | unresolved, 0 to 2 | nonzero mostly where read 2 is 5 or more |
| `0x8084`, 1 | C2 uncorrectable (E32) | nonzero in 9 of 1262 frames, at the frames with C2 bits |
| `0x8084`, 2 | C2 double corrections (E22) | inference, falls in the weaker mode below |
| `0x8084`, 3 | C2 single corrections (E12) | inference, rises in the weaker mode below |
| `0x8084`, 4 | C2 total | equals the sum of reads 1 to 3 in 993 frames and exceeds it in 266 |

Stock sums the five values of `0x8083` and the first three of `0x8084`.

| Area | BLER | E31 | read 3 | read 4 | E32 | E22 | E12 | C2 total |
|---|---|---|---|---|---|---|---|---|
| LBA 5000, 166 frames | 1.75 | 0.49 | 0.50 | 0.76 | 0.00 | 0.09 | 3.95 | 4.06 |
| LBA 33400 to 34900, 1262 frames | 3.20 | 1.61 | 0.64 | 0.95 | 0.02 | 2.73 | 11.79 | 16.59 |

### DSP port 0x8082

Stock writes `0xB0`, or `0x90` when `RAM:000e43` is 1, through the ready-wait
write at `RAM:f8a7dc`. A read returns status bits instead of the written value.
Each trial wrote one value during a capture over LBA 33500 to 33850, compared
356 frames and restored `0xB0`.

| Bits | Value | Result |
|---|---|---|
| 7 | cleared | no change |
| 6 | set | frame delivery stops and BLER reads 0 until the bit is cleared |
| 5 | cleared | the decoder loses lock at 4x and recovers with the bit |
| 4 | cleared | all five reads of `0x8083` return BLER and `0x8084` returns zeros, the data is unchanged |
| 3, 2 | set | no change |
| 1:0 | 10 | weaker C2 correction in six trials, E22 2.0 to 2.5, E12 16.0 to 17.3, 6 to 10 sectors with a wrong EDC |
| 1:0 | 00, 01, 11 | E22 3.0 to 4.1, E12 12.7 to 14.4, 0 to 6 sectors with a wrong EDC in 16 trials |

Ports `0x8085` (`0x00`, `0xC0`, `0x81` against `0x80`), `0x8086` (`0x80`
against `0x00`), `0x8087` (`0x00` against `0x80`), `0x8088` (`0xAC` against
`0x00`) and `0x808A` (`0x01` against `0x00`) changed neither the counters nor
the data. In every trial that delivered frames the main data was corrected
sector data.

### DSP ports 0x8090 to 0x80AE

Same method on 2026-11-17, one bit changed per trial for 138 frames, stock
value restored. Operating code 4 writes `0x8090..0x8097` from the profile at
`RAM:ff851e` (`06 00 70 F6 23 A4 B7 C0` in port order), and these ports read
back the written values.

| Port | Stock | Result |
|---|---|---|
| `0x8090`, `0x8091`, `0x8092`, `0x8096`, `0x809E`, `0x80AE` | `0x06`, `0x00`, `0x70`, `0xB7`, `0x80`, `0x2B` | no change on any bit |
| `0x8093` | `0xF6` | bits 4 and 5 cleared raise the error counters, 6 to 7 sectors with a wrong EDC |
| `0x8094` | `0x23` | bits 0, 1 cleared or bit 3 set lose lock, bit 5 cleared stops frame delivery, bits 2 and 4 set shift the stream |
| `0x8095` | `0xA4` | bits 0 to 3 shift the stream |
| `0x8097` | `0xC0` | bits 6 and 7 cleared raise the error counters, bit 7 gives 11 sectors with a wrong EDC |
| `0x809B` | `0x0C` | bit 1 set replaces the main data with the repeating bytes `FD 5B 02 3E`, constant subcode, 98 uncorrectable frames per sector at both stages |
| `0x809D` | `0x43` | bit 3 set loses lock |
| `0x809F` | `0x30` | bit 3 set loses lock, bit 4 cleared keeps sector sync with C2 bits in every frame and a wrong EDC in every sector |

Each stream shift moves the sector sync inside the C4 frame by a multiple of 24
bytes. Lock returned after every trial, at the latest with the next D8
positioning. In every trial that delivered frames the main data was sector data
after CIRC.

## Tracking and sled servo ports

Firmware evidence from MONT 1.04.

- `SetIndexedControllerChannelValue` at `RAM:f8b147` writes channel 0 to port
  `0x80A0`, channel 1 to `0x80A2` and channel 2 to `0x80A4` with `0x849D` set
  to `0x80`. `RAM:f8c3d4` sets channel 1 to `0x94` and channel 2 to `0xC1`.
- `RAM:f8f80e` writes the sled follow setup. Operating codes below `0x10` get
  `0x8498` = `0x50`, `0x8499` = `0xC0`, `0x8496` = `0xC9` and `0x8497` = `0xB0`,
  the others `0x01`, `0xFF`, `0xC6` and `0x80`. The first two are shadowed in
  `RAM:001002..001003`.
- The pickup jump at `RAM:fd07de` leaves `0x8498` = `0x10`, `0x8499` = `0xF0`,
  `0x8496` = `0xC5`, `0x8497` = `0x80` and `0x80A5` = 4. It writes `0x80A5` = 3
  before a jump of ten tracks or more.
- `LoadControllerChannel2OperatingProfile` at `RAM:f8abdc`, part of the
  operating profile load at `RAM:f8a9d0`, writes `0x80A5` = 1 with the channel
  2 coefficients of every operating code.
- The timer tick at `RAM:fd1367` calls `RAM:fd15e2` while `RAM:001301` bit 6 is
  clear. It counts ticks with P0.7 low in `RAM:001229`. At 9 ticks, 40 in the
  ATIP operating mode, it writes `0x80A4` = 0 and `0x849D` = 0 and clears
  `RAM:001225`, unless that byte is 0 or 2. When P0.7 returns it restores
  `0x80A4` from `RAM:00f98e` and, with `RAM:0011ef` bit 1 set and drive-control
  state 1, calls `RAM:f8f80e`. Bit 0 of `RAM:0011ef` is P0.7 debounced over 15
  ticks at `RAM:fd1e19`.

Runtime evidence from a PX-W5224A with a SpiralDrive debug payload that writes
and reads controller ports through the stock ready wait, 2026-11-22, on a
pressed GD-ROM during C4 captures at operating code 8. Distances are in frames
of the Q position. The scripts and captures are in `out/agent-tests/ring-loop/`.

- `0x80A2` is the tracking loop. Written 0 for 5 or 30 ms and restored, the
  stream continued 150 to 2700 frames back or ahead in eleven trials.
- `0x80A4` with `0x849D` is the sled servo. Written 0 for up to one second,
  the capture continued without a position change.
- `0x8498`, `0x8499` and `0x849F` read back a sled position, not the written
  values. `0x849F` advances by 256 in about 4700 frames near LBA 5000 and the
  word in `0x8498..0x8499` by `0x40` with each wrap, so the word times four
  plus `0x849F` counts about 0.054 per frame. The count stands still while
  `0x849D` is 0. `0x8496`, `0x8497` and `0x80A5` read 0.
- With `0x80A5` = 1, as after a spindle stop and restart, the sled lags behind
  the lens under the `0x50`/`0xC0` thresholds. Writing `0x10`/`0xF0` advanced
  the sled by 63 to 90 counts at once, about 1500 frames, and writing
  `0x50`/`0xC0` again left it standing for about 1450 frames.
- With `0x80A5` = 4, as after a stock D8 read, the same writes moved the sled
  by less than 30 counts, and the narrow thresholds made it step back and
  forth by about 25 counts. Writing `0x80A5` = 4 in the lagging state changed
  it to this one. A REWIND keeps the state, and a spindle stop and restart
  returns to the lagging one.
- `0x8497` = `0x80` with `0x8496` = `0xC9` stopped the sled from following,
  and the stream fell back after 1800 frames.
- At a tracking loss on the mirror band of the disc at LBA 24482, P0.7 stayed
  low for 44 to 50 ms and the sled servo was off from 16 ms after the drop to
  the return. The stream continued at one of two places, about 2000 frames
  ahead of the sled position or about 2000 behind it, and the sled followed
  afterwards. With the lens 1500 frames ahead of the sled these are 450 ahead
  and 3500 to 3900 behind.

Runtime evidence from a PX-W5224A with SpiralDrive G104, 2026-11-27, on a
GD-ROM that the firmware treats as pressed and whose ring area holds a
pit-free ring at LBA 38226, during C4 captures at operating code 8. The
scripts and captures are in `out/agent-tests/gdr-transition/`.

- Bit 0 of `RAM:0011ef` stayed set through 3026 batches of 16 valid frames
  from the lead-in to LBA 38226. It cleared at the mirror band after LBA 24599
  and at LBA 38226.
- At LBA 38226 `RAM:0180f8` changed from `0x63` to `0x4B` and `RAM:001225`
  stayed 0, with P0.7 returning for 10 to 17 ms three times in 8 s. The lens
  held its place. A new stream started without movement after 0, 3 and 10 s
  returned no Q in five trials. A C4 SEEK of +2 continued at LBA 38273 to
  38338 and one of +5 at 38315 to 38319, in three trials each. In 4 of 22
  passes the stream crossed the ring on its own within 80 ms and continued at
  LBA 38281 to 38300.
- At the mirror bands after LBA 24599 and after LBA 38691, the end of the ring
  area, bit 0 of `RAM:0011ef` was clear for 17 to 186 ms in 25 crossings. One
  more crossing at LBA 24599 took 1676 ms with six outward jumps.
- `MovePickupByDistanceInChunks` at `RAM:fd0000`, called from the C4
  acquisition loop of a test payload on coroutine 1 with a distance of 2 after
  200 to 500 ms without pits, continued the capture at LBA 38272 to 38340 in
  47 of 47 passes of the ring.
- A C4 SEEK of +20 that started in the HD lead-in ended with 04/02/00 and
  `RAM:0180f8` = `0x40`, and the reads after it returned no Q. The same loss
  followed an outward jump taken 40 ms after the pits ended, five frames into
  the HD lead-in.
