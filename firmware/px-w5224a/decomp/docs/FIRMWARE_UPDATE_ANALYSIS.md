# Firmware update and runtime flash path

This report applies to PX-W5224A firmware 1.04 and the 64-KiB runtime capture
`data/read_memory_ff0000.debug`. Main-firmware addresses are qualified as
`RAM:`. Runtime routines absent from the downloadable image are proven by the
capture and must remain a separate reconstruction/build target.

## READ/WRITE BUFFER CDB contract

`HandleWriteBufferCommand` at `RAM:fd2741` and `HandleReadBufferCommand` at
`RAM:fd2e21` parse the standard ten-byte fields as:

```text
mode      = CDB[1] & 7
buffer_id = CDB[2]
offset    = big_endian_u24(CDB[3..5])
length    = big_endian_u24(CDB[6..8])
```

WRITE BUFFER accepts modes 0, 1, 2, 4, and 5. The update contract is:

- mode 4, buffer ID 0: transfer ordinary candidate-image chunks into the
  controller staging buffer;
- mode 5, buffer ID 0: validate, program, and activate the main firmware;
- mode 5, buffer ID `0xff`: validate, program, and activate the auxiliary,
  recovery, and configuration portion.

Other mode-5 IDs do not form the normal firmware-update path. In particular,
values `0x80..0x84` observed elsewhere in an updater trace are not buffer IDs
accepted by these branches; they likely came from CDB byte 1.

The retained stock updater `PXFirm3.exe` (SHA-256
`a564786456d9cd1b16ab9c5e0177ab768d949ec923a78be91b996647a4dd50cd`)
provides independent host-side confirmation. Its hash-specific x86 routine at
VA `0x00401790` constructs the ten-byte WRITE BUFFER CDB and submits it with
`IOCTL_SCSI_PASS_THROUGH_DIRECT` (`0x0004d014`). The update loop at VA
`0x00406320` divides the configured 524,288-byte image by the configured
16,384-byte buffer size. With `Use Update After Cmd=Yes`, it sends 31 buffer-ID
zero mode-4 chunks at offsets `0x00000..0x78000`, then sends the final
16,384-byte chunk at offset `0x7c000` as buffer-ID zero mode 5. The generic
pass-through wrapper assigns a 10-second timeout to ordinary commands and a
600-second timeout to WRITE BUFFER mode 5.

The same updater does not reject the monitor's `0.00` revision in its
later-version gate. Its check at VA `0x00405cb0` tests the first byte of the
candidate revision at `0x00405dd7` and the selected drive revision at
`0x00405de7`. If either begins with ASCII `0`, control reaches the accepted
successor at `0x00405ead` without the floating-point later-version comparison.

The retained 1.04 updater configuration `data/W5224A104/PlexFirm.ini`
(SHA-256 `0824164c8eb37838ae2bb2c6ee260350ffcb9bcd8a3e58e6cac328b45f6a6e4f`)
selects `MONT_104.bin`, declares a 524,288-byte image and 16,384-byte
buffer, and enables `Use Update After Cmd`.

`tools/firmware_update_plan.py` reproduces that 32-command sequence without
opening a device. It hash-checks the retained updater and INI, applies the
strict image and stock-fixed-data validator, and records each CDB and payload
hash in a JSON plan. `--backup-report` and `--recovery-report` bind it to a
normal-mode full backup and a revision-`0.00` recovery-mode full backup.
The plan partitions all 512 KiB by the operation-3 contract: candidate
code/constants at offsets `0x00000..0x6ffff`, stock-identical fixed data at
`0x78000..0x79ffd`, and the candidate checksum at `0x79ffe..0x79fff` are
programmer inputs. The `0x70000..0x77fff` recovery hole and `0x7a000..0x7ffff`
erased tail must equal stock and are marked preserved.

READ BUFFER accepts modes 0–3. Mode 0 returns a capacity descriptor followed
by data, mode 1 returns a descriptor plus offset data and has a special buffer
ID 2 reserved-region case, mode 2 reads data directly, and mode 3 returns the
capacity descriptor.

`ExecuteBufferDataTransfer` at `RAM:fd3124` receives transfer length in `DR0`,
buffer address in `DR4`, and SCSI opcode in `ACC`. Its ACC status is an enum:
4 means failure, while 5 means success or an empty transfer.

## Vendor F5 read windows

Vendor opcode F5 is distinct from standard READ BUFFER. Selector zero in
CDB[3] reads the big-endian 32-bit CPU data address in CDB[4..7] with the
big-endian 16-bit length in CDB[8..9] as DATA IN, for example
`f5 00 00 00 00 f8 00 50 00 10`. Four internal fixed window selectors are
instruction- and ABI-validated:

| F5 mode | Source | Available length |
|---:|---:|---:|
| 1 | `RAM:00fb6a` | 12 bytes |
| 5 | `RAM:00dd2f` | `TrackTableHighIndex * 8 + 63` bytes |
| 6 | `RAM:00fb7a` | 18 bytes |
| 7 | `RAM:00116e` | 92 bytes |

The helpers at `RAM:fcb861..fcb8c2` write the chosen source and length through
the `DR0` and `DR4` output addresses owned by `HandleScsiOpcodeF5`.

The captured runtime monitor separately routes opcode F5 through the
four-byte dispatch entry at `RAM:ff7dd4` (`00 ff 2a 3e`) to
`HandleMonitorReadMemoryF5Command` at `RAM:ff2a3e`. Its mode-zero path reads
CDB[3] at `RAM:000f05`, source CDB[4..7] at `RAM:000f06`, and length
CDB[8..9] at `RAM:000f0a`. The DATA IN worker reads the CPU source at
`RAM:ff32ed` and `RAM:ff32fa`. The same dispatch table has opcode `0x3b` at
`RAM:ff7aec` (`00 ff 21 0d`) and opcode `0x3c` at `RAM:ff7af0`
(`00 ff 25 ae`), entering `HandleMonitorWriteBufferCommand` at `RAM:ff210d`
and `HandleMonitorReadBufferCommand` at `RAM:ff25ae`. The monitor WRITE
BUFFER mode-4 branch at `RAM:ff23cd` calls the DATA OUT transfer worker
`RAM:ff28a6` at `RAM:ff2427`. The mode-5 branch at `RAM:ff243c` can also
call it at `RAM:ff249f` for a nonzero payload before validation. In that
mode-5 branch, checksum calls at `RAM:ff2508`/`RAM:ff2526` precede clears of
`BITS:0580`/`BITS:0581` at `RAM:ff2542..ff2544`, then the two branches call
the runtime `RAM:ff4000` programmer with operation 3 at `RAM:ff2554` or
operation 5 at `RAM:ff2566`. The monitor therefore has a static DATA OUT
staging and programming path that can reprogram an invalid main image.

F5 mode `0x0a` is a separate constructed-response path, not a direct memory
window. `BuildVendorF5MediaStrategyResponse` at `RAM:fbeb4c` clears and builds
an 82-byte response from current media-strategy selection, fixed or
recordable-media controller-profile values, write-speed capability flags, and
three 32-bit state values, then clamps the transfer to the CDB allocation
length. It has a no-argument `void` contract and terminates with `ERET`.

## PLEXTORPREMIUM on-disc update acquisition

The main firmware also contains an on-disc update path. Firmware-1.04
`ValidatePlextorPremiumDiscSignatureSector` at `RAM:fd6936` requires the
literal fourteen-byte `PLEXTORPREMIUM` marker, verifies the 1,024-word additive
sector checksum, and requires the adjacent sixteen bytes to match the runtime
INQUIRY product-identification field at `RAM:00dcd5`.

After that check succeeds, `AcquirePlextorPremiumFirmwarePayloadFromDisc` at
`RAM:fd6a30` uses `AcquirePlextorPremiumRawSectorBatch` at `RAM:fc691d` to
request 256 raw sectors beginning at internal frame value `0x17`. The batch
helper applies the firmware's normal plus-150 acquisition conversion. The
payload routine stages the `0x100 * 0x930 = 0x93000` raw bytes, then performs
256 copies of `0x400` words: the first `0x800` bytes of each 2352-byte sector
become the contiguous 512-KiB candidate image at `RAM:100000..17ffff`.

This acquisition routine returns Boolean success but does not itself validate
the image revision/checksum or program flash. Its caller performs those later
steps through the same staged-image and runtime programming machinery
described below.

## Staged-image validation

The named validation path consists of:

- `ValidateStagedFirmwareChecksum` at `RAM:fd2c93`: start offset in `DR0`,
  exclusive checksum-word offset in `DR4`, Boolean result in `ACC`;
- `ValidateStagedMainFirmwareHeader` at `RAM:fd2d40`: compares staged offset
  `0x30` with the installed `PLEXTOR MONT    000` identity and performs the
  firmware's weak initial-dword/24-bit check;
- `ValidateStagedFirmwareRevisionPolicy` at `RAM:fd3173`: buffer ID in `ACC`,
  Boolean result in `ACC`; reads configuration offsets `0x3a/0x3b` and parses
  staged decimal revision digits without validating that they are digits;
- `StagePrimaryDriveConfigurationForAuxiliaryUpdate` at `RAM:fd68ba`: copies
  0x60 bytes of the current primary configuration into auxiliary staging.

The revision policy calls `CopyFromControllerBufferWindow` with destination
`RAM:000b2a` in DR0 and controller offset zero in DR4. Its first source read is
`RAM:100000`.

Main-image checksum validation covers staging `0x100000..0x16ffff` plus
`0x178000..0x179ffd`, with the stored checksum word at `0x179ffe`.
Auxiliary validation covers `0x100000..0x107fff` plus
`0x10ff00..0x10fffd`, with its stored word at `0x10fffe`. The sum is 16-bit
and the stored word is big-endian.

Revision-policy failure reports sense `04/40/F5`; checksum failure reports
`04/40/F6`. A nonzero return from the runtime entry has an `04/40/F3` path,
although successful programming operations 3 and 5 normally do not return.
One G104 flash started with DREAMCAST enabled failed with `04/40/F6` and left
the running firmware in place. The staging window then held sector data from
LBA 0. The same image flashed after a DREAMCAST disable.

## Runtime image and interrupt ownership

The immutable 64-KiB capture `data/read_memory_ff0000.debug` has SHA-256
`7ad6513ecb74f6107b3abdbdbb59b29b00334adb79cbf48ba1322d0442a42e80`
and maps at `RAM:ff0000..ffffff`. Its separate canonical program is
`/validated/read_memory_ff0000.debug` in `ghidra/gplextor`.

The ROM owns the physical interrupt vectors even while main firmware runs.
Five fixed routers preserve `ACC`, inspect
`MainFirmwareInterruptVectorSelect` at `RAM:0000fc`, and tail-jump to either a
monitor or main-firmware handler:

| Runtime router | Entry |
|---|---:|
| `RouteControllerEventInterrupt` at `RAM:ff3f84` | controller event |
| `RouteHostInterfaceInterrupt` at `RAM:ff3f9b` | host interface |
| `RouteControllerPacketInterrupt` at `RAM:ff3fb2` | controller packet |
| `RouteSfrE1Bit7Interrupt` at `RAM:ff3fc9` | neutral SFR-E1 bit-7 source |
| `RouteTimer0Interrupt` at `RAM:ff3fe0` | Timer 0 |

`SelectMonitorInterruptHandlers` at `RAM:ff4dc3` clears the selector; main
firmware sets it after installing its runtime contexts. Preserve this ROM/main
ownership boundary in separate reconstruction targets.

## Runtime loaders and relocated code

The downloadable image contains erased bytes at these targets. The runtime
capture supplies their implementations:

| Entry | Loader behavior | Role |
|---|---|---|
| `RAM:ff2000` | direct runtime routine | hardware/register initialization; not a memory reader or flash writer |
| `RAM:ff4000` | copy `0x40e` bytes from `RAM:ff40ed` to `RAM:000800`, then jump | main/auxiliary flash programmer loader |
| `RAM:ff4500` | copy `0x28e` bytes from `RAM:ff3c8a` to `RAM:000800`, then jump | configuration flash programmer loader |
| `RAM:ff5000` | copy `0x6a` bytes from `RAM:ff5a5d` to `RAM:000800`, then jump | flash-identification loader |

Before the main or auxiliary WRITE BUFFER programmer handoff, stock
`HandleWriteBufferCommand` clears `BITS:0580` and `BITS:0581` at
`RAM:fd2b79..fd2b7b`, then invokes runtime `RAM:ff4000` with operation
3 or 5 (`RAM:fd2b83..fd2bbb`). The stock configuration-programming caller
`ProgramAndVerifyDriveConfiguration` at `RAM:fd643b` checks configuration
word `0x000f`. When it is nonzero, the caller clears `BITS:0580` and sets
`BITS:0581` before the `RAM:ff4500` call (`RAM:fd647b..fd649d`). After a
successful call it sets `BITS:0580` and sets or clears `BITS:0581` according
to `RAM:000fae` (`RAM:fd64b7..fd64c9`). The failure path returns before those
restoration writes. The board wiring of these P3 bits is unknown.

The relocated `RAM:000800..000c0d` main programmer is exactly `0x40e` bytes
and directly emits unlock, erase, byte-program, and polling sequences. The
canonical runtime program represents it as one contiguous function, including
the erase sequence at `RAM:0008c7..0008f8` and epilogue at
`RAM:000bfd..000c0d`.

The relocated configuration programmer erases and programs the configuration
sector at programming address `RAM:f7a000`. A traced path stores
`0x3000` at `RAM:f7a000` (`RAM:000845`), polls bit 7 of that address at
`configuration_flash_relocated::00086f..000872`, then programs 32 words from
`RAM:001680` to `RAM:f7a060..f7a09f` and returns with `ERET` at
`RAM:000a8d`. Its relocated body `RAM:000800..000a8d` overlaps the saved
coroutine-three return slot at `RAM:000900`.

The flash-identification routine reads the device word at
`flash_identification_relocated::000833` and stores it at `RAM:0000f8`
(`::000836`). It keeps `0xbf00` and `0x6200` and stores normalized `0x2000`
for other values (`::00084b..000863`). The relocated programmer branches on
that result: its `0x2000` path starts at `RAM:000824` and emits `0x3000`
erase stores at 64-KiB steps across `RAM:f00000..f60000`. Another path starts
at `RAM:0008c7`, includes a `0x5000` store, and later emits `0x3000` stores.
These values and address cadences correspond to the
[SST39LF400A manufacturer's sector/block erase commands](https://ww1.microchip.com/downloads/aemDocuments/documents/MPD/ProductDocuments/DataSheets/SST39LFX00A-SST39VFX00A-2-Mbit-4-Mbit-8-Mbit-x16-Multi-Purpose-Flash-DS20005001.pdf).
A live PX-W5224A 1.04 returns `bf00` from `RAM:0000f8` through F5 selector
zero, so this drive takes the `RAM:0008c7` branch.

The SST39LF400A manufacturer-ID word is `0x00bf`, whereas the live CPU-visible
selector is `0xbf00`. That byte swap agrees with the programmer's CPU words
`0xaa00`, `0x5500`, `0x8000`, and `0x5000`: their high byte becomes the SST
command byte `DQ7..DQ0`. The CPU byte addresses `RAM:f0aaaa` and `RAM:f05554`
divide by two to the manufacturer's x16 unlock word addresses `0x5555` and
`0x2aaa`.

## Programming maps

Runtime operation 3 programs:

```text
staging 0x100000..0x16ffff -> programming 0xf00000..0xf6ffff
staging 0x178000..0x179fff -> programming 0xf78000..0xf79fff
```

Runtime operation 5 programs:

```text
staging 0x100000..0x107fff -> programming 0xf70000..0xf77fff
staging 0x10c000..0x10ffff -> programming 0xf7c000..0xf7ffff
```

The stock full-image updater's final mode-5 command uses buffer ID zero, which
the firmware finalizes through internal operation 3. Buffer ID `0xff` selects
the auxiliary internal operation 5.

Programming addresses `0xf00000..0xf7ffff` alias read/execution addresses
`0xf80000..0xffffff`. Live F5 reads on a 1.04 drive return byte-identical
512-KiB views of both windows, equal to stock through `RAM:feffff` plus the
protected runtime capture at `RAM:ff0000..ffffff`.

The operation-5 byte-program loop skips `RAM:f78000..f7bfff`, but the
preceding erase sequence does not skip the entire region. On the `0x2000`
device-code path, `monitor_service_relocated::0008a9` sets `DR28` to
programming address `RAM:f78000`, and `monitor_service_relocated::0008b1`
writes the erase-sector value `0x3000` there for both operations 3 and 5,
after the `0xaa00`, `0x5500`, `0x8000`, `0xaa00`, `0x5500` setup at
`monitor_service_relocated::000824..000847`. Through the alias this sector is
the fixed data at `RAM:ff8000..ff8fff`. The SST39LF400A has uniform 4-KiB
erase sectors and 64-KiB erase blocks.

The main-firmware function at `RAM:fd68ba` copies 0x60 bytes from the
captured runtime monitor at `RAM:ffc000` into auxiliary staging at
`RAM:10c000`. Operation 5's byte-program loop then targets programming
address `RAM:f7c000` for that staging region.

## Activation and recovery handoff

Successful operation 3 or 5 writes `0x99` to `RAM:0000fd` and jumps to
`RAM:ff0200`. The captured relocated programmer does this at
`monitor_service_relocated::000bf2..000bf9`; the bootstrap calls the
forced-recovery predicate at `RAM:ff021e` before main-image handoff.
Bootstrap reinitializes hardware, evaluates forced recovery, validates the
installed main image, and transfers to either main entry `RAM:f80050` or
monitor loop `RAM:ff0300`.

Mode-5 WRITE BUFFER is therefore self-activating. The firmware trace does not
support START STOP UNIT as the activation mechanism for this update path.

The monitor protects against an invalid installed checksum by refusing to boot
the main image. A checksum-valid but semantically broken main image instead
requires forced recovery. The `RAM:ff0000` rescue firmware is protected and
never flashed, and holding Eject during power-on enters it. The monitor
reports INQUIRY `PLEXTOR` / `CD-R   PX-W5224A` / `0.00` from its 28-byte
template at capture offset `0x7fc0`. In the immutable 1.04 download, the
entire `RAM:ff0000..ff7fff` recovery hole is `0xff`, while the runtime capture
contains 28,717 non-`0xff` bytes there. The next `RAM:ff8000..ff9fff` 8,192
bytes match the download exactly.

`tools/probe_readonly_w5224a.py` issues only fixed INQUIRY and F5 DATA-IN
reads. It requires the normal `1.04` identity, or the monitor `0.00` identity
with `--recovery`, before any vendor command, and `--full-backup` adds 32 F5
chunks covering both 512-KiB windows. In recovery mode, both views equal stock
main firmware plus the protected monitor capture.

`tools/flash_w5224a.py` is the non-GUI Windows execution boundary for a
full-image update. Its default mode only regenerates and matches the
normal/recovery-bound plan. `--execute` additionally requires the full
candidate SHA-256, re-identifies the revision-`0.00` monitor, logs each
command before submission, and never retries the self-activating final
command. `tools/verify_w5224a_flash.py` is the corresponding DATA-IN-only
post-flash verifier. It expects candidate bytes in the two operation-3
programmed ranges, the protected monitor in image offsets `0x70000..0x77fff`,
and the captured configuration/runtime tail at `0x7a000..0x7ffff`.
