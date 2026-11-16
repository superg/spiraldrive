# Reconstructed firmware physical-memory layout

This document defines the physical ownership contract used by L251 and the
image packer for Plextor PX-W5224A firmware 1.04. Canonical behavior and symbol
identity remain authoritative in `/validated/MONT_104.bin`.

## Flash image ownership

| RAM range | Size | Owner | Policy |
|---|---:|---|---|
| `f80000..f8004f` | `0x50` | packer | immutable 1.04 identification header |
| `f80050..feb4ff` | `0x6b4b0` | L251 `ECODE` | reconstructed executable code and vector veneers |
| `feb500..fefeff` | `0x4a00` | L251 `HCONST` | relocatable reconstructed constants |
| `feff00..feffff` | `0x100` | L251 `CODE` | C251 runtime initialization table/code |
| `ff0000..ff7fff` | `0x8000` | recovery overlay | erased in the downloadable image; never linker-owned |
| `ff8000..ff9ffd` | `0x1ffe` | packer | canonical fixed-data copy from firmware 1.04 |
| `ff9ffe..ff9fff` | `0x2` | packer | final big-endian image checksum |
| `ffa000..ffffff` | `0x6000` | runtime overlay | erased in the downloadable image; never linker-owned |

The three linker-owned flash classes are disjoint and together cover exactly
`RAM:f80050..feffff`. The ECODE/HCONST boundary at `RAM:feb500` balances the
current O5/SIZE executable and relocatable-constant requirements while the
standard C251 `CODE` class retains a dedicated final page. The fixed main-loop
segment remains at `RAM:fdcea9`.

The immutable header and `RAM:ff8000..ff9ffd` fixed-data range are packer-owned
and are not duplicated as linker inputs. Target code addresses the fixed range
at its canonical address. The packer copies it from the hash-pinned 1.04
reference before calculating the new image checksum. Tables in
`RAM:f82320..f848ff` and the 73 code-as-data bytes at `RAM:f894e3..f8952b`
remain relocatable HCONST because reconstructed code overwrites their canonical
main-payload addresses.

## Volatile data ownership

| RAM range | Owner | Policy |
|---|---|---|
| `000000..0000ff` | CPU/direct data | register banks, direct RAM, bit aliases, and stacks |
| `010000..017fff` | L251 `XDATA` | compiler-generated temporaries and static data |
| `018000+` | LC898095 MMIO | fixed volatile hardware contract; excluded from XDATA |
| `100000+` | controller buffer window | fixed volatile hardware contract; excluded from XDATA |

Other low external-RAM addresses used explicitly by firmware remain fixed
runtime-state contracts and are not allocated by L251.

Coroutine stack pointers are four dwords at `RAM:001160`, with stacks based at
`RAM:000300`, `000500`, `000700` and `000900` and return addresses stored high
byte first for ECALL. Of the unused RAM at `RAM:0016a0..0017ff`, only
`RAM:0016c0..0016ff` survives disc recognition, and the rest is filled with
`0xff`. Vendor F5 reads of `RAM:001800..001fff` return zeros and reads from
`RAM:002000` return `0x2b`, so data meant for F5 readback stays below
`RAM:001800`. Controller-buffer offset N is CPU-addressable at
`RAM:(0x100000 + N)`. Firmware forms the alias by adding `0x10` to the high
word of a controller offset. Vendor F5 reads this window too.
`RAM:2e0000..2e3fff` kept its content across disc recognition and D8 reads on
G104 and suits trace records.

## Link checks

`tools/audit_keil_memory_layout.py` checks the linked map against these class
ranges and reports per-class use and headroom. The main payload holds
`0x6ffb0` (458,672) linker-owned bytes.

`PLEXTOR_FIRMWARE_DIAGNOSTIC_LAYOUT=ON` is a locator-only troubleshooting
mode. It moves HCONST and CODE outside the downloadable-image window and lets
ECODE occupy `RAM:f80050..ffffff`, including reserved recovery/fixed regions.
It must never feed the image packer or a flash operation; its sole purpose is
to reveal which fixups remain after every relocatable segment receives an
address.

## Absolute addresses

Numeric constants create no linker relocations, so a stale reference to
original ROM survives compilation and linking without a diagnostic.
`tools/audit_absolute_addresses.py` inventories address literals in C,
headers, and assembly. Its outputs belong under `out/agent-tests/`.

| Source address class | Policy |
|---|---|
| SFR, bit, controller MMIO, flash alias | Fixed and volatile |
| Shared runtime RAM and controller buffers | Fixed, through named typed accessors |
| Runtime monitor entry | Fixed external overlay ABI (`PLEXTOR_RUNTIME_MONITOR_ADDRESS`) |
| Configuration flash window | Fixed (`PLEXTOR_CONFIGURATION_FLASH_ADDRESS`) |
| Internal ROM data | Owned data object referenced by symbol (`firmware_rom_data.h`) |
| Function or coroutine entry | Linker-resolved symbol (`firmware_code_addresses.h`) |
| Pointer-bearing dispatch table | Rebuilt symbolically (`src/scsi/command_dispatch_map.inc`) |
| Code bytes read as data | Explicit constant object |

`tools/generate_firmware_rom_data.py` checks the 1.04 SHA-256 and emits the
`RAM:f82320..f848ff` table range and the 73-byte code-as-data replacement as
relocatable HCONST objects. `tools/verify_scsi_dispatch_map.py` checks every
opcode and handler address of the dispatch map against the 1.04 image. Host
builds keep canonical numeric values for tests. Canonical `RAM:` comments in
source are identity tags and do not require functions to keep their original
addresses.
