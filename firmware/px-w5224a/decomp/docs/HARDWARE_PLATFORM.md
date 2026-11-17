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
