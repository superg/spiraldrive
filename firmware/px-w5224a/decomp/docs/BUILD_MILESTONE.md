# Reconstructed main-firmware build

## Entry and link model

- `src/boot/reset_vector.c` implements the canonical reset entry at
  `RAM:f80050` and transfers to `FirmwareMainLoop`.
- `src/platform/coroutine_initialization.c` implements `FirmwareMainLoop` at
  canonical `RAM:fdcea9`. L251 places its emitted module segment
  `?PR?COROUTINE_INITIALIZATION` at that address.
- `src/platform/firmware_entry.c` owns stack-reset continuation, hardware and
  drive initialization, restart, interrupt enabling, and entry into the main
  loop.
- The controller, host, packet, timer-zero, and SFR-E1 interrupt entries are C
  translation units under `src/boot/`. Six four-byte A251 veneers own the
  canonical reset/interrupt addresses.
- Monitor services at `RAM:ff2000`, `RAM:ff4500`, and `RAM:ff5000` remain
  external runtime boundaries.

Internal original-ROM references are linker-resolved. Packer-owned fixed data
and fixed flash/monitor references are explicit contracts. Relocatable
reconstruction functions use 24-bit calls, since cross-bank `LCALL` produces
improper fixups.

## Toolchain and packaging

The reconstruction toolchain is Keil C251 5.60, A251 4.69, L251 4.66, and
OH251 1.47. CMake invokes the PE-format tools through Wine on Linux and directly
on Windows. The generated link manifest passes every C251/A251 object to L251
exactly once, and L251 selects the standard C251 libraries.

After a successful locator pass, OH251 emits `main.hex` and
`tools/firmware_image.py` packages it as `MONT_reconstructed.bin`. Packaging
checks the 512-KiB container layout, immutable regions, monitor entry window,
and checksum. It does not certify instruction equivalence, fixed-address
correctness, peripheral behavior, recovery behavior, or flash safety.
The same firmware target emits `firmware-update-plan.json` through
`tools/firmware_update_plan.py`. That file validates the image and records the
hash-pinned stock updater's 32 WRITE BUFFER CDBs.
