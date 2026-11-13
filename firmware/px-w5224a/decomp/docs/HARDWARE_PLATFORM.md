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
