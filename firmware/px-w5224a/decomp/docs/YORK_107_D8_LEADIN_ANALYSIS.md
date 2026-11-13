# PX-W4824A York 1.07: repeated negative-D8 acquisition

York 1.07 has a signed-position defect in its raw-read buffer reuse routine.
With a nonempty descriptor queue, it interprets stored negative positions as
large positive values and resets acquisition even when the requested negative
position is already buffered. Mont 1.04 stores and compares full 32-bit
positions and does not have this defect. `firmware/px-w4824a/york-107.json`
applies the two-instruction correction below. It affects D8 format 2
(2352 main + 96 subchannel bytes).

## Input

- `data/York_107.bin` (read by the verifier), 524,288 bytes, SHA-256
  `79553d4e8d8143c5d0d00f72e8ec274985fd292a151cc569d7ea5569b251c978`.
- Header `PX-W4824A1.07`, `03/24/06  14:00`, `PLEXTOR YORK`.
- Stored checksum `0xf0ab` matches
  `(0x8000 + sum(image[:0x79ffe])) & 0xffff`.
- Ghidra language `80251-fixed:BE:24:default`, `srcMode=1`, ROM at `RAM:f80000`.

## Shared with Mont 1.04

| Behavior | York 1.07 | Mont 1.04 |
|---|---|---|
| D8 CDB parsing and +150 bias | `RAM:fd4f3a` | `RAM:fd6bfe` |
| Raw range executor | `RAM:fd5026` | `RAM:fd6cf2` |
| Negative admission | `-20000 < biased_start <= -1000` | Same |
| Original CDB LBA interval | `-20150 < LBA <= -1150` | Same |
| Special mode bit | `BITS:0013` | Same |
| Special acquisition target | `0x10000000` at `RAM:f8d7ef..f8d7fa` | Same at `RAM:f92a7d..f92a88` |
| Inward search | 200-unit steps, TNO-zero detection plus one extra move/confirmation | Same logical predicate |
| Negative raw-read speed cap | 4 at `RAM:fd6d30` | 4 at `RAM:fbf67c` |
| Format-2 bytes and pipeline bias | 2448 and -4 | Same |

York's format tables at `RAM:ff9e99`, `RAM:ff9ea3`, and `RAM:ff9ead` match
Mont's at `RAM:ff95ba`, `RAM:ff95c4`, and `RAM:ff95ce`.

York's positioner `RAM:fdf545` uses TNO-zero flag `RAM:001108` bit 3, the
extra-move flag `RAM:0011b7` bit 0, and the sentinel at `RAM:000de7`. The
sentinel move at `RAM:fdf6ce..fdf6e1` supplies ACC=1 and WR6=200 to
`RAM:fd8cc6`. It returns with ERET, unlike Mont's near-returning positioner at
`RAM:fc858f`, so function bytes cannot be copied across models.

## Descriptor position width

York builds a 20-byte descriptor at `RAM:001122`. At `RAM:fe0006..fe003b`, it
copies only the low three bytes of the four-byte pipeline position
`RAM:00153f` into descriptor offsets 0..2. The main cursor at offsets 3..5 is
also three bytes. Mont's builder at `RAM:fe0004..fe0022` writes a full
four-byte position at `RAM:0012a2` and a four-byte cursor at offset 4, in a
22-byte descriptor.

York's active-mode/matching-format branch reaches `RAM:fec1b2` through
`RAM:fd51d8..fd51da`. This routine checks whether the signed DR4 target can be
served from the descriptor queue. It reads the newest and oldest descriptor
positions with:

```text
RAM:fec212  49 03 ff ff   MOV WR0,@WR6-1
RAM:fec216  49 13 00 01   MOV WR2,@WR6+1
RAM:fec21a  9c 00         SUB R0,R0
RAM:fec21c  bf 03         CMP DR0,DR12

RAM:fec23a  49 03 ff ff   MOV WR0,@WR6-1
RAM:fec23e  49 13 00 01   MOV WR2,@WR6+1
RAM:fec242  9c 00         SUB R0,R0
RAM:fec244  bf 03         CMP DR0,DR12
```

The word loads put the preceding descriptor byte in R0 and the 24-bit position
in R1:R2:R3. Clearing R0 zero-extends the position:

```text
requested / stored signed position: -20003
descriptor bytes:                  ff b1 dd
York comparison value:             00 ff b1 dd = +16757213
correct signed comparison value:   ff ff b1 dd = -20003
```

Both descriptors appear greater than the negative request, so the branch at
`RAM:fec246..fec248` reaches `RAM:fec28c` even for a valid buffer hit. That
path calls queue reset `RAM:f8d523`, reinstalls coroutine 2 (`RAM:f8d71d` for
mode 3), publishes the new pipeline target at `RAM:00153f`, and yields. The
producer again requests sentinel acquisition while `BITS:0013` is set, so
sequential host commands restart lead-in acquisition instead of draining the
existing stream. An empty queue at exactly the active producer position takes
a separate path.

Mont's equivalent `RAM:fc5af5` compares full 32-bit positions at
`RAM:fc5b5d..fc5b79`.

The installed Ghidra language displays opcode `0x49` with its register roles
reversed (`49 03 ff ff` as `MOV WR6,@WR0+0xffff`) and names `0x1a` `MOVZ`
although its P-code sign-extends. The listing above uses the A251/S251 forms.

## Correction

| York address | File offset | Original | Patched |
|---|---|---|---|
| `RAM:fec21a` | `0x6c21a` | `9c 00` `SUB R0,R0` | `1a 01` `MOVS WR0,R1` |
| `RAM:fec242` | `0x6c242` | `9c 00` `SUB R0,R0` | `1a 01` `MOVS WR0,R1` |

`MOVS WR0,R1` keeps R1 and fills R0 with R1's sign. The following comparison
sets its own flags. Instruction boundaries, calls, and stack use are unchanged.
Descriptor positions become signed 24-bit values. Positive values at or above
`0x800000` would change interpretation, which is outside the CD position domain.

## Verification

`tools/verify_york_d8_buffer_reuse.py` links the original York routine into an
S251 code-space application and runs eight synthetic-queue cases each for
stock and patched code, checking branch PC, secondary cursor, and stack growth:

- Buffered positive positions near 100 and 450000: both select cursor 1.
- Buffered negative positions near -20003 and -1005: stock resets, patched
  selects cursor 1.
- Negative request at the active producer cursor: stock resets, patched selects
  producer cursor 4.
- Requests before the buffer or beyond the producer: both reset.
- Empty queue at the active producer: both select cursor 0.

```powershell
python tools/verify_york_d8_buffer_reuse.py
```
